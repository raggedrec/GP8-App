// The app and the plugin: sound from the computer in, through the rack, and back out.
#pragma once

#include "unit/OverdriveUnit.h"

#include <juce_audio_processors/juce_audio_processors.h>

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
    double getTailLengthSeconds() const override { return 0.0; }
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
        float next(float in) noexcept;
    };

    void processChunk(juce::AudioBuffer<float>& audio, int start, int count) noexcept;
    unit::OverdriveKnobs knobs() const noexcept;
    float setting(const std::atomic<float>* value) const noexcept { return value->load(std::memory_order_relaxed); }
    float inputGain() const noexcept;
    float masterGain() const noexcept;

    unit::OverdriveUnit rack;
    bool rackAwake = false;
    Delay delay[2];
    std::vector<float> dry, wet;
    juce::SmoothedValue<float> level, volume, powerFade;
    std::atomic<float> peakDb{-100.0f};
    double fallPerSample = 0.0;

    std::atomic<float>*power, *inputLevel, *odOn, *odTone, *odDrive, *odTurbo, *masterVolume;
};
