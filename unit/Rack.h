// The whole rack: input amp, the effects in their fixed order, master volume, and the sockets at the back.
//
// Sound comes in and goes out at the computer's own rate. The effects run faster inside, because a circuit that bends
// the wave makes overtones that would otherwise fold back as false tones: the distorting ones at four times 48 kHz, and
// the gentler ones at twice. The digital chips need a rate above their own, too.
#pragma once

#include "unit/Chorus.h"
#include "unit/Compressor.h"
#include "unit/Delay.h"
#include "unit/Distortion.h"
#include "unit/Equalizer.h"
#include "unit/Filter.h"
#include "unit/Outputs.h"
#include "unit/Overdrive.h"
#include "unit/Phaser.h"

#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

namespace unit {

struct Knobs {
    FilterKnobs filter;
    CompressorKnobs compressor;
    OverdriveKnobs overdrive;
    DistortionKnobs distortion;
    PhaserKnobs phaser;
    EqualizerKnobs equalizer;
    DelayKnobs delay;
    ChorusKnobs chorus;
    double masterVolume = 70;
    Socket socket = Socket::output;
};

class Rack {
public:
    Rack();

    void prepare(double sampleRate, int maxBlock);  // the only call that allocates
    void reset() noexcept;
    void setKnobs(const Knobs& knobs) noexcept;  // glides. The first call after prepare or reset jumps
    // The guitar's volts come in on the left. The volts at the chosen socket go out on both sides.
    void process(float* left, float* right, int count) noexcept;
    int latencySamples() const noexcept { return latency; }
    std::uint64_t unsolvedSamples() const noexcept;  // how often the calculation has had to give up

private:
    // Doubles the rate once or more, or leaves it alone.
    struct Doubler {
        std::unique_ptr<juce::dsp::Oversampling<double>> filters;
        int factor = 1;
        void prepare(int doublings, int channels, int maxBlock);
        juce::dsp::AudioBlock<double> up(juce::dsp::AudioBlock<double> in) { return filters->processSamplesUp(in); }
        void down(juce::dsp::AudioBlock<double> out) { filters->processSamplesDown(out); }
    };

    void processChunk(float* left, float* right, int count) noexcept;
    template <typename Update, typename Each>
    void each(juce::dsp::AudioBlock<double> block, int perHostSample, Update&& update, Each&& each) noexcept;

    Circuit inputAmp, send, returnAmp;
    Filter filter;
    Compressor compressor;
    Overdrive overdrive;
    Distortion distortion;
    Phaser phaser;
    Equalizer equalizer;
    Delay delay;
    Chorus chorus;
    Outputs outputs;
    Switched filterSwitch, compressorSwitch, overdriveSwitch{circuits::kBypassOverdrive}, distortionSwitch, phaserSwitch, equalizerSwitch;

    Doubler toHalf, toFull;
    juce::AudioBuffer<double> buffer;
    int latency = 0, blockLimit = 0;

    Knobs wanted;
    bool jump = true;
    int untilKnobs = 0;
};

}  // namespace unit
