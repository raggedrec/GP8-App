#include "unit/Controls.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using namespace unit;

// Worked out by hand from the resistors around pins 3 and 6 of IC52.
TEST_CASE("TONE sets the treble chip's control voltage") {
    CHECK(trebleControlVolts(toneVolts(0)) == Approx(-0.1253).margin(2e-4));
    CHECK(trebleControlVolts(toneVolts(50)) == Approx(-0.0523).margin(2e-4));
    CHECK(trebleControlVolts(toneVolts(100)) == Approx(0.0207).margin(2e-4));
}

// At DRIVE 100, the resistances at which ngspice gives Roland's published levels.
TEST_CASE("DRIVE sets the light-controlled resistor") {
    CHECK(driveOhms(driveVolts(100), kTurboOnTrimAmps) == Approx(351e3).epsilon(0.01));
    CHECK(driveOhms(driveVolts(100), kTurboOffTrimAmps) == Approx(1265e3).epsilon(0.01));
    CHECK(driveOhms(driveVolts(0), kTurboOnTrimAmps) == Approx(19.3e3).epsilon(0.01));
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
    knob.snapTo(1.0);
    CHECK(knob.next(1.0) == Approx(1.0));
    double value = 0.0;
    for (int i = 0; i < 66; ++i)  // 0.022 s
        value = knob.next(2.0);
    CHECK(value - 1.0 == Approx(0.632).epsilon(0.01));
    for (int i = 0; i < 3000; ++i)
        value = knob.next(2.0);
    CHECK(value == Approx(2.0));
}
