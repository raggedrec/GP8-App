// Effect 4: a gain chip that drives a pair of zeners, then TONE.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"

namespace unit {

struct DistortionKnobs {
    bool on = false;
    double tone = 50, dist = 50;
};

class Distortion {
public:
    Distortion();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;
    void setKnobs(const DistortionKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    double next(double volts) noexcept { return output.next(clipper.next(volts)); }
    std::uint64_t unsolved() const noexcept { return clipper.unsolved() + output.unsolved(); }

    double clipperVolts() const noexcept { return clipper.nodeVoltage(clipperOut); }  // Roland's test point, IC54 pin 8

private:
    void applyDist() noexcept;
    void applyTone() noexcept;

    Circuit clipper, output;
    int gain, most, clipperOut, treble, sum;
    KnobFilter tone, dist;
};

}  // namespace unit
