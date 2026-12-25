// Effect 2: turns loud notes down and lets quiet ones up.
//
// The gain chip is set by a level circuit that listens to the chip's own output. SUSTAIN sets the most gain there is,
// and ATTACK how fast the gain comes back after a loud note.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"

namespace unit {

struct CompressorKnobs {
    bool on = false;
    double attack = 50, sustain = 50;
};

class Compressor {
public:
    Compressor();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;
    void setKnobs(const CompressorKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    double next(double volts) noexcept;
    std::uint64_t unsolved() const noexcept { return signal.unsolved() + level.unsolved(); }

private:
    Circuit signal, level;
    int gainParam, mostParam, amplified, attackParam, ceilingParam;
    KnobFilter attack, sustain;
    double heard = 0.0;  // what the level circuit listens to: the amplified signal, one sample ago
};

}  // namespace unit
