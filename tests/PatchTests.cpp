// The table of controls, and the 128 factory patches against the two charts they come from.
#include "plugin/Patch.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

// 0 is A-1-1.
int slotAt(char group, int bank, int number) { return (group == 'B' ? 64 : 0) + (bank - 1) * 8 + number - 1; }
const Patch& factory(char group, int bank, int number) {
    return factoryPatches()[static_cast<size_t>(slotAt(group, bank, number))];
}
std::vector<float> valuesOf(const Patch& patch, int effect) {
    std::vector<float> out;
    for (size_t i = 0; i < kControls.size(); ++i)
        if (kControls[i].effect == effect)
            out.push_back(patch.values[i]);
    return out;
}
using Values = std::vector<float>;
using On = std::array<bool, 8>;

}  // namespace

TEST_CASE("the table of controls says the same as the settings") {
    const juce::ScopedJuceInitialiser_GUI juce;
    RackProcessor rack;
    for (const auto& control : kControls) {
        REQUIRE(control.id != nullptr);
        INFO(control.id);
        const auto* setting = rack.params.getParameter(control.id);
        REQUIRE(setting != nullptr);
        CHECK(setting->getNormalisableRange().start == control.least);
        CHECK(setting->getNormalisableRange().end == control.most);
        CHECK(std::string(control.label).size() <= 11);
    }
    for (const auto& effect : kEffects) {
        REQUIRE(effect.on != nullptr);
        INFO(effect.on);
        CHECK(rack.params.getParameter(effect.on) != nullptr);
        CHECK(std::string(effect.title).size() <= 16);
    }
    std::set<std::string> names;
    for (int pedal = 0; pedal <= 27; ++pedal) {
        CHECK(pedalName(pedal).size() <= 16);
        names.insert(pedalName(pedal));
    }
    CHECK(names.size() == 28);
    CHECK(pedalName(0) == "OFF");
    CHECK(pedalName(2) == "FILT CUTOFF FREQ");
    CHECK(pedalName(12) == "PHASER RATE");
    CHECK(pedalName(27) == "MASTER VOLUME");
}

TEST_CASE("slots are named as on the rack") {
    CHECK(slotName(0) == "A-1-1");
    CHECK(slotName(13) == "A-2-6");
    CHECK(slotName(63) == "A-8-8");
    CHECK(slotName(64) == "B-1-1");
    CHECK(slotName(127) == "B-8-8");
}

TEST_CASE("names keep to what the display can show") {
    CHECK(tidyName("Tune Up?") == "Tune Up?");
    CHECK(tidyName("  two  spaces  ") == "  two  spaces");
    CHECK(tidyName("0123456789ABCDEFGH") == "0123456789ABCDEF");
    CHECK(tidyName("a\nb\tc") == "a b c");
    CHECK(tidyName("\x5c\x7e\x7f") == "\x5c\x7e\x7f");  // the yen sign and the two arrows
    CHECK(tidyName("                ").empty());
}

TEST_CASE("there are 128 factory patches, each with a name that fits the display") {
    for (int slot = 0; slot < kPatches; ++slot) {
        INFO(slotName(slot));
        const auto& patch = factoryPatches()[static_cast<size_t>(slot)];
        CHECK_FALSE(patch.name.empty());
        CHECK(patch.name.size() <= 16);
        CHECK(tidyName(patch.name) == patch.name);
        CHECK(patch.pedal >= 0);
        CHECK(patch.pedal <= 27);
        for (size_t i = 0; i < kControls.size(); ++i) {
            INFO(kControls[i].id);
            CHECK(patch.values[i] >= kControls[i].least);
            CHECK(patch.values[i] <= kControls[i].most);
        }
    }
}

TEST_CASE("factory patches are what the charts say") {
    const auto& tuneUp = factory('A', 1, 1);
    CHECK(tuneUp.name == "Tune Up?");
    CHECK(tuneUp.on == On{false, true, false, false, false, true, true, true});
    CHECK(valuesOf(tuneUp, 1) == Values{100, 100});
    CHECK(valuesOf(tuneUp, 5) == Values{20, 10, -3, 73});
    CHECK(valuesOf(tuneUp, 6) == Values{74, 251, 57});
    CHECK(valuesOf(tuneUp, 7) == Values{52, 40, 75, 100, 62});
    CHECK(valuesOf(tuneUp, 8) == Values{19});
    CHECK(tuneUp.pedal == 0);
    // What the chart leaves out starts in the middle.
    CHECK(valuesOf(tuneUp, 0) == Values{50, 50, 50, 1});
    CHECK(valuesOf(tuneUp, 2) == Values{50, 50, 0});

    CHECK(factory('A', 2, 6).name == "Vocoder Guitar");
    CHECK_FALSE(factory('A', 2, 6).on[2]);  // on in one of the owner's photos, off in the chart
    CHECK(valuesOf(factory('A', 3, 2), 0) == Values{82, 65, 69, 0});  // DOWN
    CHECK(valuesOf(factory('A', 1, 5), 2) == Values{53, 61, 1});      // TURBO ON
    CHECK(valuesOf(factory('A', 5, 1), 2) == Values{100, 90, 0});     // TURBO OFF
    CHECK(valuesOf(factory('A', 8, 8), 5) == Values{0, 0, 0, 50});

    const auto& bypass = factory('B', 8, 8);
    CHECK(bypass.name == "BYPASS");
    CHECK(bypass.on == On{});
    CHECK(valuesOf(bypass, 8) == Values{70});

    const std::vector<int> pedals{2, 12, 18, 27, 11, 20, 21, 18};
    for (int slot = 0; slot < kPatches; ++slot) {
        INFO(slotName(slot));
        int wanted = 0;
        for (const int first : {slotAt('A', 4, 1), slotAt('B', 2, 5)})
            if (slot >= first && slot < first + 8)
                wanted = pedals[static_cast<size_t>(slot - first)];
        CHECK(factoryPatches()[static_cast<size_t>(slot)].pedal == wanted);
    }
}

