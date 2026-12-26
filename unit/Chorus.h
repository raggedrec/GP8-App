// Effect 8: a memory chip that plays the sound twice, a few milliseconds late, with both copies sliding back and forth
// against each other. One is mixed into the left side and the other into the right.
#pragma once

#include "unit/Controls.h"
#include "unit/Converter.h"
#include "unit/Effect.h"
#include "unit/Outputs.h"
#include "unit/UnitSettings.h"

#include <array>
#include <cstdint>

namespace unit {

struct ChorusKnobs {
    bool on = false;
    double rate = 38, depth = 58, level = 100, preDelay = 35, feedback = 0;  // "level" is E.LEVEL
};

class Chorus {
public:
    explicit Chorus(double feedbackTrimOhms = kChorusFeedbackTrimOhms);  // trimmer VR10

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;         // not the movement, which goes on while the chorus is off
    void restartSweep() noexcept;
    void setKnobs(const ChorusKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    Stereo next(double volts) noexcept;  // the direct sound with a copy on each side. Runs while the chorus is off, too
    Stereo wetVolts() const noexcept { return wet; }  // the copies alone, as they reach the mixers
    bool silent() const noexcept { return !awake; }   // the chip sleeps, with nothing in its memory
    std::uint64_t unsolved() const noexcept;

private:
    static constexpr size_t kWords = 4096;  // more than the chip can reach back

    struct Side {
        ConverterOutput converter{circuits::kChorusStretch};
        Circuit level{circuits::kChorusLevel}, mix{circuits::kChorusMix};
    };
    void wake() noexcept;
    void runChip(double volts) noexcept;
    int read(double wordsAgo) const noexcept;
    void applyGains() noexcept;

    Circuit buffer, feedback;
    std::array<Side, 2> sides;
    ConverterInput input;
    ChipClock clock;
    int feedbackParam, levelParam, wetParam;
    KnobFilter feedbackKnob, levelKnob, depthKnob, preDelayKnob;

    std::array<std::int16_t, kWords> memory{};
    size_t at = 0, written = 0;  // the word of the chip's last tick, and the last one in the memory
    Line depth, preDelay;               // in words
    double turn = 0.0, turnStep = 0.0;  // the movement, 0 to 1 for once there and back
    double secondsPerSample = 0.0, samplesPerUpdate = 1.0;
    Fader gate;                       // Q49, Q50, Q55 and Q56
    bool awake = false;
    int restSamples = 0, rested = 0;  // how long the chip records silence before it sleeps, and for how long it has
    double back = 0.0;
    Stereo wet{};
};

}  // namespace unit
