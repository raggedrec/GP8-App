// The app's window for a real rack: which MIDI ports to use, how far the copy is, and where the files are.
#pragma once

#include "plugin/RealRack.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

// The computer's MIDI and its clock, or a test's.
struct RackPorts {
    virtual ~RackPorts() = default;
    virtual juce::Array<juce::MidiDeviceInfo> from() = 0;
    virtual juce::Array<juce::MidiDeviceInfo> to() = 0;
    // By identifier. False if another program has one of them. Messages arrive on any thread, until close().
    virtual bool open(const juce::String& from, const juce::String& to,
                      std::function<void(const juce::MidiMessage&)> heard) = 0;
    virtual void send(const juce::MidiMessage& message) = 0;
    virtual void close() = 0;
    virtual double now() { return juce::Time::getMillisecondCounterHiRes(); }
};
std::unique_ptr<RackPorts> computersPorts(juce::AudioDeviceManager& app);

class RealRackWindow : public juce::Component, public juce::Timer {
public:
    // Every copy gets a folder of its own in this one.
    RealRackWindow(std::unique_ptr<RackPorts> rackPorts, juce::File backups);
    ~RealRackWindow() override;
    void resized() override;
    void timerCallback() override;

private:
    void listPorts();
    void start();
    void end(juce::String how);  // and saves what there is
    bool saveBackup() const;
    void show();
    juce::String saying() const;

    std::unique_ptr<RackPorts> ports;
    juce::File folder, latest;  // latest: the last copy's own folder, once there is one
    RealRack rack{[this](const juce::MidiMessage& message) { ports->send(message); }};
    juce::String result;  // how the last copy ended
    int ticks = 0;

    juce::CriticalSection lock;
    std::vector<juce::MidiMessage> heard;  // since the last tick, from the ports' thread

    juce::Array<juce::MidiDeviceInfo> fromList, toList;
    juce::Label fromName{{}, "MIDI from the rack"}, toName{{}, "MIDI to the rack"}, text;
    juce::ComboBox from, to;
    juce::TextButton go, files{"SHOW THE FILES"};
    double progress = 0.0;
    juce::ProgressBar bar{progress};
};
