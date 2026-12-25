// The app and the plugin: sound from the computer in, through the rack, and back out.
#pragma once

#include "plugin/PatchBank.h"
#include "unit/Rack.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <vector>

juce::String readable(const std::string& text);  // the rack's letters differ from a computer's in three places

class RackProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    RackProcessor();
    ~RackProcessor() override { stopTimer(); }

    juce::AudioProcessorValueTreeState params;

    // How hard the guitar hits the rack, after INPUT LEVEL. 0 is full scale. Falls 20 dB per second.
    float inputPeakDb() const noexcept { return peakDb.load(std::memory_order_relaxed); }

    int slot() const noexcept { return slotNow.load(); }
    Patch current() const;  // what you hear now, edits included
    void loadPatch(int slot);  // drops edits and ends a mute. On the message thread
    void dropEdits();  // back to the patch or the song as it was opened, or last stored
    juce::Result writePatch(int slot);  // changes nothing you hear
    void rename(const std::string& name);
    void setPedal(int pedal);  // 1 to 27, or 0 for none
    void moveSetting(const char* id, float value);  // as a hand would, so that a music program can record it
    int loads() const noexcept { return loadsDone.load(); }  // counts up with every patch or song loaded
    PatchBank& patches() noexcept { return bank; }

    struct Midi {
        int channel = 1;
        bool omni = true;  // every channel counts
        int expression = 16, mute = 80;  // the numbers of the pedals' controllers
        bool operator==(const Midi&) const = default;
    };
    static constexpr int kControllers = 120;  // MIDI has 128, but the last 8 are messages of another kind
    Midi midi() const noexcept { return {midiChannel, omni, expression, mutePedal}; }
    void setMidi(Midi midi);
    int takeController() noexcept { return lastController.exchange(-1); }  // the last that moved, once, or -1
    bool muted() const noexcept { return mutedNow; }
    void followMidi();  // moves the settings to where the pedals are. 60 times a second, on the message thread

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    void reset() override { startAfresh.store(true, std::memory_order_relaxed); }  // from any thread
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;
    void processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    bool isBusesLayoutSupported(const BusesLayout& layout) const override;

    void getStateInformation(juce::MemoryBlock& out) override;
    void setStateInformation(const void* data, int size) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return kPatches; }
    int getCurrentProgram() override { return slot(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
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

    void timerCallback() override { followMidi(); }
    void load(int slot) { use(bank.read(slot), slot); }
    void use(const Patch& patch, int slot);
    void keep(const Patch& patch);
    void tellProgram();
    void forgetMidi() noexcept;
    void play(juce::AudioBuffer<float>& audio, const juce::MidiBuffer& midi, bool bypassed) noexcept;
    void playUntilMessage(juce::AudioBuffer<float>& audio, int start, int count, bool bypassed) noexcept;
    void hear(const juce::MidiMessageMetadata& message) noexcept;
    void processChunk(juce::AudioBuffer<float>& audio, int start, int count) noexcept;
    using Setting = const std::atomic<float>*;
    unit::Knobs knobs() const noexcept;
    float setting(Setting value) const noexcept { return value->load(std::memory_order_relaxed); }
    float inputGain() const noexcept;

    // Lives while a patch or a song loads. Until then the audio thread keeps the knobs it has, so that no block plays half
    // a patch.
    struct Loading {
        RackProcessor& p;
        explicit Loading(RackProcessor& rack) : p(rack) { ++p.loading; }
        ~Loading() { ++p.loadsDone; --p.loading; }
    };

    unit::Rack rack;
    unit::Knobs knobsNow;  // the audio thread's own
    bool rackAwake = false;
    std::atomic<bool> startAfresh{false};  // the music program wants no sound left from before
    Delay delay[2];
    std::vector<float> dry[2], wet[2];
    bool jump = true;  // the first block after prepareToPlay starts at the settings, without fading to them
    juce::SmoothedValue<float> level;
    juce::SmoothedValue<float> powerFade;   // 1 is the rack, 0 is the guitar as it came
    juce::SmoothedValue<float> socketFade;  // 0 is input 1, 1 is input 2
    juce::SmoothedValue<float> muteFade;    // 0 is silence, from the mute pedal
    juce::SmoothedValue<float> sidesFade;   // 1 keeps left and right apart, for a host's own bypass
    std::atomic<float> peakDb{-100.0f};
    double fallPerSample = 0.0;

    Setting power, inputSocket, inputLevel, outputSocket;
    std::array<Setting, 8> effectOn;  // as kEffects
    std::array<Setting, 27> values;   // as kControls

    PatchBank bank;
    std::atomic<int> loading{0}, loadsDone{0};
    std::atomic<int> slotNow{0}, pedalNow{0};
    std::atomic<int> midiChannel{1}, expression{16}, mutePedal{80};
    std::atomic<bool> omni{true}, mutedNow{false};
    // From the audio thread to followMidi(). -1 is none.
    std::atomic<int> wantedSlot{-1}, pedalPosition{-1}, lastController{-1};
    juce::CriticalSection nameLock;  // hosts may open and save a song from any thread
    std::string nameNow;
    Patch kept;  // what dropEdits() goes back to
};
