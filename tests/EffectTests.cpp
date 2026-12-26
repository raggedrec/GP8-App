// What a player hears from each effect that joined the overdrive in stage 2.
#include "UnitRig.h"

#include "CircuitText.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <random>

using Catch::Approx;
using unit::CompressorKnobs;
using unit::DistortionKnobs;
using unit::EqualizerKnobs;
using unit::FilterKnobs;
using unit::PhaserKnobs;

namespace {

// Gain of one frequency, from a steady note, after the effect has had time to settle.
double gainAt(Rig& rig, double hz, double peak, double settle = 0.5) {
    rig.play(settle, sine(hz, peak));
    return toDb(amplitudeAt(rig.play(0.1, sine(hz, peak)), rig.rate, hz) / peak);
}

void checkAnyRate(const unit::Knobs& knobs, double peak) {
    for (const double hz : {200.0, 1000.0, 5000.0}) {
        Rig usual(knobs);
        const double expected = gainAt(usual, hz, peak);
        for (const double rate : {44100.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
            CAPTURE(hz, rate);
            Rig rig(knobs, rate);
            CHECK(gainAt(rig, hz, peak) == Approx(expected).margin(0.5));
        }
    }
}

// Every knob anywhere, at every INPUT LEVEL, on a chord struck hard.
template <typename AtRandom>
void checkSolved(AtRandom&& knobs) {
    const auto chord = strummedChord(1.0, 48000.0);
    std::minstd_rand random(1);
    Rig rig(knobs(random));
    for (int i = 0; i < 200; ++i) {
        const double gain = std::array{0.1, 1.0, 4.0, 15.8}[static_cast<size_t>(i / 5 % 4)];
        rig.rack.setKnobs(knobs(random));
        const auto out = rig.play(
            0.02, [&](double t) { return gain * chord[static_cast<size_t>(std::lround(t * 48000.0)) % chord.size()]; });
        REQUIRE(allFinite(out));
        REQUIRE(rig.rack.unsolvedSamples() == 0);
    }
}

template <typename EffectKnobs>
void checkNoClickBothWays(const EffectKnobs& a, const EffectKnobs& b) {
    checkNoClick(only(a), only(b));
    checkNoClick(only(b), only(a));
}

// Switches an effect on under low, middle and high notes, soft and hard. The rack's own circuits listen all the time, so
// nothing may swell or chirp while one of them comes in.
template <typename EffectKnobs>
void checkComesInCleanly(EffectKnobs knobs) {
    knobs.on = true;
    const auto on = only(knobs);
    for (const double hz : {82.0, 150.0, 330.0, 660.0})
        for (const double peak : {0.02, 0.1, 0.4}) {
            CAPTURE(hz, peak);
            const auto note = sine(hz, peak);
            Rig rig(switchedOff(on));
            rig.play(0.2, note);
            const auto before = rig.play(0.1, note);
            rig.rack.setKnobs(on);
            auto during = rig.play(0.15, note);
            during.insert(during.begin(), before.back());
            Rig always(on);
            always.play(0.45, note);
            const auto after = always.play(0.1, note);
            CHECK(largestStep(during) <= 1.5 * std::max(largestStep(before), largestStep(after)));
        }
}

double anywhere(std::minstd_rand& random) { return static_cast<double>(random() % 101); }

}  // namespace

// ------------------------------------------------------------------------------------------------------- Every effect

TEST_CASE("comes in cleanly during a note: DYNAMIC FILTER") {
    checkComesInCleanly(FilterKnobs{true, 50, 50, 50, true});
    checkComesInCleanly(FilterKnobs{true, 50, 50, 50, false});
    checkComesInCleanly(FilterKnobs{true, 93, 41, 44, true});
}
TEST_CASE("comes in cleanly during a note: COMPRESSOR") {
    checkComesInCleanly(CompressorKnobs{true, 50, 50});
    checkComesInCleanly(CompressorKnobs{true, 0, 100});
}
TEST_CASE("comes in cleanly during a note: DISTORTION") { checkComesInCleanly(DistortionKnobs{true, 50, 100}); }
TEST_CASE("comes in cleanly during a note: PHASER") {
    checkComesInCleanly(PhaserKnobs{true, 50, 50, 50});
    checkComesInCleanly(PhaserKnobs{true, 50, 50, 100});
}
TEST_CASE("comes in cleanly during a note: EQUALIZER") {
    checkComesInCleanly(EqualizerKnobs{true, 0, 0, 0, 100});
    checkComesInCleanly(EqualizerKnobs{true, 50, 50, 50, 100});
}

TEST_CASE("every effect comes in without a sound when nothing is played") {
    const std::vector<std::pair<const char*, unit::Knobs>> all{
        {"filter", only(FilterKnobs{true, 100, 100, 100, true})},
        {"filter, DOWN", only(FilterKnobs{true, 100, 100, 100, false})},
        {"compressor", only(CompressorKnobs{true, 50, 100})},
        {"Turbo ON", only(unit::OverdriveKnobs{true, 100, 100, true})},
        {"Turbo OFF", only(unit::OverdriveKnobs{true, 100, 100, false})},
        {"distortion", only(DistortionKnobs{true, 100, 100})},
        {"phaser", only(PhaserKnobs{true, 100, 100, 100})},
        {"equalizer, flat", only(EqualizerKnobs{true, 0, 0, 0, 100})},
        {"equalizer, all up", only(EqualizerKnobs{true, 50, 50, 50, 100})},
        {"delay", only(unit::DelayKnobs{true, 100, 100, 100})},
        {"chorus", only(unit::ChorusKnobs{true, 100, 100, 100, 0, 100})}};
    const auto loudest = [](const std::vector<double>& x) {
        return std::max(std::abs(*std::min_element(x.begin(), x.end())), std::abs(*std::max_element(x.begin(), x.end())));
    };
    const auto silence = [](double) { return 0.0; };
    for (const auto& [name, knobs] : all) {
        INFO(name);
        Rig already(knobs);  // as when a song opens with it on
        CHECK(loudest(already.play(0.2, silence)) < 1e-4);
        Rig rig(switchedOff(knobs));
        rig.play(0.1, silence);
        rig.rack.setKnobs(knobs);
        CHECK(loudest(rig.play(0.2, silence)) < 1e-4);
    }
}

// The voltages of the pins where the filter's gain chips push their current out. No part in the rack can take one past the
// 15 V that feeds the chip by more than a diode's 0.7 V, and a model that lets it takes seconds to come back.
TEST_CASE("no chip's output leaves its supply in the filter, however hard the note") {
    constexpr double rate = 96000.0;
    const auto chord = strummedChord(1.0, rate);
    const auto net = engine::parseNetlist(circuits::kFilter, circuits::kModels);
    for (const double sweep : {-0.5, -0.1, -0.02})
        for (const double q : {0.0, 50.0, 100.0}) {
            CAPTURE(sweep, q);
            unit::Circuit circuit(circuits::kFilter);
            circuit.prepare(rate);
            circuit.set(circuit.param("sweep"), sweep);
            circuit.set(circuit.param("q"), unit::filterGains(0.0, unit::filterQVolts(q)).q);
            double highest = 0.0;
            for (const double v : chord) {
                circuit.next(std::clamp(20.0 * v, -13.5, 13.5));
                for (const auto& part : net.elements)
                    if (part.kind == 'A')
                        highest = std::max(highest, std::abs(circuit.nodeVoltage(part.nodes[1])));
            }
            CHECK(highest < 16.0);
            CHECK(circuit.unsolved() == 0);
        }
}

// ------------------------------------------------------------------------------------------------------ Dynamic Filter

// A strum that peaks at -9 on the meter, then a hand on the strings, at 40 different moments.
TEST_CASE("the filter falls silent when the strings do") {
    const auto chord = strummedChord(1.0, 48000.0);
    const double gain = unit::kVoltsAtFullScale * std::pow(10.0, -9.0 / 20.0) /
                        std::abs(*std::max_element(chord.begin(), chord.end(),
                                                   [](double a, double b) { return std::abs(a) < std::abs(b); }));
    for (const auto& [sens, cutoff, q] : {std::array{50.0, 50.0, 50.0}, {50.0, 50.0, 70.0}, {100.0, 50.0, 80.0},
                                          {50.0, 50.0, 100.0}, {100.0, 100.0, 100.0}})
        for (int cut = 0; cut < 40; ++cut) {
            CAPTURE(sens, cutoff, q, cut);
            Rig rig(only(FilterKnobs{true, sens, cutoff, q, true}));
            size_t n = 0;
            rig.play(0.2 + 0.013 * cut, [&](double) { return gain * chord[n++ % chord.size()]; });
            rig.play(0.2, [](double) { return 0.0; });
            CHECK(rms(rig.play(0.05, [](double) { return 0.0; })) < 0.002);
        }
}

TEST_CASE("no click: DYNAMIC FILTER") {
    const FilterKnobs middle{true, 50, 50, 50, true};
    checkNoClickBothWays(FilterKnobs{false, 50, 50, 50, true}, middle);
    checkNoClickBothWays(FilterKnobs{true, 0, 50, 50, true}, FilterKnobs{true, 100, 50, 50, true});
    checkNoClickBothWays(FilterKnobs{true, 50, 0, 50, true}, FilterKnobs{true, 50, 100, 50, true});
    checkNoClickBothWays(FilterKnobs{true, 50, 50, 0, true}, FilterKnobs{true, 50, 50, 100, true});
    checkNoClickBothWays(FilterKnobs{true, 50, 50, 50, false}, middle);
}

TEST_CASE("DYNAMIC FILTER sounds the same at any sample rate") {
    checkAnyRate(only(FilterKnobs{true, 50, 50, 50, true}), 0.05);
}

TEST_CASE("DYNAMIC FILTER is solved with every knob anywhere") {
    checkSolved([](auto& random) {
        return only(FilterKnobs{random() % 4 != 0, anywhere(random), anywhere(random), anywhere(random), random() % 2 == 0});
    });
}

TEST_CASE("UP opens the filter with harder playing and DOWN closes it") {
    // How much of a quiet 2 kHz overtone gets through, under a soft and a hard low note.
    const auto overtone = [](bool up, double peak) {
        const auto note = [peak](double t) { return sine(200, peak)(t) + sine(2000, 0.001)(t); };
        Rig rig(only(FilterKnobs{true, 60, 50, 50, up}));
        rig.play(0.5, note);
        return toDb(amplitudeAt(rig.play(0.1, note), rig.rate, 2000) / 0.001);
    };
    CHECK(overtone(true, 0.3) > overtone(true, 0.01) + 6.0);
    CHECK(overtone(false, 0.3) < overtone(false, 0.01) - 6.0);
}

TEST_CASE("the filter opens in about 40 ms") {
    unit::Circuit smoothing(circuits::kFilterSmoothing);
    constexpr double rate = 96000.0;
    smoothing.prepare(rate);
    int samples = 0;
    while (smoothing.next(1.0) < 0.63 && samples < rate)
        ++samples;
    CHECK(samples / rate == Approx(0.040).margin(0.010));
}

TEST_CASE("CUTOFF and Q sweep and sharpen the filter") {
    const auto at = [](double hz, double cutoff, double q) {
        Rig rig(only(FilterKnobs{true, 0, cutoff, q, true}));
        return gainAt(rig, hz, 0.002);
    };
    CHECK(at(1670, 100, 100) > at(1670, 100, 0) + 8.0);   // 20.3 against 9.6 dB of resonance
    CHECK(at(1670, 100, 100) > at(1670, 0, 100) + 30.0);  // two octaves and a half further down
}

// ---------------------------------------------------------------------------------------------------------- Compressor

TEST_CASE("no click: COMPRESSOR") {
    checkNoClickBothWays(CompressorKnobs{false, 50, 50}, CompressorKnobs{true, 50, 50});
    checkNoClickBothWays(CompressorKnobs{true, 0, 50}, CompressorKnobs{true, 100, 50});
    checkNoClickBothWays(CompressorKnobs{true, 50, 0}, CompressorKnobs{true, 50, 100});
}

TEST_CASE("COMPRESSOR sounds the same at any sample rate") {
    checkAnyRate(only(CompressorKnobs{true, 50, 0}), 0.002);
    checkAnyRate(only(CompressorKnobs{true, 50, 100}), 0.05);
}

TEST_CASE("COMPRESSOR is solved with every knob anywhere") {
    checkSolved([](auto& random) {
        return only(CompressorKnobs{random() % 4 != 0, anywhere(random), anywhere(random)});
    });
}

// ngspice gives 163, 33 and 7 ms for 63% of the lost decibels.
TEST_CASE("ATTACK sets how fast the gain comes back") {
    constexpr double rate = 96000.0;
    for (const auto& [attack, expected] : {std::pair{0.0, 0.163}, {50.0, 0.033}, {100.0, 0.007}}) {
        INFO("ATTACK " << attack);
        unit::Compressor compressor;
        compressor.prepare(rate, 3000.0);
        compressor.setKnobs({true, attack, 50}, true);
        compressor.reset();
        // Decibels of gain over the next so many blocks of 1 ms, at 5 kHz.
        double seconds = 0.0;
        const auto gains = [&](int blocks, double peak) {
            std::vector<double> out;
            for (int block = 0; block < blocks; ++block) {
                double energy = 0.0;
                for (int i = 0; i < 96; ++i) {
                    energy += std::pow(compressor.next(peak * std::sin(2.0 * std::numbers::pi * 5000.0 * seconds)), 2.0);
                    seconds += 1.0 / rate;
                }
                out.push_back(toDb(std::sqrt(energy / 48.0) / peak));
            }
            return out;
        };
        const double low = gains(300, 0.154).back();
        const auto rising = gains(1500, 0.0077);
        const double goal = low + 0.63 * (rising.back() - low);
        const auto there = std::find_if(rising.begin(), rising.end(), [goal](double db) { return db > goal; });
        CHECK(static_cast<double>(there - rising.begin()) / 1000.0 == Approx(expected).epsilon(0.15));
    }
}

TEST_CASE("a dying note rises smoothly and silence stays silent") {
    Rig rig(only(CompressorKnobs{true, 50, 100}));
    const auto dying = [](double t) { return 0.3 * std::exp(-1.5 * t) * std::sin(2.0 * std::numbers::pi * 500.0 * t); };
    rig.play(0.1, dying);
    double before = 0.0, largest = 0.0;
    for (int i = 0; i < 490; ++i) {  // 10 ms each, which is five cycles
        const double level = dbm(rig.play(0.01, dying));
        if (i > 0)
            largest = std::max(largest, std::abs(level - before));
        before = level;
    }
    CHECK(largest < 1.0);
    const auto silence = [](double) { return 0.0; };
    rig.play(10.0, silence);
    CHECK(dbm(rig.play(0.1, silence)) < -90.0);
}

// ---------------------------------------------------------------------------------------------------------- Distortion

TEST_CASE("no click: DISTORTION") {
    checkNoClickBothWays(DistortionKnobs{false, 50, 50}, DistortionKnobs{true, 50, 50});
    checkNoClickBothWays(DistortionKnobs{true, 0, 50}, DistortionKnobs{true, 100, 50});
    checkNoClickBothWays(DistortionKnobs{true, 50, 0}, DistortionKnobs{true, 50, 100});
}

TEST_CASE("DISTORTION sounds the same at any sample rate") { checkAnyRate(only(DistortionKnobs{true, 50, 50}), 0.05); }

TEST_CASE("DISTORTION is solved with every knob anywhere") {
    checkSolved([](auto& random) {
        return only(DistortionKnobs{random() % 4 != 0, anywhere(random), anywhere(random)});
    });
}

// -------------------------------------------------------------------------------------------------------------- Phaser

TEST_CASE("no click: PHASER") {
    checkNoClickBothWays(PhaserKnobs{false, 50, 50, 50}, PhaserKnobs{true, 50, 50, 50});
    checkNoClickBothWays(PhaserKnobs{true, 0, 50, 50}, PhaserKnobs{true, 100, 50, 50});
    checkNoClickBothWays(PhaserKnobs{true, 50, 0, 50}, PhaserKnobs{true, 50, 100, 50});
    checkNoClickBothWays(PhaserKnobs{true, 50, 50, 0}, PhaserKnobs{true, 50, 50, 100});
}

TEST_CASE("PHASER sounds the same at any sample rate") { checkAnyRate(only(PhaserKnobs{true, 0, 0, 50}), 0.05); }

TEST_CASE("PHASER is solved with every knob anywhere") {
    checkSolved([](auto& random) {
        return only(PhaserKnobs{random() % 4 != 0, anywhere(random), anywhere(random), anywhere(random)});
    });
}

// tools/make_reference.py --check phaser: 0.0648 Hz and 6.46 Hz, 73.6 mV either way when slow. At RATE 100 the 10 uF
// capacitor after it leaves 47 mV.
TEST_CASE("RATE and DEPTH move the sweep as far and as fast as the rack's") {
    constexpr double rate = 3000.0;
    struct Swing {
        double hz, lowest, highest;
    };
    const auto swing = [](double rateKnob, double depthKnob, double seconds) {
        unit::PhaserSweep sweep;
        sweep.prepare(rate);
        const auto gains = unit::phaserGains(unit::rateVolts(rateKnob), unit::depthVolts(depthKnob));
        sweep.setControls(gains.rate, gains.depth);
        std::vector<double> volts;
        for (int i = 0; i < static_cast<int>(seconds * rate); ++i)
            volts.push_back(sweep.next());
        std::vector<double> rises;
        for (size_t i = volts.size() / 5; i < volts.size(); ++i)
            if (volts[i - 1] < unit::kPhaserRestVolts && volts[i] >= unit::kPhaserRestVolts)
                rises.push_back(static_cast<double>(i) / rate);
        const auto [low, high] = std::minmax_element(volts.begin() + static_cast<long>(volts.size() / 5), volts.end());
        return Swing{rises.size() < 2 ? 0.0 : static_cast<double>(rises.size() - 1) / (rises.back() - rises.front()),
                     1000.0 * (*low - unit::kPhaserRestVolts), 1000.0 * (*high - unit::kPhaserRestVolts)};
    };
    const auto slow = swing(0, 100, 60.0), fast = swing(100, 100, 3.0), still = swing(50, 0, 10.0);
    CHECK(slow.hz == Approx(0.0648).epsilon(0.02));
    CHECK(slow.highest == Approx(73.6).epsilon(0.02));
    CHECK(slow.lowest == Approx(-73.6).epsilon(0.02));
    CHECK(fast.hz == Approx(6.46).epsilon(0.02));
    CHECK(fast.highest == Approx(47.0).epsilon(0.03));
    CHECK(fast.lowest == Approx(-47.0).epsilon(0.03));
    CHECK(still.highest - still.lowest < 0.1);
}

TEST_CASE("the phaser's sweep keeps moving while the phaser is off") {
    const auto knobs = [](bool on) { return only(PhaserKnobs{on, 60, 100, 50}); };
    const auto note = sine(800, 0.05);
    Rig always(knobs(true)), rested(knobs(false));
    always.play(2.0, note);
    rested.play(1.0, note);
    rested.rack.setKnobs(knobs(true));
    rested.play(1.0, note);
    const auto a = always.play(0.5, note), b = rested.play(0.5, note);
    double furthest = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
        furthest = std::max(furthest, std::abs(a[i] - b[i]));
    CHECK(furthest < 0.02 * std::sqrt(2.0) * rms(a));
}

TEST_CASE("RESONANCE 100 rings but dies away") {
    constexpr double rate = 192000.0;
    constexpr size_t window = 9600;  // 50 ms
    const auto chord = strummedChord(0.3, rate);
    for (int setting = 0; setting < 20; ++setting) {
        INFO("setting " << setting);
        unit::Phaser phaser;
        phaser.prepare(rate, 3000.0);
        phaser.setKnobs({true, 0, 100, 100}, true);
        for (int i = 0; i < setting * 2320; ++i)  // a twentieth of the slowest sweep, 15.4 s
            phaser.updateKnobs();
        phaser.reset();
        size_t n = 0;
        const auto play = [&](size_t samples) {
            std::vector<double> out;
            for (size_t i = 0; i < samples; ++i, ++n) {
                if (n % 64 == 0)
                    phaser.updateKnobs();
                out.push_back(phaser.next(n < chord.size() ? 4.0 * chord[n] : 0.0));
            }
            return rms(out);
        };
        const double loud = play(chord.size());
        double seconds = 0.0, level = loud;
        for (; seconds < 3.0 && level > 0.001 * loud; seconds += 0.05)
            level = play(window);
        CHECK(level <= 0.001 * loud);
    }
}

// ----------------------------------------------------------------------------------------------------------- Equalizer

TEST_CASE("no click: EQUALIZER") {
    checkNoClickBothWays(EqualizerKnobs{false, 0, 0, 0, 70}, EqualizerKnobs{true, 0, 0, 0, 70});
    checkNoClickBothWays(EqualizerKnobs{true, -50, 0, 0, 70}, EqualizerKnobs{true, 50, 0, 0, 70});
    checkNoClickBothWays(EqualizerKnobs{true, 0, -50, 0, 70}, EqualizerKnobs{true, 0, 50, 0, 70});
    checkNoClickBothWays(EqualizerKnobs{true, 0, 0, -50, 70}, EqualizerKnobs{true, 0, 0, 50, 70});
}

// Jumped from 100 to 0, OUT LEVEL thumps by 22 mV, as the rack's own circuit does: its chip lets a small steady current
// through, and Roland's resistors take only most of it away. Nobody can turn it that fast.
TEST_CASE("OUT LEVEL turned quickly by hand does not click") {
    const auto note = sine(200, 0.1);
    for (const bool up : {true, false}) {
        const auto knobs = [up](double way) { return only(EqualizerKnobs{true, 0, 0, 0, 100.0 * (up ? way : 1.0 - way)}); };
        Rig rig(knobs(0.0));
        rig.play(0.5, note);
        const double before = largestStep(rig.play(0.1, note));
        double during = 0.0;
        for (int step = 1; step <= 20; ++step) {  // 0.2 s, moved 100 times a second
            rig.rack.setKnobs(knobs(step / 20.0));
            during = std::max(during, largestStep(rig.play(0.01, note)));
        }
        rig.play(0.5, note);
        CHECK(during <= 1.5 * std::max(before, largestStep(rig.play(0.1, note))));
    }
}

TEST_CASE("EQUALIZER sounds the same at any sample rate") {
    checkAnyRate(only(EqualizerKnobs{true, 50, -50, 50, 70}), 0.05);
}

TEST_CASE("EQUALIZER is solved with every knob anywhere") {
    checkSolved([](auto& random) {
        const auto band = [&random] { return anywhere(random) - 50.0; };
        return only(EqualizerKnobs{random() % 4 != 0, band(), band(), band(), anywhere(random)});
    });
}
