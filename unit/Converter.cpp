#include "unit/Converter.h"

#include "unit/Controls.h"
#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace unit {

void ChipClock::prepare(double rackRate, double chipHz) noexcept {
    step = std::min(1.0, chipHz / rackRate);
    reset();
}

int toCode(double volts) noexcept {
    return static_cast<int>(std::clamp(volts, 0.0, 5.0) / kVoltsPerCode + 0.5);
}

NoiseGain::NoiseGain() : level(kConverterRiseSeconds, kConverterFallSeconds) {}

void NoiseGain::prepare(double rate) noexcept {
    interval = std::max(1, static_cast<int>(std::lround(rate / 96000.0)));
    level.prepare(rate / interval);
    reset();
}

void NoiseGain::reset() noexcept {
    level.reset();
    gain.jump(noiseCellGain(kNoiseLeastAmps));
    until = 0;
}

double NoiseGain::next(double volts) noexcept {
    if (until == 0) {
        until = interval;
        gain.head(noiseCellGain(level.next(volts)), interval);
    }
    --until;
    return gain.next();
}

// Q40, Q43 and Q44 before the delay's converter. The chorus has the same values.
ConverterInput::ConverterInput()
    : filter{{0.0022e-6, 0.0012e-6}, {0.0033e-6, 220e-12}, {0.0082e-6, 100e-12}}, squeeze(circuits::kConverterSqueeze),
      gainParam(squeeze.param("squeeze")), feedbackParam(squeeze.param("back")) {}

void ConverterInput::prepare(double rate) noexcept {
    filter.prepare(rate);
    squeeze.prepare(rate);
    gain.prepare(rate);
    reset();
    squeeze.set(feedbackParam, 0.0);
    squeeze.next(0.0);
    restingVolts = squeeze.resting();
    reset();
}

void ConverterInput::reset() noexcept {
    filter.reset(0.0);
    squeeze.sleep();
    gain.reset();
    squeeze.set(gainParam, noiseCellGain(kNoiseLeastAmps));
    heard.fill(restingVolts);
    ticks.fill(std::nullopt);
}

std::optional<int> ConverterInput::next(double dry, double feedback, std::optional<double> tick) noexcept {
    // The loudness is that of one sample ago, as this one is not known yet.
    squeeze.set(gainParam, gain.next(heard[3] - restingVolts));
    squeeze.set(feedbackParam, feedback);
    heard = {heard[1], heard[2], heard[3], squeeze.next(filter.next(dry))};
    const auto due = ticks[0];
    ticks = {ticks[1], tick};
    return due ? std::optional(codeAt(*due)) : std::nullopt;
}

// The voltage between two samples is on a smooth curve through the four around it.
int ConverterInput::codeAt(double when) const noexcept {
    const auto& [a, b, c, d] = heard;
    const double slope = c - a / 3.0 - b / 2.0 - d / 6.0, bend = a - 2.0 * b + c, change = d - a + 3.0 * (b - c);
    return toCode(b + when * (slope + when * (bend / 2.0 + when * change / 6.0)));
}

// Q42 and Q41 after the delay's converter. The chorus has the same values twice.
ConverterOutput::ConverterOutput(std::string_view stretchCircuit)
    : filter({1e-6, 330e3}, {{0.0018e-6, 0.001e-6}, {0.0047e-6, 150e-12}}), stretch(stretchCircuit),
      gainParam(stretch.param("stretch")) {}

void ConverterOutput::prepare(double rate) {
    filter.prepare(rate);
    stretch.prepare(rate);
    gain.prepare(rate);
    reset(toCode(2.5));
}

void ConverterOutput::reset(int restingCode) noexcept {
    filter.reset(fromCode(restingCode));
    stretch.sleep();
    gain.reset();
}

double ConverterOutput::stretched(double volts) noexcept {
    stretch.set(gainParam, gain.next(volts));
    return stretch.next(volts);
}

}  // namespace unit
