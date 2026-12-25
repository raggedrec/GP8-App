#include "unit/Controls.h"

#include "unit/ToneChip.h"
#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace unit {

double toneVolts(double tone0to100) { return 5.0 * tone0to100 / 100.0; }
double driveVolts(double drive0to100) { return 5.0 * (1.0 - drive0to100 / 100.0); }

namespace {

// IC52 in the overdrive and IC56 in the distortion. Pin 6: R173 or R200 to +15 V, the knob's own resistor and the 4.7K
// in the control voltage's line, R169 or R210 to ground. Pin 7: R172 and R170, or R206 and R209. Pin 3: R165 and R167,
// or R207 and R208.
ToneGains toneGains(double volts, double knobOhms) {
    const auto gains = toneChipGains<2>({joined({{15.0, 470e3}, {volts, knobOhms + 4.7e3}, {0.0, 4.7e3}}),
                                         joined({{15.0, 100e3}, {0.0, 2.2e3}})},
                                        {82e3, 1.5e3});
    return {gains[0], gains[1]};
}

}  // namespace

ToneGains overdriveTone(double volts) { return toneGains(volts, 150e3); }   // R171
ToneGains distortionTone(double volts) { return toneGains(volts, 120e3); }  // R329

double driveOhms(double volts, double trimAmps) {
    // The control voltage passes 4.7K, then splits between R314 and R317 (4.7K each), which feed the two lamps.
    constexpr double seriesOhms = 4.7e3 + 4.7e3 / 2.0;
    const double lampAmps = trimAmps + volts / seriesOhms / 2.0;
    return std::min(kOptoOhms * std::pow(lampAmps / kOptoAtAmps, -kOptoSlope), kOptoMaxOhms);
}

double sensVolts(double sens0to100) { return 5.0 * sens0to100 / 100.0; }
double filterQVolts(double q0to100) { return 5.0 * (1.0 - q0to100 / 100.0); }
double cutoffVolts(double cutoff0to100) { return 5.0 * (1.0 - cutoff0to100 / 100.0); }

FilterGains filterGains(double sens, double q) {
    // Pins 6 and 7 of IC60: R267 and R266 with the 4.7K in each control voltage's line, R247 and R248 to ground.
    const auto pin = [](double volts) { return joined({{volts, 47e3 + 4.7e3}, {0.0, 4.7e3}}); };
    const auto gains = toneChipGains<2>({pin(q), pin(sens)}, {82e3, 1.5e3});  // R251 and R246
    return {gains[0], gains[1]};
}

double sweepGain(double volts) {
    constexpr double from = 0.04, corner = 0.005;
    const double above = volts - from;
    // A straight line with a rounded corner, written so that it cannot overflow.
    const double rounded = std::max(above, 0.0) + corner * std::log1p(std::exp(-std::abs(above) / corner));
    return -0.5 * rounded / (1.0 - from);
}

double attackVolts(double attack0to100) { return 5.0 * attack0to100 / 100.0; }
double sustainVolts(double sustain0to100) { return 5.0 * (1.0 - sustain0to100 / 100.0); }

double attackGain(double volts) {
    // Pin 6 of IC68: R297 with the 4.7K in the control voltage's line, R298 to ground. The other half is not used.
    return toneChipGains<2>({joined({{volts, 47e3 + 4.7e3}, {0.0, 4.7e3}}), ControlPin{0.0, 1.0}},
                            {82e3, 1.5e3})[0];  // R293 and R295
}

// Op-amp 67a, which turns SUSTAIN's voltage over and lifts it.
double compressorCeiling(double volts) {
    constexpr double feedback = 150e3;                                    // R287
    return 15.0 * feedback / 220e3 - volts * feedback / (82e3 + 4.7e3);  // R288, R286
}

ChipGain logGain(double pin2Volts, double setAmps) {
    constexpr double voltsPerDecibel = 5.9e-3;
    const double gain = std::pow(10.0, pin2Volts / voltsPerDecibel / 20.0);
    return {gain, setAmps / (1.0 + gain)};
}

double distVolts(double dist0to100) { return 5.0 * (1.0 - dist0to100 / 100.0); }

ChipGain distortionChip(double volts) {
    // Op-amp 54a turns DIST's voltage over and lifts it: R190, R189, R188.
    const double lifted = 15.0 * 100e3 / 180e3 - volts * 100e3 / (47e3 + 4.7e3);
    // Pin 2 of IC53: R183, R182, and R184 with R178 to trimmer VR6, which sits near 0 V behind R179, R180 and itself.
    const double pin2 = joined({{lifted, 33e3}, {0.0, 1e3}, {0.0, 47.0 + 100e3 + 35.25e3}}).volts;
    return logGain(pin2, kDistortionChipAmps);
}

double rateVolts(double rate0to100) { return 5.0 * rate0to100 / 100.0; }
double depthVolts(double depth0to100) { return 5.0 * depth0to100 / 100.0; }
double resonanceVolts(double resonance0to100) { return 5.0 * resonance0to100 / 100.0; }

