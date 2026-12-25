#include "unit/Rack.h"

#include "CircuitText.h"

namespace unit {

namespace {

constexpr int kKnobInterval = 16;         // samples between knob updates
constexpr float kMostInputVolts = 10.0f;  // far beyond any guitar

// Stands in for the effects that are not built yet.
struct NotBuilt {
    void reset() noexcept {}
    double next(double volts) noexcept { return volts; }
} notBuilt;

}  // namespace

Rack::Rack() : inputAmp(circuits::kInputAmp), send(circuits::kSend) {}

void Rack::Doubler::prepare(bool doubles, int maxBlock) {
    factor = doubles ? 2 : 1;
    filters = std::make_unique<juce::dsp::Oversampling<double>>(
        1, doubles ? 1 : 0, juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR, true, true);
    filters->initProcessing(static_cast<size_t>(maxBlock));
}

void Rack::prepare(double sampleRate, int maxBlock) {
    blockLimit = juce::jmax(1, maxBlock);
    buffer.setSize(1, blockLimit);
    // The circuits need about the same rates inside, whatever the computer runs at.
    toHalf.prepare(sampleRate <= 50000.0, blockLimit);
    toFull.prepare(sampleRate <= 100000.0, blockLimit * toHalf.factor);
    latency = juce::roundToInt(toHalf.filters->getLatencyInSamples() +
                               toFull.filters->getLatencyInSamples() / toHalf.factor);

    const double half = sampleRate * toHalf.factor, full = half * toFull.factor;
    const double knobUpdates = sampleRate / kKnobInterval;
    inputAmp.prepare(sampleRate);
    send.prepare(sampleRate);
    overdrive.prepare(full, knobUpdates);
    for (auto* s : {&filterSwitch, &compressorSwitch, &equalizerSwitch})
        s->prepare(half);
    for (auto* s : {&overdriveSwitch, &distortionSwitch, &phaserSwitch})
        s->prepare(full);
    reset();
}

void Rack::reset() noexcept {
    inputAmp.sleep();
    send.sleep();
    overdrive.reset();
    for (auto* s : {&filterSwitch, &compressorSwitch, &overdriveSwitch, &distortionSwitch, &phaserSwitch, &equalizerSwitch})
        s->reset();
    for (auto* doubler : {&toHalf, &toFull})
        if (doubler->filters != nullptr)
            doubler->filters->reset();
    untilKnobs = 0;
    jump = true;
    setKnobs(wanted);
    jump = true;
}

void Rack::setKnobs(const Knobs& knobs) noexcept {
    wanted = knobs;
    overdriveSwitch.setOn(knobs.overdrive.on, jump);
    overdrive.setKnobs(knobs.overdrive, jump);
    jump = false;
}

std::uint64_t Rack::unsolvedSamples() const noexcept {
    std::uint64_t total = inputAmp.unsolved() + send.unsolved() + overdrive.unsolved();
    for (const auto* s : {&filterSwitch, &compressorSwitch, &overdriveSwitch, &distortionSwitch, &phaserSwitch, &equalizerSwitch})
        total += s->unsolved();
    return total;
}

void Rack::process(float* volts, int count) noexcept {
    const juce::ScopedNoDenormals noDenormals;
    for (; count > 0; volts += blockLimit, count -= blockLimit)
        processChunk(volts, juce::jmin(count, blockLimit));
}

// Runs "each" on every sample, and "update" every kKnobInterval samples of the computer's rate. The knobs move at the
// same moments in every part of the chain, however the sound is cut into blocks.
template <typename Update, typename Each>
void Rack::each(juce::dsp::AudioBlock<double> block, int perHostSample, Update&& update, Each&& each) noexcept {
    double* sample = block.getChannelPointer(0);
    int until = untilKnobs;
    for (size_t left = block.getNumSamples() / static_cast<size_t>(perHostSample); left > 0; --left) {
        if (until-- == 0) {
            update();
            until = kKnobInterval - 1;
        }
        for (int i = 0; i < perHostSample; ++i, ++sample)
            *sample = each(*sample);
    }
}

void Rack::processChunk(float* volts, int count) noexcept {
    double* slow = buffer.getWritePointer(0);
    for (int i = 0; i < count; ++i) {
        const float in = std::isfinite(volts[i]) ? juce::jlimit(-kMostInputVolts, kMostInputVolts, volts[i]) : 0.0f;
        slow[i] = inputAmp.next(static_cast<double>(in));
    }

    auto block = juce::dsp::AudioBlock<double>(buffer).getSubBlock(0, static_cast<size_t>(count));
    auto half = toHalf.up(block);
    each(half, toHalf.factor, [] {}, [this](double v) {
        v = filterSwitch.next(v, notBuilt);
        return compressorSwitch.next(v, notBuilt);
    });

    auto full = toFull.up(half);
    each(full, toHalf.factor * toFull.factor, [this] { overdrive.updateKnobs(); }, [this](double v) {
        v = overdriveSwitch.next(v, overdrive);
        v = distortionSwitch.next(v, notBuilt);
        return phaserSwitch.next(v, notBuilt);
    });
    toFull.down(half);

    each(half, toHalf.factor, [] {}, [this](double v) { return equalizerSwitch.next(v, notBuilt); });
    toHalf.down(block);

    // The next chunk carries on counting where this one stopped.
    untilKnobs = ((untilKnobs - count) % kKnobInterval + kKnobInterval) % kKnobInterval;
    for (int i = 0; i < count; ++i)
        volts[i] = static_cast<float>(send.next(slow[i]));
}

}  // namespace unit
