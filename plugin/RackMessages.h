// What a real rack and the app say to each other over MIDI, from the MIDI pages of the rack's manual. No time, no ports.
#pragma once

#include "plugin/Patch.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <bitset>
#include <cstdint>
#include <optional>
#include <vector>

constexpr int kPatchBytes = 50;

// One patch, byte for byte as the rack keeps it. It holds two switches that the app has no setting for.
struct RackImage {
    std::array<std::uint8_t, kPatchBytes> bytes{};
    std::bitset<kPatchBytes> seen;  // which bytes have arrived
    bool whole() const { return seen.all(); }
    bool operator==(const RackImage&) const = default;
};
using RackImages = std::array<RackImage, kPatches>;

struct RackAnswer {
    int channel, address;  // the channel is 1 to 16
    std::vector<std::uint8_t> data;
};

juce::MidiMessage askFor(int slot, int channel);
std::optional<RackAnswer> answerIn(const juce::MidiMessage& message);  // none for any other message, and for a damaged one
void place(RackImages& images, const RackAnswer& answer);  // each byte at its address. Ignores the sound of the moment
Patch patchFrom(const RackImage& image);

// A file that any MIDI librarian can read: the rack's own answers, one after the other.
juce::MemoryBlock backupOf(const RackImages& images, int channel);
std::optional<RackImages> imagesIn(const juce::MemoryBlock& backup);  // none unless all 128 are whole
