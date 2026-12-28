#include "plugin/RackMessages.h"

#include <algorithm>
#include <numeric>

namespace {

constexpr int kStart = 0xF0, kRoland = 0x41, kModel = 0x13, kAsk = 0x11, kAnswer = 0x12, kEnd = 0xF7;
constexpr int kHeader = 5;            // up to and including kAsk or kAnswer
constexpr int kFirstPatch = 0x2000;   // below it is the sound of the moment
constexpr int kApart = 64;            // from one patch to the next
constexpr size_t kDelayTime = 19;     // in kControls. The only one that needs two bytes
constexpr size_t kPedal = 0x1E, kName = 0x21, kNameLength = 16;

int sumOf(const juce::uint8* from, const juce::uint8* to) { return std::accumulate(from, to, 0) & 0x7F; }

// The address, what comes after it, and the checksum that makes them add up to 0.
juce::MidiMessage messageWith(int kind, int channel, int address, const std::uint8_t* data, size_t size) {
    std::vector<juce::uint8> bytes{kStart, kRoland, static_cast<juce::uint8>(channel - 1), kModel,
                                   static_cast<juce::uint8>(kind), static_cast<juce::uint8>(address >> 7),
                                   static_cast<juce::uint8>(address & 0x7F)};
    bytes.insert(bytes.end(), data, data + size);
    bytes.push_back(static_cast<juce::uint8>((128 - sumOf(bytes.data() + kHeader, bytes.data() + bytes.size())) & 0x7F));
    bytes.push_back(kEnd);
    return {bytes.data(), static_cast<int>(bytes.size())};
}

}  // namespace

juce::MidiMessage askFor(int slot, int channel) {
    constexpr std::uint8_t size[]{0, kPatchBytes};
    return messageWith(kAsk, channel, kFirstPatch + kApart * slot, size, 2);
}

std::optional<RackAnswer> answerIn(const juce::MidiMessage& message) {
    const auto* bytes = message.getRawData();
    const int size = message.getRawDataSize();
    if (size < kHeader + 5 || bytes[0] != kStart || bytes[1] != kRoland || bytes[2] > 15 || bytes[3] != kModel ||
        bytes[4] != kAnswer || bytes[size - 1] != kEnd)
        return {};
    const auto *body = bytes + kHeader, *end = bytes + size - 1;
    if (std::any_of(body, end, [](auto byte) { return byte > 0x7F; }) || sumOf(body, end) != 0)
        return {};
    return RackAnswer{bytes[2] + 1, body[0] << 7 | body[1], {body + 2, end - 1}};
}

void place(RackImages& images, const RackAnswer& answer) {
    int at = answer.address - kFirstPatch;
    for (const auto byte : answer.data) {
        if (at >= 0 && at < kApart * kPatches && at % kApart < kPatchBytes) {
            auto& image = images[static_cast<size_t>(at / kApart)];
            image.bytes[static_cast<size_t>(at % kApart)] = byte;
            image.seen.set(static_cast<size_t>(at % kApart));
        }
        ++at;
    }
}

Patch patchFrom(const RackImage& image) {
    Patch patch;
    for (size_t effect = 0; effect < patch.on.size(); ++effect)
        patch.on[effect] = (image.bytes[effect < 4 ? 1 : 0] >> effect % 4 & 1) != 0;
    for (size_t i = 0; i < kControls.size(); ++i) {
        const auto& control = kControls[i];
        float value = image.bytes[i <= kDelayTime ? i + 2 : i + 3];
        if (i == kDelayTime)
            value = value * 128.0f + image.bytes[i + 3];
        else if (control.most == 1.0f)  // a switch
            value = value < 50.0f ? 0.0f : 1.0f;
        else
            value += control.least;  // the equalizer's 0 is 50 on the rack
        patch.values[i] = std::clamp(value, control.least, control.most);
    }
    patch.pedal = image.bytes[kPedal] <= kControls.size() ? image.bytes[kPedal] : 0;
    patch.name = tidyName({image.bytes.begin() + kName, image.bytes.begin() + kName + kNameLength});
    return patch;
}

juce::MemoryBlock backupOf(const RackImages& images, int channel) {
    juce::MemoryBlock backup;
    for (int slot = 0; slot < kPatches; ++slot) {
        const auto& bytes = images[static_cast<size_t>(slot)].bytes;
        const auto message = messageWith(kAnswer, channel, kFirstPatch + kApart * slot, bytes.data(), bytes.size());
        backup.append(message.getRawData(), static_cast<size_t>(message.getRawDataSize()));
    }
    return backup;
}

std::optional<RackImages> imagesIn(const juce::MemoryBlock& backup) {
    RackImages images;
    const auto *at = static_cast<const juce::uint8*>(backup.getData()), *const end = at + backup.getSize();
    while ((at = std::find(at, end, kStart)) != end) {
        const auto* last = std::find(at, end, kEnd);
        if (last == end)
            break;
        if (const auto answer = answerIn({at, static_cast<int>(last + 1 - at)}))
            place(images, *answer);
        at = last;
    }
    if (!std::all_of(images.begin(), images.end(), [](auto& image) { return image.whole(); }))
        return {};
    return images;
}
