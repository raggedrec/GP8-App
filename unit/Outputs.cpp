#include "unit/Outputs.h"

namespace unit {

Outputs::Outputs() : volumeParam(sides[0].master.param("volume")) {}

void Outputs::prepare(double rate, double knobUpdatesPerSecond) {
    for (auto& side : sides)
        for (auto* circuit : {&side.master, &side.output, &side.lineOut})
            circuit->prepare(rate);
    volume.prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));  // R403
    toLineOut.prepare(rate);
}

void Outputs::reset() noexcept {
    for (auto& side : sides)
        for (auto* circuit : {&side.master, &side.output, &side.lineOut})
            circuit->sleep();
}

void Outputs::setKnobs(double masterVolume0to100, Socket socket, bool jump) noexcept {
    volume.set(masterVolts(masterVolume0to100), jump);
    toLineOut.set(socket == Socket::lineOut, jump);
    if (jump)
        applyGain();
}

void Outputs::updateKnobs() noexcept {
    if (volume.move())
        applyGain();
}

void Outputs::applyGain() noexcept {
    const double gain = masterGain(volume.volts());
    for (auto& side : sides)
        side.master.set(volumeParam, gain);
}

// In the rack both sockets always carry sound. Here the one that nobody hears sleeps.
double Outputs::next(Side& side, double volts) noexcept {
    const double loud = side.master.next(volts);
    double out = 0.0, line = 0.0;
    if (toLineOut.atOne())
        side.output.sleep();
    else
        out = side.output.next(loud);
    if (toLineOut.atZero())
        side.lineOut.sleep();
    else
        line = side.lineOut.next(loud);
    return out + toLineOut.weight() * (line - out);
}

Stereo Outputs::next(Stereo volts) noexcept {
    const Stereo out{next(sides[0], volts.left), next(sides[1], volts.right)};
    toLineOut.move();
    return out;
}

std::uint64_t Outputs::unsolved() const noexcept {
    std::uint64_t total = 0;
    for (const auto& side : sides)
        total += side.master.unsolved() + side.output.unsolved() + side.lineOut.unsolved();
    return total;
}

}  // namespace unit
