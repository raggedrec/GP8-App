#include "unit/Controls.h"
#include "unit/ToneChip.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>

using Catch::Approx;
using namespace unit;

namespace {
double toDecibels(double ratio) { return 20.0 * std::log10(ratio); }
}  // namespace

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

// Mitsubishi's curve for the M5207L: nothing up to 0.04 V, then a straight line through -0.5 at 1 V.
TEST_CASE("the filter's sweep chip passes more with more voltage") {
    CHECK(sweepGain(-0.5) == Approx(0.0).margin(1e-9));
    CHECK(sweepGain(0.04) == Approx(-0.0018).margin(0.0002));  // the corner is rounded
    CHECK(sweepGain(0.268) == Approx(-0.1188).margin(0.0005));
    CHECK(sweepGain(1.0) == Approx(-0.5).margin(0.0005));
    CHECK(sweepGain(5.0) == Approx(-2.583).margin(0.001));
}

TEST_CASE("Q and SENS share a chip") {
    const auto low = filterGains(sensVolts(0), filterQVolts(0)), middle = filterGains(sensVolts(50), filterQVolts(50));
    CHECK(low.q == Approx(0.998).margin(0.001));  // more of it means less resonance
    CHECK(low.sens < 0.001);
    CHECK(middle.q == Approx(0.2198).margin(0.001));
    CHECK(middle.sens == Approx(0.2198).margin(0.001));
}

// NEC's data sheet for the uPC1252H2: 5.9 mV per decibel.
TEST_CASE("the compressor's gain chip works in decibels") {
    CHECK(logGain(0.0, 2.25e-3).gain == Approx(1.0));
    CHECK(logGain(0.0, 2.25e-3).mostAmps == Approx(1.125e-3));
    CHECK(logGain(0.118, 2.25e-3).gain == Approx(10.0));  // 20 dB
    CHECK(logGain(-0.118, 2.25e-3).gain == Approx(0.1));
    CHECK(logGain(0.118, 2.25e-3).mostAmps == Approx(2.25e-3 / 11.0));
}

TEST_CASE("SUSTAIN raises the ceiling of the compressor's gain, ATTACK opens the way back up") {
    CHECK(compressorCeiling(sustainVolts(0)) == Approx(1.577).margin(0.005));
    CHECK(compressorCeiling(sustainVolts(100)) == Approx(10.227).margin(0.005));
    CHECK(attackGain(attackVolts(0)) < 0.001);
    CHECK(attackGain(attackVolts(50)) == Approx(0.2263).margin(0.002));
    CHECK(attackGain(attackVolts(100)) == Approx(0.998).margin(0.002));
}

TEST_CASE("DIST sets the gain of the distortion's chip") {
    CHECK(toDecibels(distortionChip(distVolts(0)).gain) == Approx(-6.6).margin(0.1));
    CHECK(toDecibels(distortionChip(distVolts(50)).gain) == Approx(17.3).margin(0.1));
    CHECK(toDecibels(distortionChip(distVolts(100)).gain) == Approx(41.2).margin(0.1));
}

TEST_CASE("the distortion's TONE goes a little further than the overdrive's") {
    CHECK(distortionTone(toneVolts(0)).treble == Approx(0.0233).margin(0.003));
    CHECK(distortionTone(toneVolts(100)).treble == Approx(0.900).margin(0.02));
    CHECK(distortionTone(toneVolts(50)).sum == Approx(0.946).margin(0.01));
}

// IR3109: 250 Hz with 240 pF at 0 V, and twice as high for every 19 mV down.
TEST_CASE("the phaser's stages move an octave for every 19 mV") {
    const auto cornerHz = [](double volts) {
        const double divider = 1.0 / (68e3 * (2.0 / 68e3 + 1.0 / 560.0));
        return -phaserStage(volts) * divider / (2.0 * std::numbers::pi * 470e-12);
    };
    CHECK(cornerHz(0.0) == Approx(127.7).epsilon(0.001));
    CHECK(cornerHz(-0.019) == Approx(255.3).epsilon(0.001));
    CHECK(cornerHz(kPhaserRestVolts) == Approx(1830.0).epsilon(0.01));
}

TEST_CASE("RATE, DEPTH and RESONANCE open their gain chips") {
    CHECK(phaserGains(rateVolts(0), depthVolts(0)).rate < 0.0002);
    CHECK(phaserGains(rateVolts(100), depthVolts(100)).rate == Approx(0.9975).margin(0.0005));
    CHECK(phaserGains(rateVolts(100), depthVolts(0)).depth < 0.0002);
    CHECK(resonanceGain(resonanceVolts(0)) < 0.0002);
    CHECK(resonanceGain(resonanceVolts(50)) == Approx(0.220).margin(0.005));
    CHECK(resonanceGain(resonanceVolts(100)) == Approx(0.9975).margin(0.0005));
}

// ngspice's settings in tools/make_reference.py come from a second copy of these formulas.
TEST_CASE("the equalizer's four controls share one pin") {
    const auto at = [](double band, double level) {
        return equalizerGains(bandVolts(band), bandVolts(band), bandVolts(band), outLevelVolts(level));
    };
    CHECK(at(0, 70).hi == Approx(0.0603).margin(0.0005));
    CHECK(at(0, 70).level == Approx(0.6427).margin(0.003));
    CHECK(at(50, 70).mid / at(0, 70).mid == Approx(6.6).margin(0.5));  // about 16 dB
    CHECK(at(0, 70).lo / at(-50, 70).lo > 6.0);
    CHECK(at(0, 0).level < 0.0001);
}

// Worked out by hand: 47K and 4.7K from the knob's voltage, 12K to ground, and a straight line from 40 mV to 1 V.
TEST_CASE("MASTER VOLUME follows the chip") {
    CHECK(masterVolts(50) == Approx(2.5));
    CHECK(masterGain(0.0) == Approx(0.0).margin(1e-5));
    CHECK(masterGain(0.5) == Approx(-0.028).margin(0.001));
    CHECK(masterGain(2.5) == Approx(-0.2245).margin(0.001));
    CHECK(masterGain(3.5) == Approx(-0.3226).margin(0.001));
    CHECK(masterGain(5.0) == Approx(-0.4697).margin(0.001));
}

TEST_CASE("E.LEVEL and F.BACK follow the delay's chip") {
    const auto quiet = delayGains(delayVolts(0), delayVolts(0)), loud = delayGains(delayVolts(100), delayVolts(100));
    CHECK(quiet.feedback < 0.03);
    CHECK(quiet.level < 0.03);
    CHECK(loud.feedback == Approx(loud.level));
    CHECK(loud.level > 0.7);
    CHECK(delayGains(delayVolts(100), 0.0).feedback > delayGains(delayVolts(50), 0.0).feedback);
}

TEST_CASE("E.LEVEL and F.BACK follow the chorus's two chips") {
    for (const double level : {0.0, 50.0, 100.0}) {
        const auto gains = chorusGains(0.0, delayVolts(level));
        CHECK(gains.left == Approx(gains.right).margin(0.01));
    }
    CHECK(chorusGains(delayVolts(100), 0.0).feedback > 0.7);
    // F.BACK shares a chip with the left side, and takes a little of its level away.
    CHECK(chorusGains(delayVolts(100), delayVolts(50)).left < chorusGains(0.0, delayVolts(50)).left - 0.01);
    CHECK(chorusGains(0.0, delayVolts(100)).left < delayGains(0.0, delayVolts(100)).level);  // one line feeds two pins
}
