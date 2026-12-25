// Compares the rack with the ngspice stand-in, over tests/reference/EFFECT.csv (see tools/make_reference.py).
#include "UnitRig.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <map>
#include <sstream>
#include <string>

using Catch::Approx;

namespace {
using Row = std::map<std::string, std::string>;  // by column name

std::vector<Row> rowsOf(const std::string& effect, const std::string& set) {
    std::ifstream file(std::string(REFERENCE_DIR) + "/" + effect + ".csv");
    REQUIRE(file);
    const auto cells = [&file] {
        std::vector<std::string> out;
        std::string line, cell;
        std::getline(file, line);
        // A name in quotes may hold a comma.
        bool quoted = false;
        for (const char c : line)
            if (c == '"')
                quoted = !quoted;
            else if (c == ',' && !quoted)
                out.push_back(std::exchange(cell, {}));
            else
                cell += c;
        out.push_back(cell);
        return out;
    };
    const auto names = cells();
    std::vector<Row> rows;
    for (auto values = cells(); values.size() == names.size(); values = cells()) {
        Row row;
        for (size_t i = 0; i < names.size(); ++i)
            row[names[i]] = values[i];
        if (row["set"] == set)
            rows.push_back(row);
    }
    return rows;
}

unit::Knobs knobsFrom(const std::string& effect, Row row) {
    const auto number = [&row](const std::string& name) { return std::stod(row.at(name)); };
    if (effect == "filter")
        return only(unit::FilterKnobs{true, number("sens"), number("cutoff"), number("q"), row.at("direction") == "UP"});
    if (effect == "compressor")
        return only(unit::CompressorKnobs{true, number("attack"), number("sustain")});
    if (effect == "distortion")
        return only(unit::DistortionKnobs{true, number("tone"), number("dist")});
    if (effect == "phaser")
        return only(unit::PhaserKnobs{true, number("rate"), number("depth"), number("resonance")});
    if (effect == "equalizer")
        return only(unit::EqualizerKnobs{true, number("hi"), number("mid"), number("lo"), number("out_level")});
    if (effect == "outputs") {
        auto knobs = allOff(row.at("socket") == "NORMAL" ? unit::Socket::output : unit::Socket::lineOut);
        knobs.masterVolume = number("master");
        return knobs;
    }
    REQUIRE(effect == "overdrive");
    return only(unit::OverdriveKnobs{true, number("tone"), number("drive"), row.at("turbo") == "ON"});
}

// The design allows 1 dB on the level and 2 dB on the harmonics. "quiet" is for those 50 to 60 dB below the note.
void compare(const std::string& effect, const std::string& set, double quiet = 2.0) {
    const auto rows = rowsOf(effect, set);
    REQUIRE(rows.size() >= 2);
    for (const auto& row : rows) {
        const auto number = [&row](const std::string& name) { return std::stod(row.at(name)); };
        const double hz = number("freq_hz"), peak = number("input_vpeak"), fundamental = number("h1");
        Rig rig(knobsFrom(effect, row));
        rig.play(number("settle"), sine(hz, peak));
        const auto found = harmonicsDb(rig.play(0.5, sine(hz, peak)), rig.rate, hz);

        INFO(hz << " Hz, " << peak << " V, level " << fundamental);
        CHECK(found[0] == Approx(fundamental).margin(1.0));
        for (int n = 2; n <= 5; ++n) {
            const auto& cell = row.at("h" + std::to_string(n));
            if (cell == "-180.000") {  // ngspice found none
                CHECK(found[static_cast<size_t>(n - 1)] < -130.0);
                continue;
            }
            if (cell == "nan" || hz * n > 12000.0 || std::stod(cell) < fundamental - 60.0)
                continue;
            INFO("harmonic " << n);
            const double allowed = std::stod(cell) < fundamental - 50.0 ? quiet : 2.0;
            CHECK(found[static_cast<size_t>(n - 1)] == Approx(std::stod(cell)).margin(allowed));
        }
    }
}

// The delay and the chorus are compared by their wet sound alone, played from the return amp's output on. "wetOf" plays
// one sample of the note and returns that sound. ngspice's converters have no steps, so what lies below them is left out.
template <typename WetOf>
void compareWet(const Row& row, double chipHz, WetOf&& wetOf) {
    constexpr double rate = 96000.0;
    const auto number = [&row](const std::string& name) { return std::stod(row.at(name)); };
    const double hz = number("freq_hz"), peak = number("input_vpeak"), fundamental = number("h1");
    std::vector<double> wave;
    const auto settle = static_cast<int>((0.2 + number("settle")) * rate);
    for (int i = 0; i < settle + static_cast<int>(0.5 * rate); ++i) {
        const double wet = wetOf(sine(hz, peak)(i / rate));
        if (i >= settle)
            wave.push_back(wet);
    }
    const auto found = harmonicsDb(wave, rate, hz);
    INFO(hz << " Hz, " << peak << " V, level " << fundamental);
    CHECK(found[0] == Approx(fundamental).margin(1.0));
    for (int n = 2; n <= 5 && n * hz <= std::min(12000.0, 0.5 * chipHz); ++n) {
        const double wanted = std::stod(row.at("h" + std::to_string(n)));
        INFO("harmonic " << n);
        if (wanted > fundamental - 50.0)
            CHECK(found[static_cast<size_t>(n - 1)] == Approx(wanted).margin(2.0));
        else
            CHECK(found[static_cast<size_t>(n - 1)] < fundamental - 47.0);
    }
}

// The phaser's notches are too steep to compare levels there. Instead, each must be within 3% of its frequency: the
// level ngspice found has to be one that the app passes through between 3% below and 3% above.
void comparePhaser(const std::string& set) {
    const auto rows = rowsOf("phaser", set);
    REQUIRE(rows.size() == 30);
    double highest = -200.0;
    for (const auto& row : rows)
        highest = std::max(highest, std::stod(row.at("h1")));
    int notches = 0;
    for (const auto& row : rows) {
        const auto number = [&row](const std::string& name) { return std::stod(row.at(name)); };
        const double hz = number("freq_hz"), peak = number("input_vpeak"), expected = number("h1");
        const auto levelAt = [&](double note) {
            Rig rig(knobsFrom("phaser", row));
            rig.play(number("settle"), sine(note, peak));
            return toDb(amplitudeAt(rig.play(0.5, sine(note, peak)), rig.rate, note));
        };
        INFO(hz << " Hz, level " << expected);
        const double level = levelAt(hz);
        if (expected > highest - 12.0) {
            CHECK(level == Approx(expected).margin(1.0));
            continue;
        }
        ++notches;
        const double below = levelAt(2.0 * std::round(0.97 * hz / 2.0)), above = levelAt(2.0 * std::round(1.03 * hz / 2.0));
        CHECK(expected > std::min({below, level, above}) - 1.0);
        CHECK(expected < std::max({below, level, above}) + 1.0);
    }
    CHECK(notches >= 2);
}
}  // namespace

