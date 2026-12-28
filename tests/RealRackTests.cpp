// Copying the patches of a pretend rack, first without the window and then with it. Time is only a number here.
#include "plugin/PatchBank.h"
#include "plugin/RealRackWindow.h"
#include "tests/FakeRack.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <map>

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

namespace {

using Port = juce::MidiDeviceInfo;

// What a MIDI interface with a pretend rack behind it looks like from the window. It outlives the window.
struct Cable {
    FakeRack rack;
    double now = 1000.0;
    juce::Array<juce::MidiDeviceInfo> from{Port{"Interface", "in 1"}}, to{Port{"Interface", "out 1"}};
    bool taken = false;  // by another program
    juce::String openedFrom, openedTo;
    std::function<void(const juce::MidiMessage&)> heard;
};

struct FakePorts : RackPorts {
    Cable& cable;
    explicit FakePorts(Cable& c) : cable(c) {}
    juce::Array<juce::MidiDeviceInfo> from() override { return cable.from; }
    juce::Array<juce::MidiDeviceInfo> to() override { return cable.to; }
    bool open(const juce::String& f, const juce::String& t, std::function<void(const juce::MidiMessage&)> h) override {
        if (cable.taken)
            return false;
        cable.openedFrom = f;
        cable.openedTo = t;
        cable.heard = std::move(h);
        return true;
    }
    void send(const juce::MidiMessage& message) override {
        REQUIRE(cable.heard != nullptr);
        cable.rack.hear(message, cable.now);
    }
    void close() override { cable.heard = nullptr; }
    double now() override { return cable.now; }
};

struct Window {
    juce::ScopedJuceInitialiser_GUI juce;
    Cable cable;
    juce::File folder = PatchBank::file().getSiblingFile("Real rack");
    std::unique_ptr<RealRackWindow> window = std::make_unique<RealRackWindow>(std::make_unique<FakePorts>(cable), folder);

    template <typename Part>
    Part& part(const juce::String& id) {
        auto* found = dynamic_cast<Part*>(window->findChildWithID(id));
        INFO(id);
        REQUIRE(found != nullptr);
        return *found;
    }
    std::string text() { return part<juce::Label>("text").getText().toStdString(); }
    std::string go() { return part<juce::Button>("go").getButtonText().toStdString(); }
    void press() { part<juce::Button>("go").onClick(); }
    void wait(double seconds) {
        for (const double end = cable.now + seconds * 1000.0; cable.now < end; cable.now += 1000.0 / 60.0) {
            for (const auto& message : cable.rack.arriving(cable.now))
                if (cable.heard != nullptr)
                    cable.heard(message);
            window->timerCallback();
        }
    }
    juce::Array<juce::File> saved(const juce::String& name) {
        return folder.findChildFiles(juce::File::findFiles, true, name);
    }
    // Whether all of the text can be read, in the font and the place it has.
    bool textFits() {
        auto& label = part<juce::Label>("text");
        const auto area = label.getBorderSize().subtractedFrom(label.getLocalBounds()).toFloat();
        juce::AttributedString words;
        words.append(label.getText(), label.getFont().withHorizontalScale(1.15f));  // other computers have wider letters
        juce::TextLayout layout;
        layout.createLayout(words, area.getWidth());
        // One line to spare, as the label may break the lines elsewhere.
        return window->getLocalBounds().contains(label.getBounds()) &&
               layout.getHeight() + label.getFont().getHeight() <= area.getHeight();
    }
};

}  // namespace

TEST_CASE("a real rack is backed up by clicking") {
    Window w;
    CHECK(w.text().starts_with("Copies the rack's 128 patches to this computer. Nothing on the rack changes."));
    CHECK(w.go() == "START");
    CHECK_FALSE(w.part<juce::Button>("files").isVisible());
    CHECK(w.textFits());
    w.cable.rack.channel = 9;
    w.press();
    w.wait(0.1);
    CHECK(w.text() == "Looking for the rack...");
    CHECK(w.go() == "STOP");
    CHECK(w.cable.openedFrom == "in 1");
    CHECK(w.cable.openedTo == "out 1");
    CHECK_FALSE(w.part<juce::ComboBox>("from").isEnabled());
    w.wait(6.0);
    CHECK(w.text().starts_with("Copying patch "));
    CHECK(w.text().find(" of 128: A-") != std::string::npos);
    w.wait(20.0);
    CHECK(w.text() == "All 128 patches are saved.");
    CHECK(w.go() == "START");
    CHECK(w.cable.heard == nullptr);
    CHECK(w.part<juce::ComboBox>("from").isEnabled());
    CHECK(w.part<juce::Button>("files").isVisible());

    REQUIRE(w.saved("patches.syx").size() == 1);
    juce::MemoryBlock backup;
    REQUIRE(w.saved("patches.syx")[0].loadFileAsData(backup));
    CHECK(imagesIn(backup) == w.cable.rack.images);
    REQUIRE(w.saved("log.txt").size() == 1);
    const auto log = w.saved("log.txt")[0].loadFileAsString();
    for (const char* words : {"Rack Eight", "Interface", "channel 9", "All 128 patches are saved.", "OUT  F0 41 08 13 11 40 00"}) {
        INFO(words);
        CHECK(log.contains(words));
    }

    w.press();  // again, at once
    w.wait(20.0);
    CHECK(w.saved("patches.syx").size() == 2);
}

