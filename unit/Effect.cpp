#include "unit/Effect.h"

#include "engine/CircuitCode.h"
#include "unit/UnitSettings.h"

namespace unit {

void Fader::prepare(double rate) { step = 1.0 / (kSwitchSeconds * rate); }

void Fader::set(bool on, bool jump) noexcept {
    target = on ? 1.0 : 0.0;
    if (jump)
        position = target;
}

Circuit::Circuit(std::string_view text)
    : solver(engine::parseNetlist(text, circuits::kModels), engine::allCircuitCode()), out(solver.node("out")) {}

double Circuit::next(double volts, double restingVolts) noexcept {
    if (!awake) {
        solver.reset(restingVolts);
        rest = solver.nodeVoltage(out);
        awake = true;
    }
    const double heard = solver.process(volts);
    if (std::isfinite(heard))
        return heard;
    solver.reset(restingVolts);
    return rest;
}

Switched::Switched(std::string_view wiringText) : wiring(wiringText) {}

void Switched::prepare(double rate, double listenSeconds) {
    wiring.prepare(rate);
    fader.prepare(rate);
    listenSamples = static_cast<int>(std::lround(listenSeconds * rate));
}

void Switched::reset() noexcept {
    wiring.sleep();
    awake = false;
}

}  // namespace unit
