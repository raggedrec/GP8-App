// One patch: which effects are on, the 27 controls, what the expression pedal moves, and a name.
#pragma once

#include "unit/Rack.h"

#include <array>
#include <string>

struct Control {
    const char *id, *label;    // the setting's ID, and what the display calls it
    int effect;                // 0 to 7, or 8 for MASTER VOLUME
    float least, most, start;  // "start" is where a dash in the factory's charts leaves it
};
extern const std::array<Control, 27> kControls;  // in the rack's order. For the pedal, the first is number 1

struct EffectInfo {
    const char *on, *title, *shortName;  // the setting's ID, and two names for the display
};
extern const std::array<EffectInfo, 8> kEffects;

struct Patch {
    std::array<bool, 8> on{};
    std::array<float, 27> values;  // in the settings' own units. Switches are 0 or 1
    int pedal = 0;                 // 1 to 27, or 0 for none
    std::string name;              // tidy, see below

    Patch();  // every effect off
    bool operator==(const Patch&) const = default;
};

constexpr int kPatches = 128;
const std::array<Patch, kPatches>& factoryPatches();

std::string slotName(int slot);  // 0 is "A-1-1" and 127 is "B-8-8"
// 16 characters at most, from the rack's own 96: ASCII 32 to 127, where 92 is the yen sign, 126 is an arrow to the right
// and 127 one to the left. Others become spaces, and spaces at the end go.
std::string tidyName(std::string name);
std::string pedalName(int pedal);

unit::Knobs knobsFor(const std::array<bool, 8>& on, const std::array<float, 27>& values);  // at OUTPUT
