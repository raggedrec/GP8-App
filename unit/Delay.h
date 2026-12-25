// Effect 7: a memory chip that plays the sound again D.TIME later. The direct sound passes beside it.
#pragma once

#include "unit/Controls.h"
#include "unit/Converter.h"
#include "unit/Effect.h"

#include <cstdint>
#include <vector>

namespace unit {

struct DelayKnobs {
    bool on = false;
    double level = 59;  // E.LEVEL
    int timeMs = 300;   // D.TIME, 0 to 1000
    double feedback = 42;
};

class Delay {
public:
    Delay();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;  // also empties the memory
    void setKnobs(const DelayKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    double next(double volts) noexcept;  // the direct sound with its echo. Runs while the delay is off, too
    double echoVolts() const noexcept { return echo; }  // the echo alone, as it reaches the mixer
    bool silent() const noexcept { return !awake; }     // the chip sleeps, with nothing in its memory
    std::uint64_t unsolved() const noexcept;

private:
    void wake() noexcept;
    void runChip(double boosted) noexcept;
    void applyGains() noexcept;

    Circuit boost, feedback, level, mix;
    ConverterInput input;
    ConverterOutput output;
    ChipClock clock;
    int feedbackParam, levelParam, echoParam;
    KnobFilter feedbackKnob, levelKnob;

    std::vector<std::int16_t> memory;
    size_t at = 0, written = 0;          // the word of the chip's last tick, and the last one in the memory
    size_t words = 1, wantedWords = 1;   // how far back it reads
    Fader inputGate, echoGate;           // Q46, and Q47 with Q48
    bool on = false, awake = false;
    int muteSamples = 0, muted = 0;      // how long the echo goes silent when D.TIME moves, and what is left of it
    int restSamples = 0, rested = 0;     // how long the chip records silence before it sleeps, and for how long it has
    double back = 0.0, echo = 0.0;
};

}  // namespace unit
