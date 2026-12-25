#include "unit/PhaserSweep.h"

#include "unit/Controls.h"
#include "unit/UnitSettings.h"

#include "engine/Devices.h"

#include <algorithm>
#include <cmath>

namespace unit {

namespace {

double shareIn(double seconds, double timeConstant) { return 1.0 - std::exp(-seconds / timeConstant); }

}  // namespace

void PhaserSweep::prepare(double rate) {
    seconds = 1.0 / rate;
    const double behind = 1.0 / (1.0 / 2.2e3 + 1.0 / kPhaserRestOhms + 1.0 / 270e3);  // R372, R376, R378
    smoothing = shareIn(seconds, behind * 10e-6);                                     // C182
    reset();
}

void PhaserSweep::reset() noexcept {
    triangle = before = pin9 = 0.0;
    direction = 1.0;
}

void PhaserSweep::setControls(double rateGain, double depthGain) noexcept {
    // 75a swings from one limit to the other. R363 always passes a little of it on to C180, and RATE passes more.
    slope = engine::OpAmp::kMostVolts * (1.0 / 4.7e6 + rateGain / 47e3) / 1e-6;
    // The triangle through R369, DEPTH, and then R377 beside R378 and what follows.
    const double behind = 1.0 / (1.0 / 2.2e3 + 1.0 / kPhaserRestOhms);
    reach = depthGain / 47e3 * 47e3 / (47e3 + 270e3 + behind) * behind;
}

double PhaserSweep::next() noexcept {
    constexpr double turn = engine::OpAmp::kMostVolts * 39e3 / 47e3;  // R365 and R366 set where 75a flips
    triangle += direction * slope * seconds;
    if (std::abs(triangle) > turn) {
        triangle = std::copysign(2.0 * turn - std::abs(triangle), triangle);
        direction = -direction;
    }
    const double now = reach * triangle;
    pin9 += smoothing * (0.5 * (before + now) - pin9);
    before = now;
    return kPhaserRestVolts + pin9;
}

void NoiseLevel::prepare(double rate) {
    inputStep = shareIn(1.0 / rate, kNoiseInputOhms * 10e-6);  // C116 and C118
    averageStep = shareIn(1.0 / rate, 10e3 * 1e-6);            // 10K in the chip, C115 and C120
    riseStep = shareIn(1.0 / rate, 10.0 * 10e-6);              // C114 and C119, charged at once
    fallStep = shareIn(1.0 / rate, 10e3 * 10e-6);              // and emptied through 10K in the chip
    reset();
}

void NoiseLevel::reset() noexcept {
    input = 0.0;
    average = held = kNoiseLeastAmps;
}

double NoiseLevel::next(double volts) noexcept {
    const double amps = std::min(std::abs(volts - input) / kNoiseInputOhms + kNoiseLeastAmps, kNoiseMostAmps);
    input += inputStep * (volts - input);
    average += averageStep * (amps - average);
    held += (average > held ? riseStep : fallStep) * (average - held);
    return held;
}

}  // namespace unit
