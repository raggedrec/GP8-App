// Effect 1: a filter that opens or closes with how hard the guitar is played.
//
// The filter's own input also goes to a level detector. That is smoothed, combined with CUTOFF, and sets how far the
// filter is open.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"

namespace unit {

struct FilterKnobs {
    bool on = false;
    double sens = 50, cutoff = 50, q = 50;
    bool up = true;  // false is DOWN
};

class Filter {
public:
    Filter();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;
    void setKnobs(const FilterKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    double next(double volts) noexcept;
    std::uint64_t unsolved() const noexcept {
        return signal.unsolved() + envelope.unsolved() + smoothing.unsolved() + sweep.unsolved();
    }

private:
    void applyGains() noexcept;
    void applyDirection() noexcept;
    void moveSweep() noexcept;

    Circuit signal, envelope, smoothing, sweep;
    int detected, sweepParam, qParam, sensParam, cutoffParam, upOhms, downOhms;
    KnobFilter sens, cutoff, q;
    Fader up;

    // The sweep moves slowly, so its circuit is solved about 48,000 times a second. In between is a straight line.
    int interval = 1, untilSweep = 0;
    bool awake = false;
    double level = 0.0;                      // volts out of the smoothing
    double sweepVolts = 0.0, sweepStep = 0.0;
};

}  // namespace unit
