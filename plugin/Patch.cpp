#include "plugin/Patch.h"

#include <BinaryData.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

const std::array<Control, 27> kControls{{
    {"df_sens", "SENS", 0, 0, 100, 50},
    {"df_cutoff", "CUTOFF FREQ", 0, 0, 100, 50},
    {"df_q", "Q", 0, 0, 100, 50},
    {"df_up", "UP/DOWN", 0, 0, 1, 1},
    {"cs_attack", "ATTACK", 1, 0, 100, 50},
    {"cs_sustain", "SUSTAIN", 1, 0, 100, 50},
    {"od_tone", "TONE", 2, 0, 100, 50},
    {"od_drive", "DRIVE", 2, 0, 100, 50},
    {"od_turbo", "TURBO", 2, 0, 1, 0},
    {"ds_tone", "TONE", 3, 0, 100, 50},
    {"ds_dist", "DIST", 3, 0, 100, 50},
    {"ph_rate", "RATE", 4, 0, 100, 50},
    {"ph_depth", "DEPTH", 4, 0, 100, 50},
    {"ph_resonance", "RESONANCE", 4, 0, 100, 50},
    {"eq_hi", "HI.LEVEL", 5, -50, 50, 0},
    {"eq_mid", "MID.LEVEL", 5, -50, 50, 0},
    {"eq_lo", "LO.LEVEL", 5, -50, 50, 0},
    {"eq_level", "OUT LEVEL", 5, 0, 100, 50},
    {"dd_level", "E.LEVEL", 6, 0, 100, 50},
    {"dd_time", "D.TIME", 6, 0, 1000, 50},
    {"dd_feedback", "F.BACK", 6, 0, 100, 50},
    {"dc_rate", "RATE", 7, 0, 100, 50},
    {"dc_depth", "DEPTH", 7, 0, 100, 50},
    {"dc_level", "E.LEVEL", 7, 0, 100, 50},
    {"dc_predelay", "PRE DELAY", 7, 0, 100, 50},
    {"dc_feedback", "F.BACK", 7, 0, 100, 50},
    {"master_volume", "LEVEL", 8, 0, 100, 50},
}};

const std::array<EffectInfo, 8> kEffects{{
    {"df_on", "1.DYNAMIC FILTER", "FILT"},
    {"cs_on", "2.COMPRESSOR", "COMP"},
    {"od_on", "3.OVER DRIVE", "OD"},
    {"ds_on", "4.DISTORTION", "DIST"},
    {"ph_on", "5.PHASER", "PHASER"},
    {"eq_on", "6.EQUALIZER", "EQ"},
    {"dd_on", "7.DIGITAL DELAY", "DELAY"},
    {"dc_on", "8.DIGITAL CHORUS", "CHORUS"},
}};

Patch::Patch() {
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = kControls[i].start;
}

namespace {

std::array<Patch, kPatches> readFactoryPatches() {
    std::array<Patch, kPatches> all;
    size_t slot = 0;
    for (const auto& line : juce::StringArray::fromLines(
             juce::String::fromUTF8(BinaryData::factorypatches_csv, BinaryData::factorypatches_csvSize))) {
        if (line.isEmpty() || line.startsWithChar('#'))
            continue;
        const auto fields = juce::StringArray::fromTokens(line, ";", "");  // slot, name, 8 effects, volume, pedal
        if (fields.size() != 12 || slot >= all.size() || fields[0] != juce::String(slotName(static_cast<int>(slot)))) {
            jassertfalse;
            break;
        }
        auto& patch = all[slot++];
        patch.name = tidyName(fields[1].toStdString());
        patch.pedal = fields[11].getIntValue();
        size_t control = 0;
        for (int effect = 0; effect < 9; ++effect) {
            const auto& field = fields[2 + effect];
            const auto numbers = juce::StringArray::fromTokens(field, " ", "");
            const bool on = field != "-";
            if (effect < 8)
                patch.on[static_cast<size_t>(effect)] = on;
            for (int i = 0; control < kControls.size() && kControls[control].effect == effect; ++i, ++control)
                if (on)
                    patch.values[control] = numbers[i] == "U" || numbers[i] == "O" ? 1.0f : numbers[i].getFloatValue();
        }
    }
    jassert(slot == all.size());
    return all;
}

}  // namespace

const std::array<Patch, kPatches>& factoryPatches() {
    static const auto all = readFactoryPatches();
    return all;
}

std::string slotName(int slot) {
    return {slot < 64 ? 'A' : 'B', '-', static_cast<char>('1' + slot / 8 % 8), '-', static_cast<char>('1' + slot % 8)};
}

std::string tidyName(std::string name) {
    name.resize(std::min<size_t>(name.size(), 16));
    const auto unknown = [](char c) { return static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 127; };
    std::replace_if(name.begin(), name.end(), unknown, ' ');
    name.resize(name.find_last_not_of(' ') + 1);
    return name;
}

std::string pedalName(int pedal) {
    if (pedal < 1 || pedal > static_cast<int>(kControls.size()))
        return "OFF";
    const auto& control = kControls[static_cast<size_t>(pedal - 1)];
    if (control.effect == 8)
        return "MASTER VOLUME";
    return std::string(kEffects[static_cast<size_t>(control.effect)].shortName) + " " + control.label;
}

unit::Knobs knobsFor(const std::array<bool, 8>& on, const std::array<float, 27>& values) {
    // Every knob has whole numbers. JUCE keeps some of them a hair off, 58.999996 for 59.
    const auto at = [&values](size_t i) { return std::round(static_cast<double>(values[i])); };
    const auto up = [&values](size_t i) { return values[i] > 0.5f; };
    unit::Knobs k;
    k.filter = {on[0], at(0), at(1), at(2), up(3)};
    k.compressor = {on[1], at(4), at(5)};
    k.overdrive = {on[2], at(6), at(7), up(8)};
    k.distortion = {on[3], at(9), at(10)};
    k.phaser = {on[4], at(11), at(12), at(13)};
    k.equalizer = {on[5], at(14), at(15), at(16), at(17)};
    k.delay = {on[6], at(18), static_cast<int>(at(19)), at(20)};
    k.chorus = {on[7], at(21), at(22), at(23), at(24), at(25)};
    k.masterVolume = at(26);
    return k;
}
