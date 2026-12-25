#include "unit/Delay.h"

#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace unit {

Delay::Delay()
    : boost(circuits::kDelayBoost), feedback(circuits::kDelayFeedback), level(circuits::kDelayLevel),
      mix(circuits::kDelayMix), output(circuits::kDelayStretch), feedbackParam(feedback.param("feedback")),
      levelParam(level.param("level")), echoParam(mix.param("echo")), memory(kDelayWords) {}

void Delay::prepare(double rate, double knobUpdatesPerSecond) {
    for (auto* circuit : {&boost, &feedback, &level, &mix})
        circuit->prepare(rate);
    input.prepare(rate);
    output.prepare(rate);
    clock.prepare(rate, kDelayHz);
    for (auto* knob : {&feedbackKnob, &levelKnob})
        knob->prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));  // 47K and 4.7K after each control voltage
    for (auto* gate : {&inputGate, &echoGate})
        gate->prepare(rate);
    muteSamples = static_cast<int>(std::lround(kDelayMuteSeconds * rate));
    restSamples = static_cast<int>(std::lround((kSwitchSeconds + kDelayWords / kDelayHz) * rate));
    reset();
}

void Delay::reset() noexcept {
    boost.sleep();
    mix.sleep();
    awake = false;
    muted = 0;
    words = wantedWords;
    back = echo = 0.0;
}

void Delay::setKnobs(const DelayKnobs& knobs, bool jump) noexcept {
    feedbackKnob.set(delayVolts(knobs.feedback), jump);
    levelKnob.set(delayVolts(knobs.level), jump);
    if (jump)
        applyGains();

    const auto asked = static_cast<size_t>(std::max(1L, std::lround(knobs.timeMs * kDelayHz / 1000.0)));
    if (asked != wantedWords && awake && !jump)
        muted = muteSamples;
    wantedWords = std::min(asked, memory.size() - 1);
    if (!awake || jump)
        words = wantedWords;

    on = knobs.on;
    inputGate.set(on, jump);
    echoGate.set(on && muted == 0, jump);
}

void Delay::updateKnobs() noexcept {
    const bool feedbackMoved = feedbackKnob.move();
    if (levelKnob.move() || feedbackMoved)
        applyGains();
}

void Delay::applyGains() noexcept {
    const auto gains = delayGains(feedbackKnob.volts(), levelKnob.volts());
    feedback.set(feedbackParam, gains.feedback);
    level.set(levelParam, gains.level);
}

void Delay::wake() noexcept {
    input.reset();
    output.reset(input.restingCode());
    feedback.sleep();
    level.sleep();
    clock.reset();
    std::fill(memory.begin(), memory.end(), static_cast<std::int16_t>(input.restingCode()));
    at = written = 0;
    rested = 0;
    back = 0.0;
    awake = true;
}

double Delay::next(double volts) noexcept {
    const double boosted = boost.next(volts);
    if (awake || !inputGate.atZero())
        runChip(boosted);
    mix.set(echoParam, echo);
    return mix.next(boosted);
}

void Delay::runChip(double boosted) noexcept {
    if (!awake)
        wake();
    const auto when = clock.tick();
    if (const auto code = input.next(inputGate.weight() * boosted, echoGate.weight() * back, when)) {
        written = (written + 1) % memory.size();
        memory[written] = static_cast<std::int16_t>(*code);
    }
    double converted;
    if (when) {
        at = (at + 1) % memory.size();
        converted = output.next(memory[(at + memory.size() - words) % memory.size()], *when);
    } else {
        converted = output.next();
    }
    back = feedback.next(converted, output.resting());
    echo = echoGate.weight() * level.next(converted, output.resting());

    inputGate.move();
    echoGate.move();
    // The chip moves to its new D.TIME while nobody hears it.
    if (muted > 0) {
        if (echoGate.atZero())
            words = wantedWords;
        if (--muted == 0)
            echoGate.set(on, false);
    }
    // Once it is off, silence takes the place of everything in the memory.
    rested = inputGate.atZero() ? rested + 1 : 0;
    if (rested > restSamples) {
        awake = false;
        words = wantedWords;
        muted = 0;
        echo = 0.0;
    }
}

std::uint64_t Delay::unsolved() const noexcept {
    return boost.unsolved() + feedback.unsolved() + level.unsolved() + mix.unsolved() + input.unsolved() + output.unsolved();
}

}  // namespace unit
