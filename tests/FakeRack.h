// A pretend rack that answers as the real one's manual says, or badly on purpose. It shares no code with the app's side.
#pragma once

#include "plugin/RackMessages.h"

#include <deque>
#include <utility>
#include <vector>

// An answer with a right checksum.
inline juce::MidiMessage rackAnswer(int address, const std::vector<int>& data, int channel = 1) {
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
inline RackImages strangeImages() {
    RackImages images;
    for (size_t slot = 0; slot < images.size(); ++slot) {
        for (size_t i = 0; i < images[slot].bytes.size(); ++i)
            images[slot].bytes[i] = static_cast<std::uint8_t>((slot * 37 + i * 11 + slot * i) % 128);
        images[slot].seen.set();
    }
    return images;
}

struct FakeRack {
    RackImages images = strangeImages();
    int channel = 1;
    bool omni = false;         // answers questions on every channel
    bool answers = true;       // false: only sends its patches by hand
    bool singleBytes = false;  // a message for each value, not one for each patch
    bool chatter = false;      // clock, notes and patch changes in between
    int damageEvery = 0;       // 10: a wrong byte in every tenth message
    int silentAfter = 1000000; // how many questions it answers before someone pulls the cable
    double delay = 20.0;       // milliseconds, also between its messages

    void hear(const juce::MidiMessage& question, double now) {
        const auto* bytes = question.getRawData();
        if (question.getRawDataSize() != 11 || bytes[4] != 0x11 || !answers || (!omni && bytes[2] != channel - 1))
            return;
        if (silentAfter-- > 0)
            sendPatch(((bytes[5] << 7 | bytes[6]) - 0x2000) / 64, now);
    }

    // BULK DUMP, ALL: every patch, then the sound of the moment.
    void dump(double now, int leaveOut = -1) {
        for (int slot = 0; slot < kPatches; ++slot)
            if (slot != leaveOut)
                sendPatch(slot, now);
        send(rackAnswer(0, std::vector<int>(kPatchBytes, 1), channel), now);
    }

    // What arrives by now.
    std::vector<juce::MidiMessage> arriving(double now) {
        std::vector<juce::MidiMessage> out;
        for (; !queue.empty() && queue.front().first <= now; queue.pop_front())
            out.push_back(queue.front().second);
        return out;
    }

private:
    std::deque<std::pair<double, juce::MidiMessage>> queue;
    int sent = 0;

    void send(juce::MidiMessage message, double now) {
        const double at = std::max(now, queue.empty() ? now : queue.back().first) + delay;
        if (damageEvery > 0 && ++sent % damageEvery == 0) {
            std::vector<juce::uint8> bytes(message.getRawData(), message.getRawData() + message.getRawDataSize());
            bytes[7] ^= 4;
            message = {bytes.data(), static_cast<int>(bytes.size())};
        }
        if (chatter) {
            queue.emplace_back(at - 3.0, juce::MidiMessage::programChange(channel, 5));
            queue.emplace_back(at - 2.0, juce::MidiMessage::noteOn(channel, 60, 1.0f));
            queue.emplace_back(at - 1.0, juce::MidiMessage::midiClock());
        }
        queue.emplace_back(at, message);
    }
    void sendPatch(int slot, double now) {
        const auto& bytes = images[static_cast<size_t>(slot)].bytes;
        const int address = 0x2000 + 64 * slot;
        if (!singleBytes) {
            send(rackAnswer(address, {bytes.begin(), bytes.end()}, channel), now);
            return;
        }
        for (int i = 0; i < kPatchBytes; ++i)
            send(rackAnswer(address + i, {bytes[static_cast<size_t>(i)]}, channel), now);
    }
};
