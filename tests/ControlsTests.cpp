#include "unit/Controls.h"
#include "unit/ToneChip.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using namespace unit;

// Worked out separately from the resistors around IC52, the two 30K resistors inside it, and the current its pins draw.
TEST_CASE("TONE sets how much treble the tone chip lets through") {
    CHECK(overdriveTone(toneVolts(0)).treble == Approx(0.023).margin(0.003));
    CHECK(overdriveTone(toneVolts(50)).treble == Approx(0.250).margin(0.01));
    CHECK(overdriveTone(toneVolts(100)).treble == Approx(0.782).margin(0.01));
    CHECK(overdriveTone(toneVolts(50)).sum == Approx(0.946).margin(0.01));
}

TEST_CASE("the tone chip's pins that share pin 3 affect each other") {
    const Pin3 shared{47e3, 1e3, 2, 1e3};
    const auto low = toneChipGains<2>({{{0.2, 4.4e3}, {0.0, 4.4e3}}}, shared);
    const auto high = toneChipGains<2>({{{0.2, 4.4e3}, {0.45, 4.4e3}}}, shared);
    CHECK(low[0] == Approx(0.0622).margin(0.001));
    CHECK(high[0] == Approx(0.0544).margin(0.001));  // pin 3 carries less current, so it sits higher
}

TEST_CASE("several resistors to one pin") {
    const auto pin = joined({{15.0, 100e3}, {0.0, 2.2e3}});
    CHECK(pin.volts == Approx(0.3229).epsilon(1e-3));
    CHECK(pin.ohms == Approx(2152.6).epsilon(1e-3));
}

// At DRIVE 100, the resistances at which ngspice gives Roland's published levels.
TEST_CASE("DRIVE sets the light-controlled resistor") {
    CHECK(driveOhms(driveVolts(100), kTurboOnTrimAmps) == Approx(221.8e3).epsilon(0.01));
    CHECK(driveOhms(driveVolts(100), kTurboOffTrimAmps) == Approx(499.4e3).epsilon(0.01));
    CHECK(driveOhms(driveVolts(0), kTurboOnTrimAmps) == Approx(18.86e3).epsilon(0.01));
    CHECK(driveOhms(driveVolts(100), 1e-9) == Approx(5e6));  // never higher than the part can go
}

TEST_CASE("more DRIVE always means more gain") {
    for (const double trim : {kTurboOnTrimAmps, kTurboOffTrimAmps})
        for (int drive = 0; drive < 100; ++drive) {
            INFO("DRIVE " << drive);
            CHECK(driveOhms(driveVolts(drive + 1), trim) > driveOhms(driveVolts(drive), trim));
        }
}

TEST_CASE("a knob glides at the rack's own speed") {
    KnobFilter knob;
    knob.prepare(3000.0, 0.022);
    knob.set(1.0, true);
    CHECK(knob.volts() == Approx(1.0));
    CHECK_FALSE(knob.move());
    knob.set(2.0, false);
    for (int i = 0; i < 66; ++i)  // 0.022 s
        CHECK(knob.move());
    CHECK(knob.volts() - 1.0 == Approx(0.632).epsilon(0.01));
    for (int i = 0; i < 3000; ++i)
        knob.move();
    CHECK(knob.volts() == 2.0);
    CHECK_FALSE(knob.move());  // it has arrived, so nothing needs working out again
}
