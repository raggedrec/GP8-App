#include "unit/Rack.h"

#include "CircuitText.h"
#include "unit/UnitSettings.h"

namespace unit {

namespace {

constexpr int kKnobInterval = 16;         // samples between knob updates
constexpr float kMostInputVolts = 10.0f;  // far beyond any guitar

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
    filter.prepare(half, knobUpdates);
    compressor.prepare(half, knobUpdates);
    overdrive.prepare(full, knobUpdates);
    distortion.prepare(full, knobUpdates);
    phaser.prepare(full, knobUpdates);
    equalizer.prepare(half, knobUpdates);
    filterSwitch.prepare(half, kFilterListenSeconds);
    compressorSwitch.prepare(half, kCompressorListenSeconds);
    overdriveSwitch.prepare(full);
    distortionSwitch.prepare(full);
    phaserSwitch.prepare(full, kPhaserListenSeconds);
    equalizerSwitch.prepare(half);
    reset();
}

void Rack::reset() noexcept {
    inputAmp.sleep();
    send.sleep();
    filter.reset();
    compressor.reset();
    overdrive.reset();
    distortion.reset();
    phaser.reset();
    phaser.restartSweep();
    equalizer.reset();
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
    filterSwitch.setOn(knobs.filter.on, jump);
    filter.setKnobs(knobs.filter, jump);
    compressorSwitch.setOn(knobs.compressor.on, jump);
    compressor.setKnobs(knobs.compressor, jump);
    overdriveSwitch.setOn(knobs.overdrive.on, jump);
    overdrive.setKnobs(knobs.overdrive, jump);
    distortionSwitch.setOn(knobs.distortion.on, jump);
    distortion.setKnobs(knobs.distortion, jump);
    phaserSwitch.setOn(knobs.phaser.on, jump);
    phaser.setKnobs(knobs.phaser, jump);
    equalizerSwitch.setOn(knobs.equalizer.on, jump);
    equalizer.setKnobs(knobs.equalizer, jump);
    jump = false;
}

std::uint64_t Rack::unsolvedSamples() const noexcept {
    std::uint64_t total = inputAmp.unsolved() + send.unsolved() + filter.unsolved() +
                          compressor.unsolved() + overdrive.unsolved() + distortion.unsolved() + phaser.unsolved() +
                          equalizer.unsolved();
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
    const auto moveFirstKnobs = [this] {
        filter.updateKnobs();
        compressor.updateKnobs();
    };
    each(half, toHalf.factor, moveFirstKnobs, [this](double v) {
        return compressorSwitch.next(filterSwitch.next(v, filter), compressor);
    });

    auto full = toFull.up(half);
    const auto moveMiddleKnobs = [this] {
        overdrive.updateKnobs();
        distortion.updateKnobs();
        phaser.updateKnobs();
    };
    each(full, toHalf.factor * toFull.factor, moveMiddleKnobs, [this](double v) {
        v = overdriveSwitch.next(v, overdrive);
        v = distortionSwitch.next(v, distortion);
        return phaserSwitch.next(v, phaser);
    });
    toFull.down(half);

    each(half, toHalf.factor, [this] { equalizer.updateKnobs(); },
         [this](double v) { return equalizerSwitch.next(v, equalizer); });
    toHalf.down(block);

    // The next chunk carries on counting where this one stopped.
    untilKnobs = ((untilKnobs - count) % kKnobInterval + kKnobInterval) % kKnobInterval;
    for (int i = 0; i < count; ++i)
        volts[i] = static_cast<float>(send.next(slow[i]));
}

}  // namespace unit
