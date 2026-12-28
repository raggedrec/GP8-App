// Finds a real rack and copies its 128 patches. It only ever sends questions, so nothing on the rack changes. The ports and
// the clock are the caller's. On one thread, with times in milliseconds.
#pragma once

#include "plugin/RackMessages.h"

#include <functional>

class RealRack {
public:
    enum class State {
        idle,
        finding,    // asks on one channel after the other
        reading,    // asks for one patch after the other
        listening,  // the rack answers no questions, but its owner can send the patches by hand
        done,
        failed
    };

    explicit RealRack(std::function<void(const juce::MidiMessage&)> sendMessage) : send(std::move(sendMessage)) {}
    void start(double now);
    void receive(const juce::MidiMessage& message, double now);
    void tick(double now);  // many times a second
    void stop() { stateNow = State::idle; }

    State state() const { return stateNow; }
    bool busy() const { return stateNow == State::finding || stateNow == State::reading || stateNow == State::listening; }
    int channel() const { return itsChannel; }  // 1 to 16, or 0 while it has not answered
    int complete() const;                       // how many patches are whole
    const RackImages& images() const { return patches; }
    const juce::StringArray& log() const { return lines; }  // everything sent and heard, with the time since the start

private:
    void ask(int slot, int onChannel, double now);
    void note(const char* way, const juce::MidiMessage& message, double now);
    int nextSlot() const;  // the first that is not whole, or kPatches

    std::function<void(const juce::MidiMessage&)> send;
    State stateNow = State::idle;
    RackImages patches;
    int itsChannel = 0, askedChannel = 0, askedSlot = 0, tries = 0;
    double startedAt = 0.0, askedAt = 0.0, heardAt = 0.0;
    juce::StringArray lines;
    std::bitset<256> noted;  // messages of one byte, such as clock, are noted once
};
