#include "unit/Rack.h"

#include "CircuitText.h"
#include "unit/UnitSettings.h"

namespace unit {

namespace {

constexpr int kKnobInterval = 16;         // samples between knob updates
constexpr int kMostDoublings = 4;         // from 8 kHz up it takes three
constexpr float kMostInputVolts = 10.0f;  // far beyond any guitar

}  // namespace

Rack::Rack() : inputAmp(circuits::kInputAmp), send(circuits::kSend), returnAmp(circuits::kReturn) {}

void Rack::Doubler::prepare(int doublings, int channels, int maxBlock) {
    factor = 1 << doublings;
    filters = std::make_unique<juce::dsp::Oversampling<double>>(
        static_cast<size_t>(channels), static_cast<size_t>(doublings), juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR, true, true);
    filters->initProcessing(static_cast<size_t>(maxBlock));
}

void Rack::prepare(double sampleRate, int maxBlock) {
    blockLimit = juce::jmax(1, maxBlock);
    buffer.setSize(2, blockLimit);
    // The circuits need about the same rates inside, whatever the computer runs at. A headset with its microphone in use
    // runs at 16 or 24 kHz.
    int doublings = 0;
    while (doublings < kMostDoublings && sampleRate * (1 << doublings) <= kChorusHz)
        ++doublings;
    toHalf.prepare(doublings, 2, blockLimit);
    toFull.prepare(sampleRate * toHalf.factor <= 100000.0 ? 1 : 0, 1, blockLimit * toHalf.factor);
    latency = juce::roundToInt(toHalf.filters->getLatencyInSamples() +
                               toFull.filters->getLatencyInSamples() / toHalf.factor);

    const double half = sampleRate * toHalf.factor, full = half * toFull.factor;
    const double knobUpdates = sampleRate / kKnobInterval;
    inputAmp.prepare(sampleRate);
    send.prepare(half);
    returnAmp.prepare(half);
    filter.prepare(half, knobUpdates);
    compressor.prepare(half, knobUpdates);
    overdrive.prepare(full, knobUpdates);
    distortion.prepare(full, knobUpdates);
    phaser.prepare(full, knobUpdates);
    equalizer.prepare(half, knobUpdates);
    delay.prepare(half, knobUpdates);
    chorus.prepare(half, knobUpdates);
    outputs.prepare(half, knobUpdates);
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
    returnAmp.sleep();
    filter.reset();
    compressor.reset();
    overdrive.reset();
    distortion.reset();
    phaser.reset();
    phaser.restartSweep();
    equalizer.reset();
    delay.reset();
    chorus.reset();
    chorus.restartSweep();
    outputs.reset();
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
    delay.setKnobs(knobs.delay, jump);
    chorus.setKnobs(knobs.chorus, jump);
    outputs.setKnobs(knobs.masterVolume, knobs.socket, jump);
    jump = false;
}

std::uint64_t Rack::unsolvedSamples() const noexcept {
    std::uint64_t total = inputAmp.unsolved() + send.unsolved() + returnAmp.unsolved() + filter.unsolved() +
                          compressor.unsolved() + overdrive.unsolved() + distortion.unsolved() + phaser.unsolved() +
                          equalizer.unsolved() + delay.unsolved() + chorus.unsolved() + outputs.unsolved();
    for (const auto* s : {&filterSwitch, &compressorSwitch, &overdriveSwitch, &distortionSwitch, &phaserSwitch, &equalizerSwitch})
        total += s->unsolved();
    return total;
}

void Rack::process(float* left, float* right, int count) noexcept {
    const juce::ScopedNoDenormals noDenormals;
    for (; count > 0; left += blockLimit, right += blockLimit, count -= blockLimit)
        processChunk(left, right, juce::jmin(count, blockLimit));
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

void Rack::processChunk(float* left, float* right, int count) noexcept {
    double* slow = buffer.getWritePointer(0);
    for (int i = 0; i < count; ++i) {
        const float in = std::isfinite(left[i]) ? juce::jlimit(-kMostInputVolts, kMostInputVolts, left[i]) : 0.0f;
        slow[i] = inputAmp.next(static_cast<double>(in));
    }

    auto block = juce::dsp::AudioBlock<double>(buffer).getSubBlock(0, static_cast<size_t>(count));
    auto bothHalves = toHalf.up(block.getSingleChannelBlock(0));
    auto half = bothHalves.getSingleChannelBlock(0);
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

    const auto moveLastKnobs = [this] {
        equalizer.updateKnobs();
        delay.updateKnobs();
        chorus.updateKnobs();
        outputs.updateKnobs();
    };
    double* otherSide = bothHalves.getChannelPointer(1);
    each(half, toHalf.factor, moveLastKnobs, [&](double v) {
        v = send.next(equalizerSwitch.next(v, equalizer));
        if (wanted.socket == Socket::send)
            return *otherSide++ = v;
        const auto out = outputs.next(chorus.next(delay.next(returnAmp.next(v))));
        *otherSide++ = out.right;
        return out.left;
    });
    toHalf.down(block);

    // The next chunk carries on counting where this one stopped.
    untilKnobs = ((untilKnobs - count) % kKnobInterval + kKnobInterval) % kKnobInterval;
    const double* slowRight = buffer.getReadPointer(1);
    for (int i = 0; i < count; ++i) {
        left[i] = static_cast<float>(slow[i]);
        right[i] = static_cast<float>(slowRight[i]);
    }
}

}  // namespace unit
