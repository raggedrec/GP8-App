// The app and the plugin: sound from the computer in, through the rack, and back out.
#pragma once

#include "unit/Rack.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <vector>

class RackProcessor : public juce::AudioProcessor {
public:
    RackProcessor();

    juce::AudioProcessorValueTreeState params;

    // How hard the guitar hits the rack, after INPUT LEVEL. 0 is full scale. Falls 20 dB per second.
    float inputPeakDb() const noexcept { return peakDb.load(std::memory_order_relaxed); }

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    void reset() override { startAfresh.store(true, std::memory_order_relaxed); }  // from any thread
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    bool isBusesLayoutSupported(const BusesLayout& layout) const override;

    void getStateInformation(juce::MemoryBlock& out) override;
    void setStateInformation(const void* data, int size) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

private:
    // Holds sound back by as long as the rack takes, so that bypassed sound lines up.
    struct Delay {
        std::vector<float> held;
        size_t at = 0;
        void prepare(int samples) { held.assign(static_cast<size_t>(samples), 0.0f); at = 0; }
        void clear() noexcept { std::fill(held.begin(), held.end(), 0.0f); }
        float next(float in) noexcept;
    };

    void play(juce::AudioBuffer<float>& audio, bool bypassed) noexcept;
    void processChunk(juce::AudioBuffer<float>& audio, int start, int count) noexcept;
    using Setting = const std::atomic<float>*;
    template <typename... Ids>
    std::array<Setting, sizeof...(Ids)> settings(Ids... ids) const {
        return {params.getRawParameterValue(ids)...};
    }
    unit::Knobs knobs() const noexcept;
    float setting(Setting value) const noexcept { return value->load(std::memory_order_relaxed); }
    float inputGain() const noexcept;

    unit::Rack rack;
    bool rackAwake = false;
    std::atomic<bool> startAfresh{false};  // the music program wants no sound left from before
    Delay delay[2];
    std::vector<float> dry[2], wet[2];
    bool jump = true;  // the first block after prepareToPlay starts at the settings, without fading to them
    juce::SmoothedValue<float> level;
    juce::SmoothedValue<float> powerFade;   // 1 is the rack, 0 is the guitar as it came
    juce::SmoothedValue<float> socketFade;  // 0 is input 1, 1 is input 2
    juce::SmoothedValue<float> sidesFade;   // 1 keeps left and right apart, for a host's own bypass
    std::atomic<float> peakDb{-100.0f};
    double fallPerSample = 0.0;

    Setting power, inputSocket, inputLevel, masterVolume, outputSocket;
    std::array<Setting, 5> filter;      // on, SENS, CUTOFF, Q, UP
    std::array<Setting, 3> compressor;  // on, ATTACK, SUSTAIN
    std::array<Setting, 4> overdrive;   // on, TONE, DRIVE, TURBO
    std::array<Setting, 3> distortion;  // on, TONE, DIST
    std::array<Setting, 4> phaser;      // on, RATE, DEPTH, RESONANCE
    std::array<Setting, 5> equalizer;   // on, HI, MID, LO, OUT LEVEL
    std::array<Setting, 4> digitalDelay;   // on, E.LEVEL, D.TIME, F.BACK
    std::array<Setting, 6> digitalChorus;  // on, RATE, DEPTH, E.LEVEL, PRE DELAY, F.BACK
};
