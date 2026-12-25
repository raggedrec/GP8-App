// What the buttons and the dial of the rack do, and what its display says. Nothing here draws. On the message thread.
#pragma once

#include "plugin/PluginProcessor.h"

class FrontPanel {
public:
    enum class Key { edit, value, midi, group, write, escape, copy, bank, n1, n2, n3, n4, n5, n6, n7, n8 };

    explicit FrontPanel(RackProcessor& processor);
    void press(Key key);
    void turn(int steps, bool fast = false);  // to the right is more. Fast moves D.TIME by 10 ms a step
    void open(int control);                   // someone touched control 0 to 26 elsewhere: Edit, on its page
    void openEffects();                       // or an effect's switch: Edit, on EFFECT ON/OFF
    void tick();                              // 30 times a second

    struct View {
        std::array<std::string, 2> lines;  // 16 characters each
        char group = ' ';                  // 'A' or 'B'
        int bank = 0, number = 0;          // 1 to 8
        bool firstPoint = false, secondPoint = false, bankFlashes = false;
        int flashFrom = 0, flashLength = 0;  // the part of the bottom line that flashes
        bool operator==(const View&) const = default;
    };
    View view() const;  // with POWER off: spaces, and no digits

private:
    enum class Mode { play, edit, copy, midi };

    bool powered() const;
    bool pageExists(int wanted) const;
    void settle();  // to what has happened outside the panel since last time
    void load(int slot);
    void store(int slot, const std::string& saying);
    void pressInValue(Key key);
    void putBack();
    void turnValue(int steps, bool fast);
    void turnMidi(int steps);
    void assign(int controller);
    void say(const std::string& top, const std::string& bottom, int ticks);

    RackProcessor& rack;
    Mode mode = Mode::play;
    // In Edit: 0 is EFFECT ON/OFF, then the 27 controls, EV-5 PARAMETER and NAME EDIT. In MIDI: the channel, OMNI, and the
    // numbers of the expression and the mute pedal.
    int page = 0;
    bool inValue = false;
    bool bankWaits = false;  // BANK was pressed, and 1 to 8 choose a bank
    Patch before;            // as it was when VALUE was pressed
    RackProcessor::Midi midiBefore;
    int cursor = 0;          // the letter that NAME EDIT changes
    int destination = 0;     // the slot that COPY stores in
    int seenLoads;
    std::array<std::string, 2> message;
    int messageTicks = 0;    // how much longer the message stays. The panel already is where it goes on after that
};
