#include "unit/Filter.h"

#include "unit/UnitSettings.h"

namespace unit {

Filter::Filter()
    : signal(circuits::kFilter), envelope(circuits::kFilterEnvelope), smoothing(circuits::kFilterSmoothing),
      sweep(circuits::kFilterSweep), detected(signal.node("F")), sweepParam(signal.param("sweep")),
      qParam(signal.param("q")), sensParam(envelope.param("sens")), cutoffParam(sweep.param("cutoff")),
      upOhms(sweep.param("up_ohms")), downOhms(sweep.param("down_ohms")) {}

void Filter::prepare(double rate, double knobUpdatesPerSecond) {
    signal.prepare(rate);
    envelope.prepare(rate);
    smoothing.prepare(rate);
    interval = std::max(1, static_cast<int>(std::lround(rate / 48000.0)));
    sweep.prepare(rate / interval);
    up.prepare(knobUpdatesPerSecond);
    sens.prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));    // R266 and R248
    q.prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));       // R267 and R247
    cutoff.prepare(knobUpdatesPerSecond, controlSeconds(33e3));    // R119
}

void Filter::reset() noexcept {
    for (auto* circuit : {&signal, &envelope, &smoothing, &sweep})
        circuit->sleep();
    awake = false;
}

void Filter::setKnobs(const FilterKnobs& knobs, bool jump) noexcept {
    sens.set(sensVolts(knobs.sens), jump);
    q.set(filterQVolts(knobs.q), jump);
    cutoff.set(cutoffVolts(knobs.cutoff), jump);
    up.set(knobs.up, jump);
    if (jump) {
        applyGains();
        applyDirection();
        sweep.set(cutoffParam, cutoff.volts());
    }
}

void Filter::updateKnobs() noexcept {
    const bool sensMoved = sens.move();
    if (q.move() || sensMoved)
        applyGains();
    if (cutoff.move())
        sweep.set(cutoffParam, cutoff.volts());
    if (!up.settled()) {
        up.move();
        applyDirection();
    }
}

void Filter::applyGains() noexcept {
    const auto gains = filterGains(sens.volts(), q.volts());
    signal.set(qParam, gains.q);
    envelope.set(sensParam, gains.sens);
}

// IC64, a pair of electronic switches. They change over gradually, as their control voltages do.
void Filter::applyDirection() noexcept {
    const auto ohms = [](double weight) { return 1.0 / (weight / kAnalogSwitchOhms + 1e-9); };
    sweep.set(upOhms, ohms(up.weight()));
    sweep.set(downOhms, ohms(1.0 - up.weight()));
}

void Filter::moveSweep() noexcept {
    if (untilSweep == 0) {
        untilSweep = interval;
        const double goal = sweep.next(level);
        if (!awake)
            sweepVolts = goal;
        sweepStep = (goal - sweepVolts) / interval;
    }
    --untilSweep;
    sweepVolts += sweepStep;
}

double Filter::next(double volts) noexcept {
    if (!awake) {
        untilSweep = 0;
        level = 0.0;
    }
    moveSweep();
    awake = true;
    signal.set(sweepParam, sweepGain(sweepVolts));
    const double out = signal.next(volts);
    // IC61a and IC62a, with their two diodes, take the size of the level and multiply it by 5. See
    // tools/filter_rectifier.cir.
    const double size = 5.0 * std::abs(envelope.next(signal.nodeVoltage(detected)));
    level = smoothing.next(std::min(size, engine::OpAmp::kMostVolts));
    return out;
}

}  // namespace unit
