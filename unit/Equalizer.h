// Effect 6: three bands, each up or down, and an output level.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"

namespace unit {

struct EqualizerKnobs {
    bool on = false;
    double hi = 0, mid = 0, lo = 0;  // -50 to 50
    double outLevel = 70;
};

class Equalizer {
public:
    Equalizer();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;
    void setKnobs(const EqualizerKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    double next(double volts) noexcept {
        const double equalized = bands.next(volts);
        return output.next(equalized, bands.resting());  // the bands' chips leave a steady voltage there
    }
    std::uint64_t unsolved() const noexcept { return bands.unsolved() + output.unsolved(); }

private:
    void applyGains() noexcept;

    Circuit bands, output;
    int hiParam, midParam, loParam, levelParam;
    KnobFilter hi, mid, lo, level;
};

}  // namespace unit
