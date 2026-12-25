// Effect 5: eight stages that each turn the sound by a different amount at every frequency, four of them moving. Mixed
// with the sound that went in, some frequencies cancel. A noise reduction chip squeezes the sound before the stages
// and stretches it again after them.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"
#include "unit/PhaserSweep.h"

namespace unit {

struct PhaserKnobs {
    bool on = false;
    double rate = 50, depth = 50, resonance = 50;
};

class Phaser {
public:
    Phaser();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;           // not the sweep, which keeps going while the phaser is off
    void restartSweep() noexcept;
    void setKnobs(const PhaserKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;     // also moves the sweep on
    double next(double volts) noexcept;
    std::uint64_t unsolved() const noexcept { return signal.unsolved() + output.unsolved(); }

private:
    // A value worked out now and then, with a straight line in between.
    struct Line {
        double now = 0.0, goal = 0.0, step = 0.0;
        void jump(double value) noexcept { now = goal = value, step = 0.0; }
        void head(double value, double samples) noexcept {
            now = goal;
            goal = value;
            step = (goal - now) / samples;
        }
        double next() noexcept { return now += step; }
    };

    Circuit signal, output;
    int squeezed, squeezeParam, expandParam, stageParam, resonanceParam;
    KnobFilter rate, depth, resonance;
    PhaserSweep sweep;
    NoiseLevel level;
    Line stage, cell;
    double samplesPerUpdate = 1.0;
    int interval = 1, untilLevel = 0;  // the level is measured about 48,000 times a second
    double heard = 0.0;                // the squeezed sound, one sample ago
};

}  // namespace unit
