#include "unit/Chorus.h"

#include <algorithm>
#include <cmath>

namespace unit {

Chorus::Chorus(double feedbackTrimOhms)
    : buffer(circuits::kChorusBuffer), feedback(circuits::kChorusFeedback), feedbackParam(feedback.param("feedback")),
      levelParam(sides[0].level.param("level")), wetParam(sides[0].mix.param("wet")) {
    feedback.set(feedback.param("trim"), feedbackTrimOhms);
}

void Chorus::prepare(double rate, double knobUpdatesPerSecond) {
    buffer.prepare(rate);
    feedback.prepare(rate);
    input.prepare(rate);
    for (auto& side : sides) {
        side.converter.prepare(rate);
        side.level.prepare(rate);
        side.mix.prepare(rate);
    }
    clock.prepare(rate, kChorusHz);
    for (auto* knob : {&feedbackKnob, &levelKnob})
        knob->prepare(knobUpdatesPerSecond, controlSeconds(51.7e3));  // 47K and 4.7K after each control voltage
    for (auto* knob : {&depthKnob, &preDelayKnob})
        knob->prepare(knobUpdatesPerSecond, kChorusGlideSeconds);
    gate.prepare(rate);
    secondsPerSample = 1.0 / rate;
    samplesPerUpdate = rate / knobUpdatesPerSecond;
    restSamples = static_cast<int>(std::lround((kSwitchSeconds + kWords / kChorusHz) * rate));
    reset();
    restartSweep();
}

void Chorus::reset() noexcept {
    buffer.sleep();
    for (auto& side : sides)
        side.mix.sleep();
    awake = false;
    back = 0.0;
    wet = {};
}

void Chorus::restartSweep() noexcept { turn = 0.0; }

void Chorus::setKnobs(const ChorusKnobs& knobs, bool jump) noexcept {
    feedbackKnob.set(delayVolts(knobs.feedback), jump);
    levelKnob.set(delayVolts(knobs.level), jump);
    depthKnob.set(chorusDepthMs(knobs.depth) * kChorusHz / 1000.0, jump);
    preDelayKnob.set(std::round(chorusPreDelayMs(knobs.preDelay) * kChorusHz / 1000.0), jump);  // whole words
    turnStep = chorusHz(knobs.rate) * secondsPerSample;
    gate.set(knobs.on, jump);
    if (jump) {
        applyGains();
        depth.jump(depthKnob.volts());
        preDelay.jump(preDelayKnob.volts());
    }
}

void Chorus::updateKnobs() noexcept {
    const bool feedbackMoved = feedbackKnob.move();
    if (levelKnob.move() || feedbackMoved)
        applyGains();
    depthKnob.move();
    preDelayKnob.move();
    depth.head(depthKnob.volts(), samplesPerUpdate);
    preDelay.head(preDelayKnob.volts(), samplesPerUpdate);
}

void Chorus::applyGains() noexcept {
    const auto gains = chorusGains(feedbackKnob.volts(), levelKnob.volts());
    feedback.set(feedbackParam, gains.feedback);
    sides[0].level.set(levelParam, gains.left);
    sides[1].level.set(levelParam, gains.right);
}

void Chorus::wake() noexcept {
    input.reset();
    feedback.sleep();
    for (auto& side : sides) {
        side.converter.reset(input.restingCode());
        side.level.sleep();
    }
    clock.reset();
    memory.fill(static_cast<std::int16_t>(input.restingCode()));
    at = written = 0;
    rested = 0;
    back = 0.0;
    awake = true;
}

Stereo Chorus::next(double volts) noexcept {
    turn += turnStep;
    turn -= std::floor(turn);
    const double direct = buffer.next(volts);
    if (awake || !gate.atZero())
        runChip(direct);
    sides[0].mix.set(wetParam, wet.left);
    sides[1].mix.set(wetParam, wet.right);
    return {sides[0].mix.next(direct), sides[1].mix.next(direct)};
}

// The voltage this long ago, on a straight line between two words, and rounded to 12 bits again.
int Chorus::read(double wordsAgo) const noexcept {
    const auto whole = static_cast<size_t>(wordsAgo);
    const double newer = memory[(at + kWords - whole) % kWords], older = memory[(at + kWords - whole - 1) % kWords];
    return static_cast<int>(newer + (wordsAgo - static_cast<double>(whole)) * (older - newer) + 0.5);
}

void Chorus::runChip(double volts) noexcept {
    if (!awake)
        wake();
    const double open = gate.weight(), reach = depth.next(), least = preDelay.next();
    const auto when = clock.tick();
    if (const auto code = input.next(open * volts, open * back, when)) {
        written = (written + 1) % kWords;
        memory[written] = static_cast<std::int16_t>(*code);
    }
    std::array<double, 2> converted;
    if (when) {
        at = (at + 1) % kWords;
        // Output B, which is the left side, goes down while output A goes up.
        const double up = 1.0 - std::abs(2.0 * turn - 1.0);
        converted = {sides[0].converter.next(read(least + reach * (1.0 - up)), *when),
                     sides[1].converter.next(read(least + reach * up), *when)};
    } else {
        converted = {sides[0].converter.next(), sides[1].converter.next()};
    }
    back = feedback.next(converted[0], sides[0].converter.resting());
    wet = {open * sides[0].level.next(converted[0], sides[0].converter.resting()),
           open * sides[1].level.next(converted[1], sides[1].converter.resting())};

    gate.move();
    // Once it is off, silence takes the place of everything in the memory.
    rested = gate.atZero() ? rested + 1 : 0;
    if (rested > restSamples) {
        awake = false;
        wet = {};
    }
}

std::uint64_t Chorus::unsolved() const noexcept {
    std::uint64_t total = buffer.unsolved() + feedback.unsolved() + input.unsolved();
    for (const auto& side : sides)
        total += side.converter.unsolved() + side.level.unsolved() + side.mix.unsolved();
    return total;
}

}  // namespace unit
