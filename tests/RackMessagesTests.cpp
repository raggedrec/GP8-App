// The real rack's messages, against the examples worked out from its manual by hand.
#include "plugin/RackMessages.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace {

juce::MidiMessage message(const char* hex) {
    juce::MemoryBlock bytes;
    bytes.loadFromHexString(hex);
    return {bytes.getData(), static_cast<int>(bytes.getSize())};
}
std::string hexOf(const juce::MidiMessage& m) {
    return juce::String::toHexString(m.getRawData(), m.getRawDataSize()).toUpperCase().toStdString();
}

const char* const kTuneUp =  // A-1-1 as the factory made it
    "F0 41 00 13 12 40 00 0E 02 32 32 32 64 64 64 32 32 00 32 32 32 32 32 46 3C 2F 49 4A 01 7B 39 34 28 4B 64 3E 13 00 00 00 "
    "54 75 6E 65 20 55 70 3F 20 20 20 20 20 20 20 20 00 7B F7";

// An answer with a right checksum.
juce::MidiMessage answer(int address, const std::vector<int>& data, int channel = 1) {
    std::vector<juce::uint8> bytes{0xF0, 0x41, static_cast<juce::uint8>(channel - 1), 0x13, 0x12,
                                   static_cast<juce::uint8>(address >> 7), static_cast<juce::uint8>(address & 0x7F)};
    int sum = bytes[5] + bytes[6];
    for (const int value : data) {
        bytes.push_back(static_cast<juce::uint8>(value));
        sum += value;
    }
    bytes.push_back(static_cast<juce::uint8>((128 - sum % 128) % 128));
    bytes.push_back(0xF7);
    return {bytes.data(), static_cast<int>(bytes.size())};
}

// All 128, with bytes that differ from place to place, also where the app has no setting of its own.
RackImages strangeImages() {
    RackImages images;
    for (size_t slot = 0; slot < images.size(); ++slot) {
        for (size_t i = 0; i < images[slot].bytes.size(); ++i)
            images[slot].bytes[i] = static_cast<std::uint8_t>((slot * 37 + i * 11 + slot * i) % 128);
        images[slot].seen.set();
    }
    return images;
}

float valueOf(const Patch& patch, const std::string& id) {
    for (size_t i = 0; i < kControls.size(); ++i)
        if (kControls[i].id == id)
            return patch.values[i];
    FAIL("no control " << id);
    return 0.0f;
}

}  // namespace

TEST_CASE("requests to the rack are what its manual says") {
    CHECK(hexOf(askFor(0, 1)) == "F0 41 00 13 11 40 00 00 32 0E F7");
    CHECK(hexOf(askFor(1, 1)) == "F0 41 00 13 11 40 40 00 32 4E F7");
    CHECK(hexOf(askFor(2, 1)) == "F0 41 00 13 11 41 00 00 32 0D F7");
    CHECK(hexOf(askFor(127, 1)) == "F0 41 00 13 11 7F 40 00 32 0F F7");
    CHECK(hexOf(askFor(0, 7)) == "F0 41 06 13 11 40 00 00 32 0E F7");
}

TEST_CASE("the rack's answer becomes the factory's patch") {
    const auto heard = answerIn(message(kTuneUp));
    REQUIRE(heard.has_value());
    CHECK(heard->channel == 1);
    CHECK(heard->data.size() == 50);
    RackImages images;
    place(images, *heard);
    REQUIRE(images[0].whole());
    CHECK(patchFrom(images[0]) == factoryPatches()[0]);
    CHECK(images[1].seen.none());
}

TEST_CASE("every control comes from its own byte") {
    RackImage image;
    for (size_t i = 0; i < image.bytes.size(); ++i)
        image.bytes[i] = static_cast<std::uint8_t>(i + 30);
    image.bytes[0x00] = 0b0101;  // effects 5 and 7
    image.bytes[0x01] = 0b1010;  // effects 2 and 4
    image.bytes[0x05] = 0;       // DOWN
    image.bytes[0x0A] = 100;     // TURBO ON
    image.bytes[0x10] = 0;
    image.bytes[0x11] = 50;
    image.bytes[0x12] = 100;
    image.bytes[0x15] = 7;
    image.bytes[0x16] = 0x68;
    image.bytes[0x1E] = 27;
    const std::string name = "ABCDEFGHIJKLMNOP";
    std::copy(name.begin(), name.end(), image.bytes.begin() + 0x21);

    const auto patch = patchFrom(image);
    CHECK(patch.on == std::array<bool, 8>{false, true, false, true, true, false, true, false});
    CHECK(patch.name == name);
    CHECK(patch.pedal == 27);
    const std::map<std::string, int> expected{
        {"df_sens", 0x02 + 30}, {"df_cutoff", 0x03 + 30}, {"df_q", 0x04 + 30}, {"df_up", 0},
        {"cs_attack", 0x06 + 30}, {"cs_sustain", 0x07 + 30}, {"od_tone", 0x08 + 30}, {"od_drive", 0x09 + 30}, {"od_turbo", 1},
        {"ds_tone", 0x0B + 30}, {"ds_dist", 0x0C + 30}, {"ph_rate", 0x0D + 30}, {"ph_depth", 0x0E + 30},
        {"ph_resonance", 0x0F + 30}, {"eq_hi", -50}, {"eq_mid", 0}, {"eq_lo", 50}, {"eq_level", 0x13 + 30},
        {"dd_level", 0x14 + 30}, {"dd_time", 1000}, {"dd_feedback", 0x17 + 30}, {"dc_rate", 0x18 + 30}, {"dc_depth", 0x19 + 30},
        {"dc_level", 0x1A + 30}, {"dc_predelay", 0x1B + 30}, {"dc_feedback", 0x1C + 30}, {"master_volume", 0x1D + 30}};
    REQUIRE(expected.size() == kControls.size());
    for (const auto& [id, value] : expected) {
        INFO(id);
        CHECK(valueOf(patch, id) == static_cast<float>(value));
    }
}