namespace {

// The phaser's, the delay's and the chorus's knobs reach their chips through the 4.7K in the control voltage's line and
// 47K, with 4.7K to ground. Pin 3 of these chips has 82K and 1.5K.
ControlPin plainPin(double volts) { return joined({{volts, 47e3 + 4.7e3}, {0.0, 4.7e3}}); }

}  // namespace

PhaserGains phaserGains(double rate, double depth) {
    const auto gains = toneChipGains<2>({plainPin(rate), plainPin(depth)}, {82e3, 1.5e3});  // R371, R367, R370, R368
    return {gains[0], gains[1]};
}

double resonanceGain(double volts) {
    return toneChipGains<2>({plainPin(volts), plainPin(volts)}, {82e3, 1.5e3})[0];  // R326, R325
}

double phaserStage(double pin9Volts) {
    // 68K from the input and 68K from the output meet at 560 ohm, so the chip sees 1/123 of the two together.
    constexpr double seen = 1.0 / (68e3 * (2.0 / 68e3 + 1.0 / 560.0));
    const double corner = kPhaserStageHzFarads * std::exp2(-pin9Volts / kPhaserVoltsPerOctave);
    return -2.0 * std::numbers::pi * corner / seen;
}

double noiseCellGain(double levelAmps) { return 2.0 * levelAmps / 140e-6; }

double bandVolts(double bandMinus50to50) { return 5.0 * (bandMinus50to50 + 50.0) / 100.0; }
double outLevelVolts(double outLevel0to100) { return 5.0 * outLevel0to100 / 100.0; }

EqualizerGains equalizerGains(double hi, double mid, double lo, double level) {
    // Pins 7 and 6 of IC88 and pin 6 of IC89: R454 to R456, R451 to R453 and R448 to R450. Pin 7 of IC89: R446, R447.
    const auto band = [](double volts) {
        return joined({{volts, 150e3 + 4.7e3}, {15.0, 560e3}, {0.0, 4.7e3}});
    };
    // Both chips share pin 3, with R477 and R483, and have 1K at pin 5: R482 and R489.
    const auto gains = toneChipGains<4>({band(hi), band(mid), band(lo), joined({{level, 47e3 + 4.7e3}, {0.0, 4.7e3}})},
                                        {47e3, 1e3, 2, 1e3});
    return {gains[0], gains[1], gains[2], gains[3]};
}

double delayVolts(double knob0to100) { return 5.0 * knob0to100 / 100.0; }

DelayGains delayGains(double feedback, double level) {
    const auto gains = toneChipGains<2>({plainPin(feedback), plainPin(level)}, {82e3, 1.5e3});  // IC91
    return {gains[0], gains[1]};
}

ChorusGains chorusGains(double feedback, double level) {
    // E.LEVEL's line feeds pin 7 of both chips, so each pin sees it with twice the ohms.
    auto shared = plainPin(level);
    shared.ohms *= 2.0;
    const auto first = toneChipGains<2>({plainPin(feedback), shared}, {82e3, 1.5e3});          // IC83
    const auto second = toneChipGains<2>({shared, ControlPin{0.0, 1.0}}, {82e3, 1.5e3});  // IC82, whose other half rests
    return {first[0], first[1], second[0]};
}

double delayLossDb(double feedback0to100) {
    constexpr double leastDb = 3.6;  // at F.BACK 100: ngspice, tools/make_reference.py
    const auto gain = [](double knob) { return delayGains(delayVolts(knob), 0.0).feedback; };
    return leastDb + 20.0 * std::log10(gain(100.0) / gain(feedback0to100));
}
double chorusLossDb(double feedback0to100) {
    constexpr double leastDb = 0.19;  // the same
    const auto gain = [](double knob) { return chorusGains(delayVolts(knob), 0.0).feedback; };
    return leastDb + 20.0 * std::log10(gain(100.0) / gain(feedback0to100));
}

double chorusHz(double rate0to100) {
    return kChorusSlowestHz * std::pow(kChorusFastestHz / kChorusSlowestHz, rate0to100 / 100.0);
}
double chorusDepthMs(double depth0to100) { return kChorusDepthMs * depth0to100 / 100.0; }
double chorusPreDelayMs(double preDelay0to100) {
    return kChorusLeastMs + (kChorusMostMs - kChorusLeastMs) * preDelay0to100 / 100.0;
}

double masterVolts(double master0to100) { return 5.0 * master0to100 / 100.0; }
double masterGain(double volts) { return sweepGain(joined({{volts, 47e3 + 4.7e3}, {0.0, 12e3}}).volts); }  // R403, R401

void KnobFilter::prepare(double updatesPerSecond, double seconds) {
    step = 1.0 - std::exp(-1.0 / (updatesPerSecond * seconds));
}

void KnobFilter::set(double volts, bool jump) noexcept {
    target = volts;
    if (jump)
        value = volts;
}

bool KnobFilter::move() noexcept {
    constexpr double closeEnough = 1e-6;  // volts, of 5
    if (value == target)
        return false;
    value += (target - value) * step;
    if (std::abs(target - value) < closeEnough)
        value = target;
    return true;
}

}  // namespace unit
