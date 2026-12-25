// Roland's own published figures. These are the only checks that do not depend on our reading of the schematic.
// GP-8 Service Notes, page 9.
#include "UnitRig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <vector>
#include <utility>
#include <array>
#include <numeric>

using Catch::Approx;

namespace {
double level(const unit::OverdriveKnobs& knobs) {
    Rig rig(only(knobs));
    rig.play(0.5, sine(1000, kTestPeak));
    return dbm(rig.play(0.5, sine(1000, kTestPeak)));
}
}  // namespace

TEST_CASE("Roland: overdrive level, Turbo ON") {
    const double measured = level({true, 50, 100, true});
    CHECK(measured == Approx(-20.0).margin(2.0));  // Roland's tolerance
    CHECK(measured == Approx(-20.0).margin(0.5));  // our trimmer setting
}

TEST_CASE("Roland: overdrive level, Turbo OFF") {
    const double measured = level({true, 50, 100, false});
    CHECK(measured == Approx(-25.0).margin(2.0));
    CHECK(measured == Approx(-25.0).margin(0.5));
}

TEST_CASE("Roland: with the effect off, the unit is as loud as the guitar") {
    CHECK(level({false, 50, 100, true}) == Approx(-60.0).margin(0.15));
}

TEST_CASE("Roland: overdrive waveform") {
    Rig rig(only(unit::OverdriveKnobs{true, 50, 100, true}));
    const auto square = [](double t) { return std::fmod(t * 200.0, 1.0) < 0.5 ? 0.06 : -0.06; };
    rig.play(0.5, square);
    const auto wave = rig.play(0.01, square);  // two cycles of 240 samples
    const double top = *std::max_element(wave.begin(), wave.end());
    const double bottom = *std::min_element(wave.begin(), wave.end());
    CHECK(top - bottom == Approx(1.0).margin(0.15));  // the height on Roland's drawing
    CHECK(std::abs(top + bottom) < 0.08);             // "balanced"

    // Each top slopes down before it ends, as drawn: by 32% of its height. It ends at the spike where the input turns,
    // which is 240 samples after the one before.
    const auto peak = std::max_element(wave.begin(), wave.begin() + 240);
    const auto fall = std::find_if(peak, wave.end(), [](double v) { return v < 0.0; });
    REQUIRE(fall - wave.begin() > 15);
    CHECK(1.0 - *(fall - 12) / top == Approx(0.32).margin(0.06));
}

// The owner's manual gives 35 dB of compression. The amplifier before the compressor adds 15 dB, and SEND takes them off.
TEST_CASE("Roland: 35 dB of compression") {
    std::vector<double> levels;
    for (const double in : {-50.0, -40.0, -30.0, -15.0}) {
        Rig rig(only(unit::CompressorKnobs{true, 50, 100}));
        const auto note = sine(1000, kTestPeak * std::pow(10.0, (in + 60.0) / 20.0));
        rig.play(0.5, note);
        levels.push_back(dbm(rig.play(0.1, note)));
    }
    const auto [least, most] = std::minmax_element(levels.begin(), levels.end());
    CHECK(*most - *least < 1.5);
}

// Service notes page 9: with no sound, trimmer VR6 is set until pin 8 of IC54 shows -25 mV, at DIST 0 and at DIST 100.
TEST_CASE("Roland: distortion offset") {
    for (const double dist : {0.0, 100.0}) {
        INFO("DIST " << dist);
        unit::Distortion distortion;
        distortion.prepare(192000.0, 3000.0);
        distortion.setKnobs({true, 50, dist}, true);
        distortion.reset();
        distortion.next(0.0);
        CHECK(distortion.clipperVolts() == Approx(-0.025).margin(0.010));
    }
}

// Service notes page 9: a 400 Hz square wave of 200 mV, every control at 0. The six humps and the end of the half-wave
// are read off Roland's drawing.
TEST_CASE("Roland: phaser waveform") {
    constexpr double rate = 192000.0;
    constexpr size_t half = 240;  // samples in half a cycle
    unit::Phaser phaser;
    phaser.prepare(rate, 3000.0);
    phaser.setKnobs({true, 0, 0, 0}, true);
    phaser.reset();
    auto play = [&phaser, n = size_t{0}](size_t samples) mutable {
        std::vector<double> out;
        for (size_t i = 0; i < samples; ++i, ++n)
            out.push_back(phaser.next(n % (2 * half) < half ? 0.1 : -0.1));
        return out;
    };
    play(160 * 2 * half);  // 0.4 s
    auto wave = play(2 * half);
    const double middle = std::accumulate(wave.begin(), wave.end(), 0.0) / static_cast<double>(wave.size());
    wave.resize(half);

    std::vector<std::pair<double, double>> humps;  // milliseconds, millivolts
    constexpr size_t near = 6;                     // 0.03 ms
    for (size_t i = near + 1; i + near < half; ++i) {
        const auto [low, high] = std::minmax_element(&wave[i - near], &wave[i + near] + 1);
        if (wave[i] == *low || wave[i] == *high)
            humps.emplace_back(1000.0 * static_cast<double>(i) / rate, 1000.0 * (wave[i] - middle));
    }
    const std::array<std::pair<double, double>, 6> drawn{
        {{0.068, 38}, {0.148, -8}, {0.246, 22}, {0.394, -26}, {0.583, 20}, {0.856, -34}}};
    REQUIRE(humps.size() >= drawn.size());
    for (size_t i = 0; i < drawn.size(); ++i) {
        CHECK(humps[i].first == Approx(drawn[i].first).margin(0.05));
        CHECK(humps[i].second == Approx(drawn[i].second).margin(10.0));
    }
    CHECK(1000.0 * (wave.back() - middle) == Approx(51.0).margin(10.0));
}

// The owner's manual gives 15 dB either way for each band.
TEST_CASE("Roland: each equalizer band gives 15 dB") {
    const auto level = [](const unit::EqualizerKnobs& knobs, double hz) {
        Rig rig(only(knobs));
        rig.play(0.5, sine(hz, 0.03));
        return toDb(amplitudeAt(rig.play(0.2, sine(hz, 0.03)), rig.rate, hz));
    };
    const auto check = [&level](double hz, const unit::EqualizerKnobs& up, const unit::EqualizerKnobs& down) {
        INFO(hz << " Hz");
        const double flat = level({true, 0, 0, 0, 70}, hz);
        CHECK(level(up, hz) - flat == Approx(15.0).margin(2.0));
        CHECK(level(down, hz) - flat == Approx(-15.0).margin(2.0));
    };
    check(10000, {true, 50, 0, 0, 70}, {true, -50, 0, 0, 70});
    check(1000, {true, 0, 50, 0, 70}, {true, 0, -50, 0, 70});
    check(50, {true, 0, 0, 50, 70}, {true, 0, 0, -50, 70});
}

// The owner's manual: with everything off, 1 kHz at -20 dBm comes out at -20 dBm with MASTER VOLUME at 70.
TEST_CASE("Roland: -20 dBm in gives -20 dBm out at MASTER VOLUME 70") {
    Rig rig(allOff(unit::Socket::output));
    const auto note = sine(1000, 100.0 * kTestPeak);  // 40 dB above -60 dBm
    rig.play(0.5, note);
    const auto left = rig.play(0.5, note);
    CHECK(dbm(left) == Approx(-20.0).margin(0.5));
    CHECK(rig.right == left);  // nothing has split the sound yet
}
