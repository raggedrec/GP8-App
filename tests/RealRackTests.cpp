// Copying the patches of a pretend rack. Time is only a number here.
#include "plugin/RealRack.h"
#include "tests/FakeRack.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

namespace {

using State = RealRack::State;

struct Session {
    FakeRack rack;
    double now = 5000.0, lastTraffic = 0.0, closest = 1000.0;  // closest: a question after any other message
    std::vector<juce::MidiMessage> questions;
    RealRack app{[this](const juce::MidiMessage& m) {
        const auto* bytes = m.getRawData();
        // Nothing but questions may ever go to a real rack.
        REQUIRE(m.getRawDataSize() == 11);
        REQUIRE((bytes[0] == 0xF0 && bytes[1] == 0x41 && bytes[2] < 16 && bytes[3] == 0x13 && bytes[4] == 0x11));
        closest = std::min(closest, now - lastTraffic);
        lastTraffic = now;
        questions.push_back(m);
        rack.hear(m, now);
    }};

    void run(double milliseconds) {
        for (const double end = now + milliseconds; now < end; now += 1.0) {
            for (const auto& message : rack.arriving(now)) {
                if (message.isSysEx())
                    lastTraffic = now;
                app.receive(message, now);
            }
            app.tick(now);
        }
    }
    // For at most so many seconds. Returns how many it took.
    double runWhile(State state, double seconds) {
        const double from = now;
        while (app.state() == state && now - from < seconds * 1000.0)
            run(1.0);
        return (now - from) / 1000.0;
    }
    double copy(double seconds = 30.0) {
        app.start(now);
        const double finding = runWhile(State::finding, 10.0);
        return finding + runWhile(State::reading, seconds);
    }
};

}  // namespace

TEST_CASE("all 128 patches come over from the rack, byte for byte") {
    for (const int channel : {1, 7, 16}) {
        Session session;
        INFO("channel " << channel);
        session.rack.channel = channel;
        const double seconds = session.copy();
        CHECK(session.app.state() == State::done);
        CHECK(session.app.channel() == channel);
        CHECK(session.app.complete() == 128);
        CHECK(session.app.images() == session.rack.images);
        CHECK(seconds < 15.0);
        CHECK(session.closest >= 20.0);  // the rack needs that long between messages
    }
}

TEST_CASE("a rack that sends each value by itself is copied too") {
    Session session;
    session.rack.singleBytes = true;
    session.copy(200.0);
    CHECK(session.app.state() == State::done);
    CHECK(session.app.images() == session.rack.images);
}

TEST_CASE("the rack's own channel counts, whichever it answers to") {
    Session session;
    session.rack.channel = 5;
    session.rack.omni = true;
    session.copy();
    CHECK(session.app.state() == State::done);
    CHECK(session.app.channel() == 5);
    CHECK(session.questions.back().getRawData()[2] == 4);
}

TEST_CASE("a slow rack is copied too") {
    Session session;
    session.rack.delay = 400.0;
    session.copy(120.0);
    CHECK(session.app.state() == State::done);
    CHECK(session.app.images() == session.rack.images);
}

TEST_CASE("a damaged answer from the rack is asked for again") {
    Session session;
    session.rack.damageEvery = 10;
    session.copy();
    CHECK(session.app.state() == State::done);
    CHECK(session.app.images() == session.rack.images);
}

TEST_CASE("a rack that falls silent ends the copy") {
    Session session;
    session.rack.silentAfter = 40;
    session.app.start(session.now);
    while (session.app.complete() < 40 && session.now < 30000.0)
        session.run(1.0);
    CHECK(session.runWhile(State::reading, 10.0) < 2.0);
    CHECK(session.app.state() == State::failed);
    CHECK(session.app.complete() == 40);
}

TEST_CASE("without an answer the app listens, and patches sent by hand complete the copy") {
    Session session;
    session.rack.answers = false;
    session.rack.channel = 3;
    session.app.start(session.now);
    CHECK(session.runWhile(State::finding, 10.0) < 5.0);
    CHECK(session.app.state() == State::listening);
    CHECK(session.questions.size() == 16);
    session.run(60000.0);  // someone walks over to the rack
    CHECK(session.app.state() == State::listening);
    session.rack.dump(session.now);
    session.runWhile(State::listening, 10.0);
    CHECK(session.app.state() == State::done);
    CHECK(session.app.channel() == 3);
    CHECK(session.app.images() == session.rack.images);
    CHECK(session.questions.size() == 16);
}

