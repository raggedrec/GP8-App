#include "unit/Effect.h"

#include "unit/UnitSettings.h"

namespace unit {

void Fader::prepare(double rate) { step = 1.0 / (kSwitchSeconds * rate); }

void Fader::set(bool on, bool jump) noexcept {
    target = on ? 1.0 : 0.0;
    if (jump)
        position = target;
}

Circuit::Circuit(std::string_view text) : solver(engine::parseNetlist(text, circuits::kModels)) {}

double Circuit::next(double volts) noexcept {
    if (!awake) {
        solver.reset();
        awake = true;
    }
    const double out = solver.process(volts);
    if (std::isfinite(out))
        return out;
    solver.reset();
    return 0.0;
}

Switched::Switched(std::string_view wiringText) : wiring(wiringText) {}

void Switched::prepare(double rate) {
    wiring.prepare(rate);
    fader.prepare(rate);
}

void Switched::reset() noexcept {
    wiring.sleep();
    awake = false;
}

}  // namespace unit
