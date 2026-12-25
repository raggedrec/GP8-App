// The rack as far as stage 1 goes: input amp, overdrive (two circuits), overdrive tone, SEND.
#pragma once

#include "engine/Solver.h"
#include "unit/Controls.h"

#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

namespace unit {

struct OverdriveKnobs {
    bool on = true;
    double tone = 50, drive = 50;
    bool turbo = false;
};

class OverdriveUnit {
public:
    OverdriveUnit();

    void prepare(double sampleRate, int maxBlock);  // the only call that allocates
    void reset() noexcept;
    void setKnobs(const OverdriveKnobs& knobs) noexcept;  // glides. The first call after prepare or reset jumps
    void process(float* volts, int count) noexcept;       // guitar volts in, SEND volts out, in place
    int latencySamples() const noexcept { return latency; }
    std::uint64_t unsolvedSamples() const noexcept;       // how often the calculation has had to give up

private:
    // A switch that takes kSwitchSeconds to go from 0 to 1.
    struct Fader {
        double position = 0.0, target = 0.0, step = 1.0;
        void move() noexcept { position = target > position ? juce::jmin(target, position + step)
                                                             : juce::jmax(target, position - step); }
        double weight() const noexcept { return position * position * (3.0 - 2.0 * position); }
        bool atZero() const noexcept { return position <= 0.0 && target <= 0.0; }
        bool atOne() const noexcept { return position >= 1.0 && target >= 1.0; }
    };
    // A circuit that sleeps while nobody can hear it, and starts from rest when it is needed again.
    struct Circuit {
        engine::Solver solver;
        bool awake = false;
        double run(double volts) noexcept;
    };

    void processChunk(float* volts, int count) noexcept;
    void updateKnobs() noexcept;
    void applyKnobs() noexcept;
    double effect(double volts) noexcept;

    engine::Solver inputAmp, send;
    Circuit turboOn, turboOff, tone;
    int onDriveParam, offDriveParam, trebleParam, sumParam;

    std::unique_ptr<juce::dsp::Oversampling<double>> oversampling;
    juce::AudioBuffer<double> buffer;
    int factor = 1, latency = 0, blockLimit = 0;

    OverdriveKnobs wanted;
    bool jump = true;
    int untilKnobs = 0;
    KnobFilter toneKnob, driveKnob;
    double toneNow = 0.0, driveNow = 0.0;
    Fader onFader, turboFader;
};

}  // namespace unit