TEST_CASE("patches sent by hand with one missing are no backup") {
    Session session;
    session.rack.answers = false;
    session.app.start(session.now);
    session.runWhile(State::finding, 10.0);
    session.rack.dump(session.now, 77);
    CHECK(session.runWhile(State::listening, 20.0) < 10.0);
    CHECK(session.app.state() == State::failed);
    CHECK(session.app.complete() == 127);
}

TEST_CASE("clock, notes and patch changes do not disturb the copy") {
    Session session;
    session.rack.chatter = true;
    session.copy();
    CHECK(session.app.state() == State::done);
    CHECK(session.app.images() == session.rack.images);
    // The log keeps what tells something, and clock only once.
    const auto log = session.app.log().joinIntoString("\n");
    CHECK(log.contains("OUT  F0 41 00 13 11 40 00 00 32 0E F7"));
    CHECK(log.contains("IN   C0 05"));
    CHECK(log.indexOf("IN   F8") > 0);
    CHECK(log.indexOf("IN   F8") == log.lastIndexOf("IN   F8"));

    // Nor does a clock that never stops, while the rack says nothing.
    Session silent;
    silent.rack.answers = false;
    silent.app.start(silent.now);
    for (int i = 0; i < 10000; i += 10) {
        silent.app.receive(juce::MidiMessage::midiClock(), silent.now);
        silent.run(10.0);
    }
    CHECK(silent.app.state() == State::listening);
}

TEST_CASE("stop and start begin a new copy") {
    Session session;
    session.app.start(session.now);
    session.run(2000.0);
    CHECK(session.app.complete() > 5);
    CHECK(session.app.busy());
    session.app.stop();
    CHECK(session.app.state() == State::idle);
    const auto asked = session.questions.size();
    session.run(2000.0);
    CHECK(session.questions.size() == asked);
    session.rack.images[0].bytes[3] ^= 1;  // changed on the rack in the meantime
    session.app.start(session.now);
    CHECK(session.app.complete() == 0);
    CHECK(session.app.channel() == 0);
    CHECK(session.app.log().size() <= 1);
    session.runWhile(State::finding, 10.0);
    session.runWhile(State::reading, 30.0);
    CHECK(session.app.state() == State::done);
    CHECK(session.app.images() == session.rack.images);
}

// By hand: RACK_EIGHT_BACKUP=patches.syx plugin_tests "[.backup]" lists what differs from the factory's charts.
TEST_CASE("compares a backup of a real rack with the factory's patches", "[.backup]") {
    const auto* path = std::getenv("RACK_EIGHT_BACKUP");
    REQUIRE(path != nullptr);
    juce::MemoryBlock backup;
    REQUIRE(juce::File(juce::String::fromUTF8(path)).loadFileAsData(backup));
    const auto images = imagesIn(backup);
    REQUIRE(images.has_value());
    int same = 0;
    for (int slot = 0; slot < kPatches; ++slot) {
        const auto theirs = patchFrom((*images)[static_cast<size_t>(slot)]);
        const auto& ours = factoryPatches()[static_cast<size_t>(slot)];
        juce::StringArray differences;
        if (theirs.name != ours.name)
            differences.add("name \"" + juce::String(theirs.name) + "\"");
        if (theirs.pedal != ours.pedal)
            differences.add("pedal " + juce::String(theirs.pedal) + " for " + juce::String(ours.pedal));
        for (size_t effect = 0; effect < 8; ++effect)
            if (theirs.on[effect] != ours.on[effect])
                differences.add(juce::String(kEffects[effect].shortName) + (theirs.on[effect] ? " on" : " off"));
        for (size_t i = 0; i < kControls.size(); ++i) {
            const auto effect = static_cast<size_t>(kControls[i].effect);
            if ((effect == 8 || ours.on[effect]) && theirs.values[i] != ours.values[i])  // the charts leave the others out
                differences.add(juce::String(kControls[i].id) + " " + juce::String(theirs.values[i]) + " for " +
                                juce::String(ours.values[i]));
        }
        same += differences.isEmpty() ? 1 : 0;
        if (!differences.isEmpty())
            WARN(slotName(slot) << " " << ours.name << ": " << differences.joinIntoString(", ").toStdString());
    }
    WARN(same << " of 128 are the factory's");
}