// Every sound is in both charts, so a misreading in one shows up as a difference. These are real: the charts disagree.
TEST_CASE("the two charts agree, except where Roland's really differ") {
    const std::set<std::string> known{
        "Rock Out!: ds_tone 51 53", "Rock Out!: eq_hi -6 -1", "Rock Out!: dd_level 62 59", "Rock Out!: dd_feedback 55 54",
        "Rock Out!: dc_rate 26 23", "Rock Out!: dc_depth 15 17", "Rock Out!: dc_predelay 65 88",
        "Passing Phase: eq_level 68 70", "Doubled Strat: dd_level 74 82", "Chorus Overtone: dd_time 272 0",
        "Chorus Overtone: dc_depth 53 45", "Chorus Overtone: master_volume 21 24", "Tubular Rock: eq_level 65 60",
        "Jazz Standard: df_on 0 1", "Jazz Standard: cs_on 1 0", "Jazz Standard: eq_on 1 0", "Jazz Standard: dd_on 1 0",
        "Flange: dc_predelay 1 2"};
    std::map<std::string, const Patch*> second;
    for (size_t slot = 64; slot < 128; ++slot)
        second[factoryPatches()[slot].name] = &factoryPatches()[slot];
    CHECK(second.size() == 64);

    std::set<std::string> found;
    const auto differ = [&](const Patch& a, const std::string& id, float one, float two) {
        if (one != two)
            found.insert(a.name + ": " + id + " " + std::to_string(static_cast<int>(one)) + " " +
                         std::to_string(static_cast<int>(two)));
    };
    for (size_t slot = 0; slot < 64; ++slot) {
        const auto& a = factoryPatches()[slot];
        INFO(a.name);
        REQUIRE(second.count(a.name) == 1);
        const auto& b = *second[a.name];
        for (size_t i = 0; i < kEffects.size(); ++i)
            differ(a, kEffects[i].on, a.on[i], b.on[i]);
        for (size_t i = 0; i < kControls.size(); ++i) {
            const auto effect = static_cast<size_t>(kControls[i].effect);
            if (effect == 8 || (a.on[effect] && b.on[effect]))
                differ(a, kControls[i].id, a.values[i], b.values[i]);
        }
        differ(a, "pedal", static_cast<float>(a.pedal), static_cast<float>(b.pedal));
    }
    CHECK(found == known);
}

TEST_CASE("a patch reaches the right knobs") {
    std::array<float, 27> v{};
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = static_cast<float>(i + 1);
    v[3] = 0;  // DOWN
    v[8] = 1;  // TURBO ON
    const auto k = knobsFor({true, false, true, false, true, false, true, false}, v);
    CHECK((k.filter.on && k.overdrive.on && k.phaser.on && k.delay.on));
    CHECK_FALSE((k.compressor.on || k.distortion.on || k.equalizer.on || k.chorus.on));
    CHECK((k.filter.sens == 1 && k.filter.cutoff == 2 && k.filter.q == 3 && !k.filter.up));
    CHECK((k.compressor.attack == 5 && k.compressor.sustain == 6));
    CHECK((k.overdrive.tone == 7 && k.overdrive.drive == 8 && k.overdrive.turbo));
    CHECK((k.distortion.tone == 10 && k.distortion.dist == 11));
    CHECK((k.phaser.rate == 12 && k.phaser.depth == 13 && k.phaser.resonance == 14));
    CHECK((k.equalizer.hi == 15 && k.equalizer.mid == 16 && k.equalizer.lo == 17 && k.equalizer.outLevel == 18));
    CHECK((k.delay.level == 19 && k.delay.timeMs == 20 && k.delay.feedback == 21));
    CHECK((k.chorus.rate == 22 && k.chorus.depth == 23 && k.chorus.level == 24 && k.chorus.preDelay == 25 &&
           k.chorus.feedback == 26));
    CHECK(k.masterVolume == 27);
}