TEST_CASE("an answer in any pieces fills the patch") {
    const auto wanted = strangeImages()[90];
    const int address = 0x2000 + 90 * 64;
    RackImages images;
    for (int i = 0; i < kPatchBytes; ++i) {
        CHECK_FALSE(images[90].whole());
        const int at = i * 7 % kPatchBytes;  // each once, in a mixed order
        const auto heard = answerIn(answer(address + at, {wanted.bytes[static_cast<size_t>(at)]}));
        REQUIRE(heard.has_value());
        place(images, *heard);
    }
    CHECK(images[90] == wanted);
    CHECK(std::count_if(images.begin(), images.end(), [](auto& image) { return image.seen.any(); }) == 1);
}

TEST_CASE("the sound of the moment is not a stored patch") {
    const auto heard = answerIn(answer(0, std::vector<int>(50, 1)));
    REQUIRE(heard.has_value());
    RackImages images;
    place(images, *heard);
    CHECK(std::all_of(images.begin(), images.end(), [](auto& image) { return image.seen.none(); }));
}

TEST_CASE("other messages are not the rack's answers") {
    CHECK_FALSE(answerIn(askFor(0, 1)).has_value());
    CHECK_FALSE(answerIn(message("F0 41 00 14 12 40 00 01 3F F7")).has_value());  // another model
    CHECK_FALSE(answerIn(message("F0 43 00 13 12 40 00 01 3F F7")).has_value());  // another maker
    CHECK_FALSE(answerIn(message("F0 41 10 13 12 40 00 01 3F F7")).has_value());  // no channel
    CHECK_FALSE(answerIn(message("F0 41 00 13 12 40 00 01 3E F7")).has_value());  // a wrong checksum
    CHECK_FALSE(answerIn(message("F0 41 00 13 12 40 00 40 F7")).has_value());     // no data
    CHECK_FALSE(answerIn(message("F0 41 00 13 12 40 00 01 3F")).has_value());     // no end
    CHECK_FALSE(answerIn(message("F0 F7")).has_value());
    CHECK_FALSE(answerIn(juce::MidiMessage::midiClock()).has_value());
    CHECK_FALSE(answerIn(juce::MidiMessage::noteOn(1, 60, 1.0f)).has_value());
    CHECK_FALSE(answerIn(juce::MidiMessage::programChange(1, 5)).has_value());
    CHECK(answerIn(message("F0 41 00 13 12 40 00 01 3F F7")).has_value());
}

TEST_CASE("nonsense from the rack is pulled into range") {
    RackImage image;
    image.bytes.fill(0x7F);
    const auto patch = patchFrom(image);
    for (size_t i = 0; i < kControls.size(); ++i) {
        INFO(kControls[i].id);
        CHECK(patch.values[i] == kControls[i].most);
    }
    CHECK(patch.pedal == 0);
    CHECK(patch.name == tidyName(patch.name));
    image.bytes.fill(0);
    CHECK(patchFrom(image).name.empty());
}

TEST_CASE("a backup of the rack comes back byte for byte") {
    const auto images = strangeImages();
    const auto backup = backupOf(images, 7);
    CHECK(backup.getSize() == 128 * 59);
    const auto back = imagesIn(backup);
    REQUIRE(back.has_value());
    CHECK(*back == images);

    juce::MemoryBlock without(backup);
    without.removeSection(59 * 40, 59);
    CHECK_FALSE(imagesIn(without).has_value());
    juce::MemoryBlock cut(backup.getData(), backup.getSize() - 1);
    CHECK_FALSE(imagesIn(cut).has_value());
    for (size_t at = 59 * 3; at < 59 * 4; ++at) {
        juce::MemoryBlock changed(backup);
        changed[at] = static_cast<char>(changed[at] ^ 1);
        INFO(at);
        if (at != 59 * 3 + 2)  // the channel is not part of the patch
            CHECK_FALSE(imagesIn(changed).has_value());
    }
    CHECK_FALSE(imagesIn({}).has_value());
}
