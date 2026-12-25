#include "unit/Compressor.h"

#include "unit/UnitSettings.h"

namespace unit {

Compressor::Compressor()
    : signal(circuits::kCompressor), level(circuits::kCompressorLevel), gainParam(signal.param("gain")),
      mostParam(signal.param("most")), amplified(signal.node("co")), attackParam(level.param("attack")),
      ceilingParam(level.param("ceiling")) {}

void Compressor::prepare(double rate, double knobUpdatesPerSecond) {
    signal.prepare(rate);
    level.prepare(rate);
    attack.prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));  // R297 and R298
    sustain.prepare(knobUpdatesPerSecond, controlSeconds(82e3));   // R286
}

void Compressor::reset() noexcept {
    signal.sleep();
    level.sleep();
    heard = 0.0;
}

void Compressor::setKnobs(const CompressorKnobs& knobs, bool jump) noexcept {
    attack.set(attackVolts(knobs.attack), jump);
    sustain.set(sustainVolts(knobs.sustain), jump);
    if (jump) {
        level.set(attackParam, attackGain(attack.volts()));
        level.set(ceilingParam, compressorCeiling(sustain.volts()));
    }
}

void Compressor::updateKnobs() noexcept {
    if (attack.move())
        level.set(attackParam, attackGain(attack.volts()));
    if (sustain.move())
        level.set(ceilingParam, compressorCeiling(sustain.volts()));
}

double Compressor::next(double volts) noexcept {
    const auto chip = logGain(level.next(heard), kCompressorChipAmps);
    signal.set(gainParam, -chip.gain);  // the chip turns the signal over
    signal.set(mostParam, chip.mostAmps);
    const double out = signal.next(volts);
    heard = signal.nodeVoltage(amplified);
    return out;
}

}  // namespace unit
