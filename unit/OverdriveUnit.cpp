#include "unit/OverdriveUnit.h"

#include "CircuitText.h"
#include "unit/UnitSettings.h"

#include <cmath>

namespace unit {

namespace {

constexpr int kKnobInterval = 16;       // samples between knob updates
constexpr float kMostInputVolts = 10.0f;  // far beyond any guitar

engine::Solver load(std::string_view circuit) {
    return engine::Solver(engine::parseNetlist(circuit, circuits::kModels));
}

// The solver needs about the same internal rate, 176 to 200 kHz, whatever the host runs at.
int doublings(double sampleRate) { return sampleRate <= 50000.0 ? 2 : sampleRate <= 100000.0 ? 1 : 0; }

}  // namespace

OverdriveUnit::OverdriveUnit()
    : inputAmp(load(circuits::kInputAmp)), send(load(circuits::kSend)), turboOn{load(circuits::kOverdriveTurboOn)},
      turboOff{load(circuits::kOverdriveTurboOff)}, tone{load(circuits::kOverdriveTone)},
      onDriveParam(turboOn.solver.param("drive_ohms")), offDriveParam(turboOff.solver.param("drive_ohms")),
      trebleParam(tone.solver.param("treble")), sumParam(tone.solver.param("sum")) {}

void OverdriveUnit::prepare(double sampleRate, int maxBlock) {
    blockLimit = juce::jmax(1, maxBlock);
    factor = 1 << doublings(sampleRate);
    oversampling = std::make_unique<juce::dsp::Oversampling<double>>(
        1, static_cast<size_t>(doublings(sampleRate)), juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR,
        true, true);
    oversampling->initProcessing(static_cast<size_t>(blockLimit));
    latency = juce::roundToInt(oversampling->getLatencyInSamples());
    buffer.setSize(1, blockLimit);

    const double fastRate = sampleRate * factor;
    inputAmp.prepare(sampleRate);
    send.prepare(sampleRate);
    for (auto* circuit : {&turboOn, &turboOff, &tone})
        circuit->solver.prepare(fastRate);
    toneKnob.prepare(sampleRate / kKnobInterval, kToneKnobSeconds);
    driveKnob.prepare(sampleRate / kKnobInterval, kDriveKnobSeconds);
    onFader.step = turboFader.step = 1.0 / (kSwitchSeconds * fastRate);
    reset();
}

void OverdriveUnit::reset() noexcept {
    inputAmp.reset();
    send.reset();
    turboOn.awake = turboOff.awake = tone.awake = false;
    if (oversampling != nullptr)
        oversampling->reset();
    untilKnobs = 0;
    jump = true;
    setKnobs(wanted);
    jump = true;
}

void OverdriveUnit::setKnobs(const OverdriveKnobs& knobs) noexcept {
    wanted = knobs;
    onFader.target = knobs.on ? 1.0 : 0.0;
    turboFader.target = knobs.turbo ? 1.0 : 0.0;
    if (jump) {
        onFader.position = onFader.target;
        turboFader.position = turboFader.target;
        toneNow = toneVolts(knobs.tone);
        driveNow = driveVolts(knobs.drive);
        toneKnob.snapTo(toneNow);
        driveKnob.snapTo(driveNow);
        applyKnobs();
        jump = false;
    }
}

void OverdriveUnit::updateKnobs() noexcept {
    toneNow = toneKnob.next(toneVolts(wanted.tone));
    driveNow = driveKnob.next(driveVolts(wanted.drive));
    applyKnobs();
}

void OverdriveUnit::applyKnobs() noexcept {
    turboOn.solver.setParam(onDriveParam, driveOhms(driveNow, kTurboOnTrimAmps));
    turboOff.solver.setParam(offDriveParam, driveOhms(driveNow, kTurboOffTrimAmps));
    const auto passed = overdriveTone(toneNow);
    tone.solver.setParam(trebleParam, passed.treble);
    tone.solver.setParam(sumParam, passed.sum);
}

std::uint64_t OverdriveUnit::unsolvedSamples() const noexcept {
    std::uint64_t total = 0;
    for (const auto* solver : {&inputAmp, &turboOn.solver, &turboOff.solver, &tone.solver, &send})
        total += solver->stats().unsolved;
    return total;
}

double OverdriveUnit::Circuit::run(double volts) noexcept {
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

// The input amp's signal in, the overdrive's or (with the effect off) the same signal out.
double OverdriveUnit::effect(double volts) noexcept {
    onFader.move();
    turboFader.move();
    if (onFader.atZero()) {
        turboOn.awake = turboOff.awake = tone.awake = false;
        return volts;
    }
    const double turboWeight = turboFader.weight();
    double overdrive = 0.0;
    if (turboFader.atZero())
        turboOn.awake = false;
    else
        overdrive += turboWeight * turboOn.run(volts);
    if (turboFader.atOne())
        turboOff.awake = false;
    else
        overdrive += (1.0 - turboWeight) * turboOff.run(volts);
    return volts + onFader.weight() * (tone.run(overdrive) - volts);
}

void OverdriveUnit::process(float* volts, int count) noexcept {
    const juce::ScopedNoDenormals noDenormals;
    for (; count > 0; volts += blockLimit, count -= blockLimit)
        processChunk(volts, juce::jmin(count, blockLimit));
}

void OverdriveUnit::processChunk(float* volts, int count) noexcept {
    double* slow = buffer.getWritePointer(0);
    for (int i = 0; i < count; ++i) {
        const float in = std::isfinite(volts[i]) ? juce::jlimit(-kMostInputVolts, kMostInputVolts, volts[i]) : 0.0f;
        slow[i] = inputAmp.process(static_cast<double>(in));
    }

    auto block = juce::dsp::AudioBlock<double>(buffer).getSubBlock(0, static_cast<size_t>(count));
    double* fast = oversampling->processSamplesUp(block).getChannelPointer(0);
    for (int i = 0; i < count; ++i) {
        if (untilKnobs-- == 0) {
            updateKnobs();
            untilKnobs = kKnobInterval - 1;
        }
        for (int j = 0; j < factor; ++j, ++fast)
            *fast = effect(*fast);
    }
    oversampling->processSamplesDown(block);

    for (int i = 0; i < count; ++i)
        volts[i] = static_cast<float>(send.process(slow[i]));
}

}  // namespace unit
