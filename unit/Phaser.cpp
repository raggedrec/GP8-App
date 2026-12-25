#include "unit/Phaser.h"

#include "unit/UnitSettings.h"

namespace unit {

namespace {

constexpr double kReferenceVolts = 2.5;  // pin 6 of IC58, where the squeezed sound sits

}  // namespace

Phaser::Phaser()
    : signal(circuits::kPhaser), output(circuits::kPhaserOutput), squeezed(signal.node("w2")),
      squeezeParam(signal.param("squeeze")), expandParam(signal.param("expand")), stageParam(signal.param("stage")),
      resonanceParam(signal.param("resonance")) {}

void Phaser::prepare(double sampleRate, double knobUpdatesPerSecond) {
    signal.prepare(sampleRate);
    output.prepare(sampleRate);
    samplesPerUpdate = sampleRate / knobUpdatesPerSecond;
    interval = std::max(1, static_cast<int>(std::lround(sampleRate / 48000.0)));
    level.prepare(sampleRate / interval);
    sweep.prepare(knobUpdatesPerSecond);
    for (auto* knob : {&rate, &depth, &resonance})
        knob->prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));  // R371, R370 and R326
}

void Phaser::reset() noexcept {
    signal.sleep();
    output.sleep();
    level.reset();
    cell.jump(noiseCellGain(kNoiseLeastAmps));
    untilLevel = 0;
    heard = kReferenceVolts;
}

void Phaser::restartSweep() noexcept {
    sweep.reset();
    stage.jump(phaserStage(kPhaserRestVolts));
}

void Phaser::setKnobs(const PhaserKnobs& knobs, bool jump) noexcept {
    rate.set(rateVolts(knobs.rate), jump);
    depth.set(depthVolts(knobs.depth), jump);
    resonance.set(resonanceVolts(knobs.resonance), jump);
    if (jump) {
        const auto gains = phaserGains(rate.volts(), depth.volts());
        sweep.setControls(gains.rate, gains.depth);
        signal.set(resonanceParam, resonanceGain(resonance.volts()));
        restartSweep();
    }
}

void Phaser::updateKnobs() noexcept {
    const bool rateMoved = rate.move();
    if (depth.move() || rateMoved) {
        const auto gains = phaserGains(rate.volts(), depth.volts());
        sweep.setControls(gains.rate, gains.depth);
    }
    if (resonance.move())
        signal.set(resonanceParam, resonanceGain(resonance.volts()));
    stage.head(phaserStage(sweep.next()), samplesPerUpdate);
}

double Phaser::next(double volts) noexcept {
    if (untilLevel == 0) {
        untilLevel = interval;
        cell.head(noiseCellGain(level.next(heard - kReferenceVolts)), interval);
    }
    --untilLevel;
    const double gain = cell.next();
    signal.set(squeezeParam, gain);
    signal.set(expandParam, gain);
    signal.set(stageParam, stage.next());
    const double mixed = signal.next(volts);
    heard = signal.nodeVoltage(squeezed);
    return output.next(mixed);
}

}  // namespace unit
