// Effect 3: Turbo ON or Turbo OFF circuit, then TONE.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"

namespace unit {

struct OverdriveKnobs {
    bool on = true;
    double tone = 50, drive = 50;
    bool turbo = false;
};

class Overdrive {
public:
    Overdrive();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;
    void setKnobs(const OverdriveKnobs& knobs, bool jump) noexcept;
    void updateKnobs() noexcept;
    double next(double volts) noexcept;
    std::uint64_t unsolved() const noexcept { return turboOn.unsolved() + turboOff.unsolved() + output.unsolved(); }

private:
    void applyTone() noexcept;
    void applyDrive() noexcept;

    Circuit turboOn, turboOff, output;
    int onOhms, offOhms, treble, sum;
    KnobFilter tone, drive;
    Fader turbo;
};

}  // namespace unit
