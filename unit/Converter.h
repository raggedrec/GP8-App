// The converters of the delay and the chorus: 12 bits, at a rate of the chip's own. Around them a filter keeps out what
// the chip is too slow for, and a noise reduction squeezes the sound before the converter and stretches it after.
#pragma once

#include "unit/Effect.h"
#include "unit/ExactFilter.h"
#include "unit/PhaserSweep.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace unit {

// A chip that reads the sound more slowly than the rack makes it, and not in step with it. It reads once in a sample at most.
class ChipClock {
public:
    void prepare(double rackRate, double chipHz) noexcept;
    void reset() noexcept { phase = 0.0; }
    // Where in this sample of the rack the chip reads, from 0, its start, to 1, its end. Mostly it does not read at all.
    std::optional<double> tick() noexcept {
        phase += step;
        if (phase < 1.0)
            return std::nullopt;
        phase -= 1.0;
        return 1.0 - phase / step;
    }

private:
    double phase = 0.0, step = 0.0;
};

inline constexpr int kMostCode = 4095;
inline constexpr double kVoltsPerCode = 5.0 / kMostCode;
int toCode(double volts) noexcept;  // stops at 0 and at kMostCode
constexpr double fromCode(int code) noexcept { return code * kVoltsPerCode; }

// The gain of one half of an NE572 beside a converter, from how loud the sound is.
class NoiseGain {
public:
    NoiseGain();
    void prepare(double rate) noexcept;
    void reset() noexcept;
    double next(double volts) noexcept;  // the sound, less its steady part

private:
    NoiseLevel level;
    Line gain;
    int interval = 1, until = 0;  // the level is measured about 96,000 times a second
};

// From the sound and the feedback to the converter.
class ConverterInput {
public:
    ConverterInput();

    void prepare(double rate) noexcept;
    void reset() noexcept;
    // Takes the chip's tick in this sample, if there is one. What the chip read at that moment is known two samples later,
    // and comes out then. Whoever keeps it has to count from the tick. The sound is then late by no more than in the rack.
    std::optional<int> next(double dry, double feedback, std::optional<double> tick) noexcept;
    int restingCode() const noexcept { return toCode(restingVolts); }  // with no sound
    std::uint64_t unsolved() const noexcept { return squeeze.unsolved(); }

private:
    int codeAt(double when) const noexcept;

    SmoothFilter filter;
    Circuit squeeze;
    int gainParam, feedbackParam;
    NoiseGain gain;
    std::array<double, 4> heard{};                 // at the converter, the last one a sample ago
    std::array<std::optional<double>, 2> ticks{};  // of the last two samples
    double restingVolts = 2.5;
};

// From the converter's stairs back to sound.
class ConverterOutput {
public:
    explicit ConverterOutput(std::string_view stretchCircuit);

    void prepare(double rate);
    void reset(int restingCode) noexcept;
    double next() noexcept { return stretched(filter.next()); }
    double next(int code, double when) noexcept { return stretched(filter.next(fromCode(code), when)); }
    double resting() const noexcept { return stretch.resting(); }  // its output has a steady voltage
    std::uint64_t unsolved() const noexcept { return stretch.unsolved(); }

private:
    double stretched(double volts) noexcept;

    StepFilter filter;
    Circuit stretch;
    int gainParam;
    NoiseGain gain;
};

}  // namespace unit
