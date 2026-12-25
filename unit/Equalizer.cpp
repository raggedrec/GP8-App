#include "unit/Equalizer.h"

namespace unit {

Equalizer::Equalizer()
    : bands(circuits::kEqualizer), output(circuits::kEqualizerLevel), hiParam(bands.param("hi")),
      midParam(bands.param("mid")), loParam(bands.param("lo")), levelParam(output.param("level")) {}

void Equalizer::prepare(double rate, double knobUpdatesPerSecond) {
    bands.prepare(rate);
    output.prepare(rate);
    for (auto* band : {&hi, &mid, &lo})
        band->prepare(knobUpdatesPerSecond, controlSeconds(150e3));  // R454, R451 and R448
    level.prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));     // R446 and R447
}

void Equalizer::reset() noexcept {
    bands.sleep();
    output.sleep();
}

void Equalizer::setKnobs(const EqualizerKnobs& knobs, bool jump) noexcept {
    hi.set(bandVolts(knobs.hi), jump);
    mid.set(bandVolts(knobs.mid), jump);
    lo.set(bandVolts(knobs.lo), jump);
    level.set(outLevelVolts(knobs.outLevel), jump);
    if (jump)
        applyGains();
}

void Equalizer::updateKnobs() noexcept {
    bool moved = false;
    for (auto* knob : {&hi, &mid, &lo, &level})
        moved = knob->move() || moved;
    if (moved)
        applyGains();
}

void Equalizer::applyGains() noexcept {
    const auto gains = equalizerGains(hi.volts(), mid.volts(), lo.volts(), level.volts());
    bands.set(hiParam, gains.hi);
    bands.set(midParam, gains.mid);
    bands.set(loParam, gains.lo);
    output.set(levelParam, gains.level);
}

}  // namespace unit