TEST_CASE("half a copy of the rack is never saved as a backup") {
    Window w;
    w.cable.rack.silentAfter = 40;  // as when the interface is unplugged
    w.press();
    w.wait(20.0);
    CHECK(w.text() == "Only 40 of 128 patches arrived, then the rack fell silent. No backup was saved. Press START to try again.");
    CHECK(w.go() == "START");
    CHECK(w.textFits());
    CHECK(w.saved("patches.syx").isEmpty());
    CHECK(w.saved("log.txt").size() == 1);
    w.cable.from.clear();
    w.cable.to.clear();
    w.wait(1.5);
    CHECK(w.text().find("No backup was saved.") != std::string::npos);  // still
    CHECK(w.text().find("This computer sees no MIDI interface.") != std::string::npos);
    CHECK(w.textFits());
}

TEST_CASE("a rack that answers nothing can send its patches by hand") {
    Window w;
    w.cable.rack.answers = false;
    w.press();
    w.wait(6.0);
    CHECK(w.text().starts_with("The rack does not answer."));
    CHECK(w.text().find("turn to BULK DUMP") != std::string::npos);
    CHECK(w.textFits());
    CHECK(w.go() == "STOP");
    w.cable.rack.dump(w.cable.now);
    w.wait(1.0);
    CHECK(w.text().starts_with("Copying patch "));
    w.wait(10.0);
    CHECK(w.text() == "All 128 patches are saved.");
}

TEST_CASE("stopping the copy closes the ports and keeps the log") {
    Window w;
    w.press();
    w.wait(3.0);
    w.press();
    CHECK(w.text() == "Stopped. No backup was saved.");
    CHECK(w.go() == "START");
    CHECK(w.cable.heard == nullptr);
    CHECK(w.saved("log.txt").size() == 1);
    CHECK(w.saved("patches.syx").isEmpty());

    w.press();
    w.wait(3.0);
    w.window.reset();
    CHECK(w.cable.heard == nullptr);
    CHECK(w.saved("log.txt").size() == 2);
}

TEST_CASE("the lists of MIDI ports follow what is plugged in") {
    Window w;
    auto &from = w.part<juce::ComboBox>("from"), &to = w.part<juce::ComboBox>("to");
    CHECK(from.getText() == "Interface");  // the only one is chosen already
    CHECK(to.getText() == "Interface");

    w.cable.from.clear();
    w.cable.to.clear();
    w.wait(1.5);
    CHECK(from.getNumItems() == 0);
    CHECK(w.text() == "This computer sees no MIDI interface. Plug it in and it will show up here.");
    CHECK_FALSE(w.part<juce::Button>("go").isEnabled());

    w.cable.from = {Port{"Keyboard", "in 7"}, Port{"Interface", "in 1"}};
    w.cable.to = {Port{"Interface", "out 1"}};
    w.wait(1.5);
    CHECK(from.getNumItems() == 2);
    CHECK(from.getSelectedItemIndex() == -1);
    CHECK(to.getText() == "Interface");
    REQUIRE(w.part<juce::Button>("go").isEnabled());
    w.press();
    CHECK(w.text() == "Choose a MIDI port in both lists first.");
    CHECK(w.go() == "START");
    from.setSelectedItemIndex(1, juce::sendNotificationSync);
    w.cable.from.insert(0, Port{"Drums", "in 8"});
    w.wait(1.5);
    CHECK(from.getNumItems() == 3);
    CHECK(from.getText() == "Interface");  // still
    w.press();
    CHECK(w.cable.openedFrom == "in 1");
}

