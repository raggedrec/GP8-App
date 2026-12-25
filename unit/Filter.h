// Effect 1: a filter that opens or closes with how hard the guitar is played.
//
// The filter's own input also goes to a level detector. That is smoothed, combined with CUTOFF, and sets how far the
// filter is open. It takes a tenth of a second to follow, so it keeps listening while the filter is off, as in the rack.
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
    void listen(double volts) noexcept;  // instead of next() while the filter is off
    std::uint64_t unsolved() const noexcept {
        return input.unsolved() + signal.unsolved() + envelope.unsolved() + smoothing.unsolved() + sweep.unsolved();
    }

private:
    void applyGains() noexcept;
    void applyDirection() noexcept;
    double follow(double volts) noexcept;

    Circuit input, signal, envelope, smoothing, sweep;
    int sweepParam, qParam, sensParam, cutoffParam, upOhms, downOhms;
    KnobFilter sens, cutoff, q;
    Fader up;

    // The sweep moves slowly, so its circuits are solved about 48,000 times a second. In between is a straight line.
    int interval = 1, untilSweep = 0;
    bool awake = false;
    double size = 0.0;  // of the level, added up since the sweep was last solved
    double sweepVolts = 0.0, sweepStep = 0.0;
};

}  // namespace unit
