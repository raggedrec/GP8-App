#include "unit/Distortion.h"

#include "unit/UnitSettings.h"

namespace unit {

Distortion::Distortion()
    : clipper(circuits::kDistortion), output(circuits::kDistortionTone), gain(clipper.param("gain")),
      most(clipper.param("most")), clipperOut(clipper.node("o")), treble(output.param("treble")),
      sum(output.param("sum")) {}

void Distortion::prepare(double rate, double knobUpdatesPerSecond) {
    clipper.prepare(rate);
    output.prepare(rate);
    tone.prepare(knobUpdatesPerSecond, controlSeconds(120e3));  // R329
    dist.prepare(knobUpdatesPerSecond, controlSeconds(47e3));   // R188
}

void Distortion::reset() noexcept {
    clipper.sleep();
    output.sleep();
}

void Distortion::setKnobs(const DistortionKnobs& knobs, bool jump) noexcept {
    tone.set(toneVolts(knobs.tone), jump);
    dist.set(distVolts(knobs.dist), jump);
    if (jump) {
        applyTone();
        applyDist();
    }
}

void Distortion::updateKnobs() noexcept {
    if (tone.move())
        applyTone();
    if (dist.move())
        applyDist();
}

void Distortion::applyTone() noexcept {
    const auto passed = distortionTone(tone.volts());
    output.set(treble, passed.treble);
    output.set(sum, passed.sum);
}

void Distortion::applyDist() noexcept {
    const auto chip = distortionChip(dist.volts());
    clipper.set(gain, -chip.gain);  // the chip turns the signal over
    clipper.set(most, chip.mostAmps);
}

}  // namespace unit
