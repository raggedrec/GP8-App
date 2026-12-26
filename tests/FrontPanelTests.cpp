// The buttons and the dial, as a player presses them, and what the display then says.
#include "plugin/FrontPanel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <map>
#include <random>

namespace {

using Key = FrontPanel::Key;
using Lines = std::array<std::string, 2>;

struct Rig {
    juce::ScopedJuceInitialiser_GUI juce;
    RackProcessor rack;
    FrontPanel panel{rack};

    void press(std::initializer_list<Key> keys) {
        for (const auto key : keys)
            panel.press(key);
    }
    void press(Key key) { panel.press(key); }
    void turn(int steps, bool fast = false) { panel.turn(steps, fast); }
    void wait(int ticks) {
        while (ticks-- > 0)
            panel.tick();
    }
    Lines lines() const { return panel.view().lines; }
    std::pair<bool, bool> points() const { return {panel.view().firstPoint, panel.view().secondPoint}; }
    std::string place() const {
        const auto view = panel.view();
        return std::string{view.group, '-', static_cast<char>('0' + view.bank), '-', static_cast<char>('0' + view.number)};
    }
    float get(const char* id) const { return rack.params.getRawParameterValue(id)->load(); }
    void set(const char* id, float value) {
        auto* setting = rack.params.getParameter(id);
        setting->setValueNotifyingHost(setting->convertTo0to1(value));
    }
    void send(const juce::MidiMessage& message) {
        rack.prepareToPlay(48000.0, 128);
        juce::AudioBuffer<float> audio(2, 128);
        audio.clear();
        juce::MidiBuffer midi;
        midi.addEvent(message, 0);
        rack.processBlock(audio, midi);
        rack.followMidi();
    }
};

const Lines kTuneUp{"Tune Up?        ", "* 2 * * * 6 7 8 "};

int control(const char* id) {
    for (size_t i = 0; i < kControls.size(); ++i)
        if (std::string(kControls[i].id) == id)
            return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_CASE("the panel edits and stores as on the rack") {
    Rig r;
    CHECK(r.lines() == kTuneUp);
    CHECK(r.place() == "A-1-1");
    CHECK(r.points() == std::pair{false, false});
    r.press(Key::edit);
    CHECK(r.lines() == Lines{"EFFECT ON/OFF   ", "* 2 * * * 6 7 8 "});
    CHECK(r.points() == std::pair{true, false});
    r.turn(1);
    CHECK(r.lines() == Lines{"2.COMPRESSOR    ", "ATTACK      =100"});
    r.press(Key::value);
    CHECK(r.points() == std::pair{true, true});
    r.turn(-30);
    CHECK(r.lines()[1] == "ATTACK      = 70");
    CHECK(r.get("cs_attack") == 70.0f);  // heard at once
    r.press(Key::escape);
    CHECK(r.lines()[1] == "ATTACK      =100");
    CHECK(r.points() == std::pair{true, false});
    r.press(Key::value);
    r.turn(-30);
    r.press(Key::edit);
    CHECK(r.points() == std::pair{true, false});
    CHECK(r.rack.patches().read(0).values[4] == 100.0f);
    r.press(Key::write);
    CHECK(r.lines()[0] == "WRITING....     ");
    r.wait(19);
    CHECK(r.lines()[0] == "WRITING....     ");
    r.wait(1);
    CHECK(r.lines()[0] == "Tune Up?        ");
    CHECK(r.points() == std::pair{false, false});
    CHECK(r.rack.patches().read(0).values[4] == 70.0f);
}

TEST_CASE("VALUE keeps a change, and WRITE in Value keeps it and stores") {
    Rig r;
    r.press(Key::edit);
    r.turn(2);
    r.press(Key::value);
    r.turn(-1);
    r.press(Key::value);
    CHECK(r.points() == std::pair{true, false});
    CHECK(r.get("cs_sustain") == 99.0f);
    r.press(Key::value);
    r.turn(-1);
    r.press(Key::write);
    r.wait(20);
    CHECK(r.lines()[0] == "Tune Up?        ");
    CHECK(r.rack.patches().read(0).values[5] == 98.0f);
}

TEST_CASE("the dial stops at both ends of the pages, and of a value") {
    Rig r;
    r.press(Key::edit);
    r.turn(-5);
    CHECK(r.lines()[0] == "EFFECT ON/OFF   ");
    r.turn(500);
    CHECK(r.lines() == Lines{"NAME EDIT       ", "Tune Up?        "});
    r.turn(-1);
    CHECK(r.lines()[0] == "EV-5 PARAMETER  ");
    r.turn(-1);
    CHECK(r.lines()[0] == "MASTER VOLUME   ");
    r.press(Key::value);
    r.turn(-500);
    CHECK(r.lines()[1] == "LEVEL       =  0");
    r.turn(500);
    CHECK(r.lines()[1] == "LEVEL       =100");
}

TEST_CASE("every kind of value has its own line") {
    Rig r;
    const auto open = [&r](const char* id) {
        r.panel.open(control(id));
        return r.lines();
    };
    CHECK(open("dd_time") == Lines{"7.DIGITAL DELAY ", "D.TIME   = 251ms"});
    r.set("dd_time", 1000);
    CHECK(r.lines()[1] == "D.TIME   =1000ms");
    CHECK(open("eq_lo") == Lines{"6.EQUALIZER     ", "LO.LEVEL    = -3"});
    r.set("eq_lo", -50);
    CHECK(r.lines()[1] == "LO.LEVEL    =-50");
    CHECK(open("master_volume") == Lines{"MASTER VOLUME   ", "LEVEL       = 19"});
    r.set("df_on", 1);
    CHECK(open("df_cutoff") == Lines{"1.DYNAMIC FILTER", "CUTOFF FREQ = 50"});
    CHECK(open("df_up") == Lines{"1.DYNAMIC FILTER", "UP/DOWN    =  UP"});
    r.press(Key::value);
    r.turn(-1);
    CHECK(r.lines()[1] == "UP/DOWN    =DOWN");
    CHECK(r.get("df_up") == 0.0f);
    r.set("od_on", 1);
    CHECK(open("od_turbo") == Lines{"3.OVER DRIVE    ", "TURBO       =OFF"});
    r.press(Key::value);
    r.turn(1);
    CHECK(r.lines()[1] == "TURBO       = ON");

    // Fast is for D.TIME alone.
    open("dd_time");
    r.press(Key::value);
    r.turn(-3, true);
    CHECK(r.get("dd_time") == 970.0f);
    r.turn(-3);
    CHECK(r.get("dd_time") == 967.0f);
    open("dd_level");
    r.press(Key::value);
    r.turn(-3, true);
    CHECK(r.get("dd_level") == 71.0f);

    r.rack.setPedal(0);
    r.turn(0);
    r.press(Key::value);
    r.turn(500);
    r.turn(-1);
    CHECK(r.lines() == Lines{"EV-5 PARAMETER  ", "OFF             "});
    r.rack.setPedal(2);
    CHECK(r.lines()[1] == "FILT CUTOFF FREQ");
    r.rack.setPedal(27);
    CHECK(r.lines()[1] == "MASTER VOLUME   ");
}

TEST_CASE("1 to 8 switch effects on the EFFECT ON/OFF page") {
    Rig r;
    r.press({Key::edit, Key::value, Key::n1, Key::n2});
    CHECK(r.lines() == Lines{"EFFECT ON/OFF   ", "1 * * * * 6 7 8 "});
    CHECK(r.get("df_on") == 1.0f);
    CHECK(r.get("cs_on") == 0.0f);
    CHECK(r.rack.slot() == 0);
    r.press(Key::escape);  // both back
    CHECK(r.lines()[1] == "* 2 * * * 6 7 8 ");
    r.press({Key::value, Key::n2, Key::value});
    r.turn(1);
    CHECK(r.lines()[0] == "6.EQUALIZER     ");  // the compressor's pages are gone

    r.turn(1);
    r.press(Key::value);
    r.set("eq_on", 0);  // from outside, in the middle of a value
    r.wait(1);
    CHECK(r.lines()[0] == "EFFECT ON/OFF   ");
    CHECK(r.points() == std::pair{true, false});
}

TEST_CASE("EV-5 PARAMETER offers what is on") {
    Rig r;
    r.press(Key::edit);
    r.turn(500);
    r.turn(-1);
    r.press(Key::value);
    std::vector<int> offered{r.rack.current().pedal};
    for (int i = 0; i < 40; ++i) {
        r.turn(1);
        CHECK(r.lines()[1].substr(0, pedalName(r.rack.current().pedal).size()) == pedalName(r.rack.current().pedal));
        if (r.rack.current().pedal != offered.back())
            offered.push_back(r.rack.current().pedal);
    }
    CHECK(offered == std::vector<int>{0, 5, 6, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27});
    r.turn(-1);
    CHECK(r.rack.current().pedal == 26);
    r.press(Key::escape);
    CHECK(r.rack.current().pedal == 0);
    r.rack.setPedal(12);  // of an effect that is off
    r.press(Key::value);
    r.turn(-1);
    CHECK(r.rack.current().pedal == 6);
}

TEST_CASE("GROUP, BANK and 1 to 8 choose a patch") {
    Rig r;
    r.press(Key::n6);
    CHECK(r.place() == "A-1-6");
    CHECK(r.rack.slot() == 5);
    CHECK(r.rack.current() == factoryPatches()[5]);
    r.press(Key::group);
    CHECK(r.place() == "B-1-6");
    r.press(Key::bank);
    CHECK(r.place() == "B-1-6");
    CHECK(r.panel.view().bankFlashes);
    r.press(Key::n3);
    CHECK(r.place() == "B-3-6");
    CHECK_FALSE(r.panel.view().bankFlashes);
    CHECK(r.rack.current() == factoryPatches()[64 + 21]);
    for (const auto cancel : {Key::bank, Key::escape}) {
        r.press({Key::bank, cancel});
        CHECK(r.place() == "B-3-6");
        CHECK_FALSE(r.panel.view().bankFlashes);
    }
    r.press({Key::bank, Key::group});
    CHECK(r.place() == "A-3-6");
    CHECK_FALSE(r.panel.view().bankFlashes);
    const auto before = r.panel.view();
    for (const auto nothing : {Key::write, Key::value, Key::escape}) {
        r.press(nothing);
        CHECK(r.panel.view() == before);
    }
    r.turn(3);
    CHECK(r.panel.view() == before);
}

TEST_CASE("ESCAPE and another patch both drop edits") {
    Rig r;
    const auto edit = [&r] {
        r.press(Key::edit);
        r.turn(1);
        r.press(Key::value);
        r.turn(-30);
        r.press(Key::value);
        REQUIRE(r.get("cs_attack") == 70.0f);
    };
    edit();
    r.press(Key::escape);
    CHECK(r.lines() == kTuneUp);
    CHECK(r.points() == std::pair{false, false});
    CHECK(r.rack.current() == factoryPatches()[0]);
    edit();
    r.press({Key::edit, Key::copy, Key::midi});  // nothing
    CHECK(r.lines()[1] == "ATTACK      = 70");
    r.press({Key::bank, Key::escape});  // only the bank
    CHECK(r.lines()[1] == "ATTACK      = 70");
    r.press(Key::n1);
    CHECK(r.lines() == kTuneUp);
    CHECK(r.rack.current() == factoryPatches()[0]);
    edit();
    r.press(Key::group);
    CHECK(r.points() == std::pair{false, false});
    CHECK(r.rack.current() == factoryPatches()[64]);
}

TEST_CASE("in Value the other buttons do nothing") {
    Rig r;
    r.press(Key::edit);
    r.turn(1);
    r.press(Key::value);
    r.turn(-10);
    const auto before = r.panel.view();
    for (const auto key : {Key::group, Key::bank, Key::copy, Key::midi, Key::n1, Key::n8}) {
        r.press(key);
        CHECK(r.panel.view() == before);
        CHECK(r.rack.slot() == 0);
    }
}

TEST_CASE("a store that fails says so and keeps your edits") {
    Rig r;
    REQUIRE(PatchBank::file().createDirectory().wasOk());
    r.press(Key::edit);
    r.turn(1);
    r.press(Key::value);
    r.turn(-30);
    r.press(Key::write);
    CHECK(r.lines() == Lines{"NOT SAVED!      ", "CAN'T WRITE FILE"});
    r.wait(89);
    CHECK(r.lines()[0] == "NOT SAVED!      ");
    r.wait(1);
    CHECK(r.lines() == Lines{"2.COMPRESSOR    ", "ATTACK      = 70"});
    CHECK(r.points() == std::pair{true, false});
    REQUIRE(PatchBank::file().deleteRecursively());
    r.press(Key::write);
    CHECK(r.lines()[0] == "WRITING....     ");
    CHECK(PatchBank().read(0).values[4] == 70.0f);
}

TEST_CASE("a damaged patch file is told once") {
    REQUIRE(PatchBank::file().replaceWithText("Dear diary"));
    Rig r;
    CHECK(r.lines() == Lines{"PATCH FILE BAD  ", "FACTORY PATCHES "});
    r.wait(90);
    CHECK(r.lines() == kTuneUp);
    Rig impatient;
    impatient.press(Key::edit);  // ends the message, and does its work
    CHECK(impatient.lines()[0] == "EFFECT ON/OFF   ");
}

TEST_CASE("a patch chosen by pedal or by the host closes Edit") {
    Rig r;
    for (const bool pedal : {true, false}) {
        INFO(pedal);
        r.press(Key::edit);
        r.turn(1);
        r.press(Key::value);
        pedal ? r.send(juce::MidiMessage::programChange(1, 9)) : r.rack.setCurrentProgram(10);
        r.wait(1);
        CHECK(r.points() == std::pair{false, false});
        CHECK(r.place() == (pedal ? "A-2-2" : "A-2-3"));
        CHECK(r.lines()[0].substr(0, 5) == factoryPatches()[pedal ? 9 : 10].name.substr(0, 5));
    }
    // A key that comes before the next tick must not work on the old page.
    r.press(Key::edit);
    r.rack.setCurrentProgram(0);
    r.press(Key::write);
    CHECK(r.rack.patches().written() == 0);
    CHECK(r.lines() == kTuneUp);
}

TEST_CASE("the drawer opens a control's page") {
    Rig r;
    r.panel.open(4);
    CHECK(r.lines()[1] == "ATTACK      =100");
    CHECK(r.points() == std::pair{true, false});
    r.panel.open(0);  // its effect is off
    CHECK(r.lines()[0] == "EFFECT ON/OFF   ");
    r.panel.open(26);
    CHECK(r.lines()[0] == "MASTER VOLUME   ");
    r.panel.openEffects();
    CHECK(r.lines()[0] == "EFFECT ON/OFF   ");
    CHECK(r.points() == std::pair{true, false});
}

TEST_CASE("with POWER off the display is dark and the buttons do nothing") {
    Rig r;
    r.press(Key::edit);
    r.set("power", 0);
    const auto view = r.panel.view();
    CHECK(view.lines == Lines{std::string(16, ' '), std::string(16, ' ')});
    CHECK((view.group == ' ' && view.bank == 0 && view.number == 0 && !view.firstPoint && !view.secondPoint));
    r.press({Key::n5, Key::value});
    r.turn(5);
    CHECK(r.rack.slot() == 0);
    r.set("power", 1);
    CHECK(r.lines()[0] == "EFFECT ON/OFF   ");
    CHECK(r.points() == std::pair{true, false});
}

TEST_CASE("the display says when the mute pedal is down") {
    Rig r;
    r.send(juce::MidiMessage::controllerEvent(1, 80, 127));
    CHECK(r.lines() == Lines{"Tune Up?        ", "     MUTED      "});
    r.press(Key::edit);
    CHECK(r.lines()[1] == "* 2 * * * 6 7 8 ");
    r.press(Key::escape);
    CHECK(r.lines()[1] == "* 2 * * * 6 7 8 ");
}

TEST_CASE("the dial and the buttons tell the host, so that it can record them") {
    struct Gestures : juce::AudioProcessorParameter::Listener {
        int began = 0, ended = 0;
        void parameterValueChanged(int, float) override {}
        void parameterGestureChanged(int, bool starting) override { ++(starting ? began : ended); }
    } gestures;
    Rig r;
    r.press(Key::edit);
    r.turn(1);
    r.press(Key::value);
    auto* attack = r.rack.params.getParameter("cs_attack");
    attack->addListener(&gestures);
    r.turn(-1);
    attack->removeListener(&gestures);
    CHECK(gestures.began == 1);
    CHECK(gestures.ended == 1);
}

TEST_CASE("COPY stores a patch in another place") {
    Rig r;
    r.press(Key::copy);
    CHECK(r.lines() == Lines{"DESTINATION     ", "GP-A BK-1 NB-1  "});
    CHECK(r.points() == std::pair{true, false});
    r.press({Key::group, Key::bank});
    CHECK(r.panel.view().bankFlashes);
    r.press({Key::n4, Key::n2});
    CHECK_FALSE(r.panel.view().bankFlashes);
    CHECK(r.lines()[1] == "GP-B BK-4 NB-2  ");
    CHECK(r.place() == "B-4-2");
    CHECK(r.rack.slot() == 0);  // nothing loads
    CHECK(r.rack.patches().written() == 0);
    r.press(Key::write);
    CHECK(r.lines()[0] == "COPYING....     ");
    r.wait(20);
    CHECK(r.lines() == kTuneUp);
    CHECK(r.place() == "A-1-1");
    CHECK(r.points() == std::pair{false, false});
    CHECK(r.rack.patches().read(64 + 25) == factoryPatches()[0]);
    CHECK(r.rack.patches().written() == 1);
    CHECK(r.rack.slot() == 0);
}

TEST_CASE("leaving COPY changes nothing") {
    Rig r;
    for (const auto leave : {Key::escape, Key::copy}) {
        r.press({Key::copy, Key::n5, leave});
        CHECK(r.lines() == kTuneUp);
        CHECK(r.place() == "A-1-1");
        CHECK(r.rack.slot() == 0);
    }
    r.press({Key::copy, Key::bank, Key::escape});  // only the bank
    CHECK(r.lines()[0] == "DESTINATION     ");
    r.press({Key::edit, Key::value, Key::midi});  // nothing
    r.turn(3);
    CHECK(r.lines() == Lines{"DESTINATION     ", "GP-A BK-1 NB-1  "});
    r.send(juce::MidiMessage::programChange(1, 9));  // a pedal plays, it chooses no destination
    r.wait(1);
    CHECK(r.points() == std::pair{false, false});
    CHECK(r.place() == "A-2-2");
    CHECK(r.rack.patches().written() == 0);
}

TEST_CASE("a copy that fails goes back to choosing a place") {
    Rig r;
    REQUIRE(PatchBank::file().createDirectory().wasOk());
    r.press({Key::copy, Key::n5, Key::write});
    CHECK(r.lines() == Lines{"NOT SAVED!      ", "CAN'T WRITE FILE"});
    r.wait(90);
    CHECK(r.lines() == Lines{"DESTINATION     ", "GP-A BK-1 NB-5  "});
}

TEST_CASE("NAME EDIT writes any of the 96 letters") {
    Rig r;
    r.press(Key::edit);
    r.turn(500);
    CHECK(r.panel.view().flashLength == 0);
    r.press(Key::value);
    CHECK(r.lines() == Lines{"NAME EDIT       ", "Tune Up?        "});
    CHECK((r.panel.view().flashFrom == 0 && r.panel.view().flashLength == 1));
    const std::string wanted = "A&<\"\x5c\x7e\x7f >';09zZ!";
    REQUIRE(wanted.size() == 16);
    for (size_t i = 0; i < wanted.size(); ++i) {
        CHECK(r.panel.view().flashFrom == static_cast<int>(i));
        r.turn(wanted[i] - r.lines()[1][i]);
        CHECK(r.lines()[1][i] == wanted[i]);
        r.press(Key::n8);  // stops at the last
    }
    CHECK(r.panel.view().flashFrom == 15);
    CHECK(r.lines()[1] == wanted);
    r.press(Key::write);
    r.wait(20);
    CHECK(r.lines()[0] == wanted);
    r.press({Key::n2, Key::n1});
    CHECK(r.lines()[0] == wanted);
    CHECK(PatchBank().read(0).name == wanted);
}

TEST_CASE("the dial and the cursor stop at the ends of a name") {
    Rig r;
    r.press(Key::edit);
    r.turn(500);
    r.press({Key::value, Key::n7});
    CHECK(r.panel.view().flashFrom == 0);
    r.turn(-500);
    CHECK(r.lines()[1] == " une Up?        ");
    r.turn(500);
    CHECK(r.lines()[1] == "\x7fune Up?        ");
    r.press({Key::n8, Key::n8, Key::n7, Key::n1, Key::n6});
    CHECK(r.panel.view().flashFrom == 1);
    r.press(Key::escape);
    CHECK(r.lines()[1] == "Tune Up?        ");
    CHECK(r.panel.view().flashLength == 0);
    // Past the end of the name, the letters between are spaces.
    r.press(Key::value);
    for (int i = 0; i < 15; ++i)
        r.press(Key::n8);
    r.turn('x' - ' ');
    r.press(Key::value);
    CHECK(r.lines()[1] == "Tune Up?       x");
    r.press(Key::value);
    CHECK(r.panel.view().flashFrom == 0);  // starts at the first again
}

TEST_CASE("a name of spaces shows as an empty line") {
    Rig r;
    r.press(Key::edit);
    r.turn(500);
    r.press(Key::value);
    for (int i = 0; i < 16; ++i) {
        r.turn(-500);
        r.press(Key::n8);
    }
    r.press(Key::write);
    r.wait(20);
    CHECK(r.lines() == Lines{std::string(16, ' '), "* 2 * * * 6 7 8 "});
    CHECK(PatchBank().read(0).name.empty());
}

TEST_CASE("the MIDI pages set channel and OMNI") {
    Rig r;
    r.press(Key::midi);
    CHECK(r.lines() == Lines{"MIDI CHANNEL    ", "CHANNEL     =  1"});
    CHECK(r.points() == std::pair{true, false});
    r.turn(-1);
    CHECK(r.lines()[0] == "MIDI CHANNEL    ");
    r.press(Key::value);
    r.turn(-5);
    CHECK(r.rack.midi().channel == 1);
    r.turn(6);
    CHECK(r.lines()[1] == "CHANNEL     =  7");
    CHECK(r.rack.midi().channel == 7);
    r.press(Key::escape);
    CHECK(r.rack.midi().channel == 1);
    CHECK(r.points() == std::pair{true, false});
    r.press(Key::value);
    r.turn(500);
    r.press(Key::midi);  // keeps
    CHECK(r.points() == std::pair{true, false});
    CHECK(r.lines()[1] == "CHANNEL     = 16");
    r.turn(1);
    CHECK(r.lines() == Lines{"OMNI ON/OFF     ", "OMNI        = ON"});
    r.press(Key::value);
    r.turn(-1);
    CHECK(r.lines()[1] == "OMNI        =OFF");
    r.press(Key::value);
    CHECK(r.rack.midi() == RackProcessor::Midi{16, false, 16, 80});
    r.turn(1);
    CHECK(r.lines() == Lines{"EXPRESSION PEDAL", "CONTROLLER  = 16"});
    r.turn(5);
    CHECK(r.lines() == Lines{"MUTE PEDAL      ", "CONTROLLER  = 80"});
    r.press({Key::group, Key::bank, Key::write, Key::edit, Key::copy, Key::n4});  // nothing
    CHECK(r.lines()[0] == "MUTE PEDAL      ");
    CHECK(r.rack.slot() == 0);
    for (const auto leave : {Key::midi, Key::escape}) {
        r.press(leave);
        CHECK(r.lines() == kTuneUp);
        CHECK(r.points() == std::pair{false, false});
        r.press(Key::midi);
        CHECK(r.lines()[0] == "MIDI CHANNEL    ");
    }
    CHECK(r.rack.midi() == RackProcessor::Midi{16, false, 16, 80});
}

TEST_CASE("moving a pedal assigns it") {
    Rig r;
    const auto move = [&r](int number) {
        r.send(juce::MidiMessage::controllerEvent(1, number, 5));
        r.wait(1);
    };
    r.press(Key::midi);
    r.turn(2);
    move(7);  // before VALUE
    r.press(Key::value);
    r.wait(1);
    CHECK(r.lines() == Lines{"EXPRESSION PEDAL", "CONTROLLER  = 16"});
    move(80);  // the mute pedal's
    CHECK(r.rack.midi().expression == 16);
    move(11);
    CHECK(r.lines()[1] == "CONTROLLER  = 11");
    CHECK(r.rack.midi().expression == 11);
    r.press(Key::escape);
    CHECK(r.rack.midi().expression == 16);
    r.press(Key::value);
    move(79);
    r.turn(1);
    CHECK(r.rack.midi().expression == 81);  // 80 is taken
    r.turn(-1);
    CHECK(r.rack.midi().expression == 79);
    r.turn(500);
    CHECK(r.rack.midi().expression == 119);
    r.turn(-500);
    CHECK(r.rack.midi().expression == 0);
    r.press(Key::value);
    r.turn(1);
    r.press(Key::value);
    r.turn(-500);
    CHECK(r.lines() == Lines{"MUTE PEDAL      ", "CONTROLLER  =  1"});  // 0 is taken
    move(64);
    r.press(Key::value);
    move(65);  // after VALUE
    CHECK(r.rack.midi() == RackProcessor::Midi{1, true, 0, 64});
}

TEST_CASE("in Value, what the dial changes flashes") {
    Rig r;
    const auto flashing = [&r] {
        const auto view = r.panel.view();
        return view.lines[1].substr(static_cast<size_t>(view.flashFrom), static_cast<size_t>(view.flashLength));
    };
    r.panel.open(control("cs_attack"));
    CHECK(flashing().empty());
    r.press(Key::value);
    CHECK(flashing() == "100");
    r.panel.open(control("dd_time"));
    r.press(Key::value);
    CHECK(flashing() == " 251ms");
    r.press(Key::value);
    r.turn(500);
    r.turn(-1);
    r.press(Key::value);
    CHECK(flashing() == "OFF             ");
    r.panel.openEffects();
    r.press(Key::value);
    CHECK(flashing().empty());  // 1 to 8 change it, not the dial
    r.press({Key::value, Key::escape, Key::midi, Key::value});
    CHECK(flashing() == "  1");
}

TEST_CASE("ESCAPE goes back to the song's own sound, not to the patch in its place") {
    Rig r;
    r.rack.loadPatch(9);
    r.set("cs_attack", 33);
    r.set("dd_time", 777);
    r.rack.rename("Mine");
    r.rack.setPedal(3);
    const auto mine = r.rack.current();
    const bool old = GENERATE(false, true);  // from before there were patches
    CAPTURE(old);
    auto song = r.rack.params.copyState();
    if (!old)
        song.setProperty("slot", 9, nullptr).setProperty("name", "Mine", nullptr).setProperty("pedal", 3, nullptr);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*song.createXml(), saved);
    r.rack.loadPatch(20);
    r.rack.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    const auto opened = r.rack.current();
    REQUIRE(opened.values == mine.values);

    r.press({Key::edit, Key::escape});
    CHECK(r.rack.current() == opened);
    r.panel.open(control("master_volume"));
    r.set("master_volume", 3);
    r.rack.rename("Other");
    r.press(Key::escape);
    CHECK(r.rack.current() == opened);
    CHECK(r.rack.slot() == (old ? 0 : 9));

    // From the next WRITE on, it goes back to what was stored. A copy elsewhere does not count.
    r.press(Key::edit);
    r.set("dd_time", 100);
    r.press(Key::write);
    const auto stored = r.rack.current();
    r.set("dd_time", 200);
    r.press({Key::copy, Key::n8, Key::write});
    r.press({Key::edit, Key::escape});
    CHECK(r.rack.current() == stored);
}

TEST_CASE("any keys in any order do no harm") {
    Rig r;
    std::mt19937 random(8);
    const auto below = [&random](int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };
    for (int i = 0; i < 20000; ++i) {
        switch (const int what = below(24)) {
            case 16: case 17: case 18: r.turn(below(41) - 20, below(2) == 0); break;
            case 19: r.wait(below(40)); break;
            case 20: r.panel.open(below(27)); break;
            case 21: r.panel.openEffects(); break;
            case 22: if (below(20) == 0) r.rack.setCurrentProgram(below(128)); break;
            case 23: if (below(20) == 0) r.set(kEffects[static_cast<size_t>(below(8))].on, static_cast<float>(below(2))); break;
            default: r.press(static_cast<Key>(what)); break;
        }
        const auto view = r.panel.view();
        const auto patch = r.rack.current();
        bool fine = view.lines[0].size() == 16 && view.lines[1].size() == 16 && (view.group == 'A' || view.group == 'B') &&
                    view.bank >= 1 && view.bank <= 8 && view.number >= 1 && view.number <= 8 && patch.pedal >= 0 &&
                    patch.pedal <= 27 && view.flashFrom >= 0 && view.flashLength >= 0 && view.flashFrom + view.flashLength <= 16;
        for (size_t c = 0; c < kControls.size(); ++c)
            fine = fine && patch.values[c] >= kControls[c].least && patch.values[c] <= kControls[c].most;
        for (const auto& line : view.lines)
            for (const char letter : line)
                fine = fine && static_cast<unsigned char>(letter) >= 32 && static_cast<unsigned char>(letter) < 128;
        INFO("step " << i << " " << view.lines[0] << "/" << view.lines[1]);
        REQUIRE(fine);
    }
}
