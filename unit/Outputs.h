// The end of the rack: master volume and the sockets, for the left and the right side.
#pragma once

#include "unit/Controls.h"
#include "unit/Effect.h"

#include <array>

namespace unit {

struct Stereo {
    double left, right;
};

// Which socket is heard. OUTPUT is even. LINE OUT is shaped like a guitar amplifier and its speaker, for a mixing desk
// or headphones. SEND comes before the delay, the chorus and the master volume, and only the tests listen there.
enum class Socket { output, lineOut, send };

class Outputs {
public:
    Outputs();

    void prepare(double rate, double knobUpdatesPerSecond);
    void reset() noexcept;
    void setKnobs(double masterVolume0to100, Socket socket, bool jump) noexcept;
    void updateKnobs() noexcept;
    Stereo next(Stereo volts) noexcept;
    std::uint64_t unsolved() const noexcept;

private:
    struct Side {
        Circuit master{circuits::kMaster}, output{circuits::kOutput}, lineOut{circuits::kLineOut};
    };
    double next(Side& side, double volts) noexcept;
    void applyGain() noexcept;

    std::array<Side, 2> sides;
    int volumeParam;
    KnobFilter volume;
    Fader toLineOut;
};

}  // namespace unit