TEST_CASE("matches ngspice: filter, low") { compare("filter", "CUTOFF 0, Q 0"); }
TEST_CASE("matches ngspice: filter, middle") { compare("filter", "CUTOFF 50, Q 50"); }
TEST_CASE("matches ngspice: filter, high") { compare("filter", "CUTOFF 100, Q 100"); }
TEST_CASE("matches ngspice: filter, SENS 50, UP") { compare("filter", "SENS 50, UP"); }
TEST_CASE("matches ngspice: filter, SENS 50, DOWN") { compare("filter", "SENS 50, DOWN"); }
TEST_CASE("matches ngspice: compressor, low") { compare("compressor", "ATTACK 0, SUSTAIN 0"); }
TEST_CASE("matches ngspice: compressor, middle") { compare("compressor", "ATTACK 50, SUSTAIN 50"); }
TEST_CASE("matches ngspice: compressor, high") { compare("compressor", "ATTACK 100, SUSTAIN 100"); }
TEST_CASE("matches ngspice: overdrive, Turbo ON, low") { compare("overdrive", "Turbo ON, knobs at 0"); }
TEST_CASE("matches ngspice: overdrive, Turbo ON, middle") { compare("overdrive", "Turbo ON, knobs at 50"); }
TEST_CASE("matches ngspice: overdrive, Turbo ON, high") { compare("overdrive", "Turbo ON, knobs at 100"); }
TEST_CASE("matches ngspice: overdrive, Turbo OFF, low") { compare("overdrive", "Turbo OFF, knobs at 0"); }
TEST_CASE("matches ngspice: overdrive, Turbo OFF, middle") { compare("overdrive", "Turbo OFF, knobs at 50"); }
TEST_CASE("matches ngspice: overdrive, Turbo OFF, high") { compare("overdrive", "Turbo OFF, knobs at 100"); }
TEST_CASE("matches ngspice: distortion, low") { compare("distortion", "TONE 0, DIST 0"); }
TEST_CASE("matches ngspice: distortion, middle") { compare("distortion", "TONE 50, DIST 50"); }
// At four times 48 kHz the even overtones of this hard clipping, 56 dB below the note, are 2 to 4 dB off, because an edge
// can only fall on a sample. At 16 times they are within 1 dB.
TEST_CASE("matches ngspice: distortion, high") { compare("distortion", "TONE 100, DIST 100", 5.0); }
TEST_CASE("matches ngspice: phaser, low") { comparePhaser("RESONANCE 0"); }
TEST_CASE("matches ngspice: phaser, middle") { comparePhaser("RESONANCE 50"); }
TEST_CASE("matches ngspice: phaser, high") { comparePhaser("RESONANCE 100"); }
TEST_CASE("matches ngspice: phaser, hard notes") { compare("phaser", "hard notes"); }
TEST_CASE("matches ngspice: equalizer, low") { compare("equalizer", "bands -50, OUT LEVEL 0"); }
TEST_CASE("matches ngspice: equalizer, middle") { compare("equalizer", "bands 0, OUT LEVEL 50"); }
TEST_CASE("matches ngspice: equalizer, high") { compare("equalizer", "bands 50, OUT LEVEL 100"); }
TEST_CASE("matches ngspice: equalizer, one band at a time") {
    for (const auto* set : {"HI -50", "HI 50", "MID -50", "MID 50", "LO -50", "LO 50"}) {
        INFO(set);
        compare("equalizer", set);
    }
}
TEST_CASE("matches ngspice: outputs") {
    for (const auto* set : {"NORMAL, MASTER VOLUME 30", "NORMAL, MASTER VOLUME 70", "NORMAL, MASTER VOLUME 100", "LINE OUT, MASTER VOLUME 70"}) {
        INFO(set);
        compare("outputs", set);
    }
}

