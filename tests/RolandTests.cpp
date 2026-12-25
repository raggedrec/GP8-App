// Roland's own published figures. These are the only checks that do not depend on our reading of the schematic.
// GP-8 Service Notes, page 9.
#include "UnitRig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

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
    Rig rig(only({true, 50, 100, true}));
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