TEST_CASE("the window says when it cannot use a port or save a file") {
    Window w;
    w.cable.taken = true;
    w.press();
    w.wait(0.1);
    CHECK(w.text() == "Another program is using that MIDI port. Quit it and try again.");
    CHECK(w.go() == "START");
    CHECK(w.textFits());
    w.cable.taken = false;
    REQUIRE(w.folder.replaceWithText("a file where the folder should be"));
    w.press();
    w.wait(20.0);
    CHECK(w.text() == "The patches came over, but the file could not be saved.");
    CHECK_FALSE(w.part<juce::Button>("files").isVisible());
}

TEST_CASE("everything in the rack's window has a name for screen readers, and none is Roland's") {
    Window w;
    CHECK(w.part<juce::ComboBox>("from").getTitle() == "MIDI from the rack");
    CHECK(w.part<juce::ComboBox>("to").getTitle() == "MIDI to the rack");
    for (auto* child : w.window->getChildren()) {
        const auto words = child->getName() + child->getTitle() + child->getDescription();
        CHECK_FALSE(words.containsIgnoreCase("roland"));
    }
}

#if JUCE_MAC || JUCE_LINUX  // only these can make MIDI ports of their own
constexpr const char* kTestPort = "Rack Eight test";

// The rack's end of the cables, in a program of its own. Ends when no question has come for a while.
TEST_CASE("plays a rack on real MIDI ports", "[.playrack]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    struct Far : juce::MidiInputCallback {
        juce::CriticalSection lock;
        FakeRack rack;
        double heardAt = juce::Time::getMillisecondCounterHiRes();
        void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override {
            const juce::ScopedLock us(lock);
            heardAt = juce::Time::getMillisecondCounterHiRes();
            rack.hear(message, heardAt);
        }
    } far;
    far.rack.channel = 2;
    const auto in = juce::MidiInput::createNewDevice(kTestPort, &far);
    const auto out = juce::MidiOutput::createNewDevice(kTestPort);
    REQUIRE((in != nullptr && out != nullptr));
    in->start();
    for (bool wanted = true; wanted; juce::Thread::sleep(2)) {
        const juce::ScopedLock us(far.lock);
        const double now = juce::Time::getMillisecondCounterHiRes();
        for (const auto& answer : far.rack.arriving(now))
            out->sendMessageNow(answer);
        wanted = now - far.heardAt < 5000.0;
    }
}

// By hand: plugin_tests "[.midi]" copies that rack through the computer's own MIDI, in half a minute of real time.
TEST_CASE("backs up a rack over real MIDI ports", "[.midi]") {
    juce::ChildProcess far;
    REQUIRE(far.start(juce::StringArray{
        juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName(), "[.playrack]"}));
    juce::Thread::sleep(1500);
    const juce::ScopedJuceInitialiser_GUI juce;
    juce::AudioDeviceManager app;
    const auto folder = PatchBank::file().getSiblingFile("Real rack");
    for (const bool alreadyOpen : {false, true}) {  // in the app, for pedals
        INFO("the app has the port open already: " << alreadyOpen);
        for (const auto& port : juce::MidiInput::getAvailableDevices())
            if (port.name == kTestPort)
                app.setMidiInputDeviceEnabled(port.identifier, alreadyOpen);
        RealRackWindow window(computersPorts(app), folder);
        for (const char* id : {"from", "to"}) {
            auto& box = dynamic_cast<juce::ComboBox&>(*window.findChildWithID(id));
            for (int i = 0; i < box.getNumItems(); ++i)
                if (box.getItemText(i) == kTestPort)
                    box.setSelectedItemIndex(i, juce::dontSendNotification);
            REQUIRE(box.getText() == kTestPort);  // never any other: there may be real instruments
        }
        auto& go = dynamic_cast<juce::Button&>(*window.findChildWithID("go"));
        const double from = juce::Time::getMillisecondCounterHiRes();
        go.onClick();
        while (go.getButtonText() == "STOP" && juce::Time::getMillisecondCounterHiRes() - from < 30000.0) {
            juce::Thread::sleep(16);
            window.timerCallback();
        }
        WARN("took " << (juce::Time::getMillisecondCounterHiRes() - from) / 1000.0 << " seconds");
        CHECK(dynamic_cast<juce::Label&>(*window.findChildWithID("text")).getText() == "All 128 patches are saved.");
        const auto files = folder.findChildFiles(juce::File::findFiles, true, "patches.syx");
        REQUIRE(files.size() == (alreadyOpen ? 2 : 1));
        for (const auto& file : files) {
            juce::MemoryBlock backup;
            REQUIRE(file.loadFileAsData(backup));
            CHECK(imagesIn(backup) == strangeImages());
        }
    }
    CHECK(far.waitForProcessToFinish(10000));
}
#endif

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
