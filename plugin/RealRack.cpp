#include "plugin/RealRack.h"

#include <algorithm>

namespace {

// In milliseconds.
constexpr double kChannelWait = 300.0;  // for an answer on each channel
constexpr double kPause = 25.0;         // before the next question. The rack needs more than 20
constexpr double kPatience = 500.0;     // before the same question again
constexpr int kTries = 3;
constexpr double kDumpOver = 3000.0;    // this long after the last patch sent by hand, no more will come

}  // namespace

void RealRack::start(double now) {
    stateNow = State::finding;
    patches = {};
    itsChannel = 0;
    startedAt = now;
    lines.clear();
    noted.reset();
    ask(0, 1, now);
}

void RealRack::receive(const juce::MidiMessage& message, double now) {
    if (!busy())
        return;
    note("IN ", message, now);
    const auto answer = answerIn(message);
    if (!answer)
        return;
    itsChannel = answer->channel;
    heardAt = now;
    place(patches, *answer);
    if (complete() == kPatches)
        stateNow = State::done;
    else if (stateNow == State::finding)
        stateNow = State::reading;  // the question for the first patch is already out
}

void RealRack::tick(double now) {
    if (stateNow == State::finding && now - askedAt >= kChannelWait) {
        if (askedChannel < 16)
            ask(0, askedChannel + 1, now);
        else
            stateNow = State::listening;
    } else if (stateNow == State::reading) {
        const double quiet = now - std::max(askedAt, heardAt);
        if (nextSlot() != askedSlot) {
            if (quiet >= kPause)
                ask(nextSlot(), itsChannel, now);
        } else if (quiet >= kPatience) {
            if (tries < kTries)
                ask(askedSlot, itsChannel, now);
            else
                stateNow = State::failed;
        }
    } else if (stateNow == State::listening && itsChannel != 0 && now - heardAt >= kDumpOver) {
        stateNow = State::failed;
    }
}

int RealRack::complete() const {
    return static_cast<int>(std::count_if(patches.begin(), patches.end(), [](auto& patch) { return patch.whole(); }));
}

int RealRack::nextSlot() const {
    return static_cast<int>(std::find_if(patches.begin(), patches.end(), [](auto& patch) { return !patch.whole(); }) -
                            patches.begin());
}

void RealRack::ask(int slot, int onChannel, double now) {
    tries = stateNow == State::reading && slot == askedSlot ? tries + 1 : 1;
    askedSlot = slot;
    askedChannel = onChannel;
    askedAt = now;
    const auto question = askFor(slot, onChannel);
    note("OUT", question, now);
    send(question);
}

void RealRack::note(const char* way, const juce::MidiMessage& message, double now) {
    const auto* bytes = message.getRawData();
    const int size = message.getRawDataSize();
    if (size == 1 && noted[bytes[0]])
        return;
    if (size == 1)
        noted.set(bytes[0]);
    lines.add(juce::String(juce::roundToInt(now - startedAt)).paddedLeft(' ', 8) + " ms  " + way + "  " +
              juce::String::toHexString(bytes, size).toUpperCase());
}