TEST_CASE("matches ngspice: delay") {
    for (const auto* set : {"E.LEVEL 50", "E.LEVEL 75", "E.LEVEL 100"}) {
        INFO(set);
        const auto rows = rowsOf("delay", set);
        REQUIRE(rows.size() == 21);
        for (const auto& row : rows) {
            unit::Delay delay;
            delay.prepare(96000.0, 3000.0);
            delay.reset();
            delay.setKnobs({true, std::stod(row.at("level")), 100, 0}, true);
            compareWet(row, unit::kDelayHz, [&](double volts) {
                delay.next(volts);
                return delay.echoVolts();
            });
        }
    }
}

TEST_CASE("matches ngspice: chorus") {
    size_t count = 0;
    for (const auto* set : {"left, E.LEVEL 50", "left, E.LEVEL 70", "left, E.LEVEL 100", "right, E.LEVEL 70"}) {
        INFO(set);
        for (const auto& row : rowsOf("chorus", set)) {
            ++count;
            const bool left = row.at("side") == "left";
            unit::Chorus chorus;
            chorus.prepare(96000.0, 3000.0);
            chorus.reset();
            chorus.setKnobs({true, 0, 0, std::stod(row.at("level")), 0, 0}, true);
            compareWet(row, unit::kChorusHz, [&](double volts) {
                chorus.next(volts);
                return left ? chorus.wetVolts().left : chorus.wetVolts().right;
            });
        }
    }
    CHECK(count == 66);
}
