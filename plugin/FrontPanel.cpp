#include "plugin/FrontPanel.h"

#include <string_view>

namespace {

constexpr size_t kWidth = 16;
constexpr int kVolumePage = 27, kPedalPage = 28, kNamePage = 29;
constexpr int kChannelPage = 0, kOmniPage = 1, kExpressionPage = 2, kMutePage = 3;
constexpr int kStoredTicks = 20, kFailedTicks = 90;

std::string padded(std::string text) {
    text.resize(kWidth, ' ');
    return text;
}

// "ATTACK      = 50"
std::string valueLine(std::string label, const std::string& value, size_t field = 3) {
    label.resize(kWidth - 1 - field, ' ');
    return label + '=' + std::string(field - value.size(), ' ') + value;
}

const char* titleOf(const Control& control) {
    return control.effect == 8 ? "MASTER VOLUME" : kEffects[static_cast<size_t>(control.effect)].title;
}

std::string controlLine(const Control& control, float value) {
    const std::string_view id = control.id;
    if (id == "df_up")
        return valueLine(control.label, value > 0.5f ? "UP" : "DOWN", 4);
    if (id == "od_turbo")
        return valueLine(control.label, value > 0.5f ? "ON" : "OFF");
    const auto number = std::to_string(juce::roundToInt(value));
    return id == "dd_time" ? valueLine(control.label, number + "ms", 6) : valueLine(control.label, number);
}

// "* 2 * * * 6 7 8 "
std::string effectsLine(const std::array<bool, 8>& on) {
    std::string line;
    for (size_t i = 0; i < on.size(); ++i)
        line += {on[i] ? static_cast<char>('1' + i) : '*', ' '};
    return line;
}

// 0 to 7 for 1 to 8, and less for the other keys.
int numberOn(FrontPanel::Key key) { return static_cast<int>(key) - static_cast<int>(FrontPanel::Key::n1); }

// Where GROUP and 1 to 8 lead from a slot.
int slotAfter(FrontPanel::Key key, int slot, bool bankWaited) {
    if (key == FrontPanel::Key::group)
        return slot ^ 64;
    return bankWaited ? (slot & ~0x38) | numberOn(key) << 3 : (slot & ~0x07) | numberOn(key);
}

// What comes after "=", or the whole line.
void flashValue(FrontPanel::View& view) {
    view.flashFrom = static_cast<int>(view.lines[1].find('=') + 1);
    view.flashLength = static_cast<int>(kWidth) - view.flashFrom;
}

const Control& controlOn(int page) { return kControls[static_cast<size_t>(page - 1)]; }

}  // namespace

FrontPanel::FrontPanel(RackProcessor& processor) : rack(processor), seenLoads(processor.loads()) {
    if (rack.patches().damaged())
        say("PATCH FILE BAD", "FACTORY PATCHES", kFailedTicks);
}

bool FrontPanel::powered() const { return rack.params.getRawParameterValue("power")->load() > 0.5f; }

bool FrontPanel::pageExists(int wanted) const {
    return wanted < 1 || wanted >= kVolumePage || rack.current().on[static_cast<size_t>(controlOn(wanted).effect)];
}

void FrontPanel::say(const std::string& top, const std::string& bottom, int ticks) {
    message = {padded(top), padded(bottom)};
    messageTicks = ticks;
}

void FrontPanel::settle() {
    if (std::exchange(seenLoads, rack.loads()) != rack.loads()) {
        mode = Mode::play;
        inValue = bankWaits = false;
        messageTicks = 0;
    }
    if (mode == Mode::edit && !pageExists(page)) {
        page = 0;
        inValue = false;
    }
}

void FrontPanel::tick() {
    settle();
    if (mode == Mode::midi && inValue && page >= kExpressionPage)
        if (const int moved = rack.takeController(); moved >= 0)
            assign(moved);
    messageTicks = std::max(0, messageTicks - 1);
}

void FrontPanel::load(int slot) {
    rack.loadPatch(slot);
    settle();
}

void FrontPanel::store(int slot, const std::string& saying) {
    if (const auto result = rack.writePatch(slot); result.failed()) {
        say("NOT SAVED!", result.getErrorMessage().toStdString(), kFailedTicks);
        return;
    }
    mode = Mode::play;
    say(saying, "", kStoredTicks);
}

void FrontPanel::press(Key key) {
    settle();
    if (!powered())
        return;
    messageTicks = 0;
    if (inValue) {
        pressInValue(key);
        return;
    }
    const bool bankWaited = std::exchange(bankWaits, false);
    const bool playing = mode == Mode::play, editing = mode == Mode::edit, copying = mode == Mode::copy;
    switch (key) {
        case Key::edit:
            if (playing) {
                mode = Mode::edit;
                page = 0;
            }
            break;
        case Key::copy:
            if (playing)
                destination = rack.slot();
            if (playing || copying)
                mode = playing ? Mode::copy : Mode::play;
            break;
        case Key::midi:
            if (playing)
                page = 0;
            if (playing || mode == Mode::midi)
                mode = playing ? Mode::midi : Mode::play;
            break;
        case Key::value:
            if (playing || copying)
                break;
            before = rack.current();
            midiBefore = rack.midi();
            cursor = 0;
            rack.takeController();  // what moved until now does not count
            inValue = true;
            break;
        case Key::write:
            if (editing)
                store(rack.slot(), "WRITING....");
            else if (copying)
                store(destination, "COPYING....");
            break;
        case Key::escape:
            if (bankWaited)
                break;
            if (editing) {
                rack.dropEdits();
                settle();
            }
            mode = Mode::play;
            break;
        case Key::bank: bankWaits = !bankWaited && mode != Mode::midi; break;
        default:  // GROUP and 1 to 8
            if (copying)
                destination = slotAfter(key, destination, bankWaited);
            else if (mode != Mode::midi)
                load(slotAfter(key, rack.slot(), bankWaited));
    }
}

void FrontPanel::pressInValue(Key key) {
    const bool editing = mode == Mode::edit;
    const int number = numberOn(key);
    if (key == Key::escape)
        putBack();
    if (key == Key::escape || key == Key::value || key == (editing ? Key::edit : Key::midi)) {
        inValue = false;
    } else if (editing && key == Key::write) {
        inValue = false;
        store(rack.slot(), "WRITING....");
    } else if (editing && page == 0 && number >= 0) {
        const auto effect = static_cast<size_t>(number);
        rack.moveSetting(kEffects[effect].on, rack.current().on[effect] ? 0.0f : 1.0f);
    } else if (editing && page == kNamePage && (key == Key::n7 || key == Key::n8)) {
        cursor = juce::jlimit(0, static_cast<int>(kWidth) - 1, cursor + (key == Key::n7 ? -1 : 1));
    }
}

// What the page changes goes back to what it was when VALUE was pressed.
void FrontPanel::putBack() {
    if (mode == Mode::midi) {
        rack.setMidi(midiBefore);
    } else if (page == 0) {
        const auto now = rack.current();
        for (size_t i = 0; i < now.on.size(); ++i)
            if (now.on[i] != before.on[i])
                rack.moveSetting(kEffects[i].on, before.on[i] ? 1.0f : 0.0f);
    } else if (page == kPedalPage) {
        rack.setPedal(before.pedal);
    } else if (page == kNamePage) {
        rack.rename(before.name);
    } else {
        rack.moveSetting(controlOn(page).id, before.values[static_cast<size_t>(page - 1)]);
    }
}

void FrontPanel::turn(int steps, bool fast) {
    settle();
    if (!powered())
        return;
    messageTicks = 0;
    bankWaits = false;
    if (inValue) {
        turnValue(steps, fast);
        return;
    }
    if (mode == Mode::midi)
        page = juce::jlimit(0, kMutePage, page + steps);
    if (mode != Mode::edit)
        return;
    const int way = steps < 0 ? -1 : 1, end = steps < 0 ? 0 : kNamePage;
    for (int left = std::abs(steps); left > 0 && page != end; --left)
        do
            page += way;
        while (!pageExists(page));
}

void FrontPanel::turnValue(int steps, bool fast) {
    if (mode == Mode::midi) {
        turnMidi(steps);
        return;
    }
    const auto now = rack.current();
    if (page == kPedalPage) {
        // OFF, the controls of the effects that are on, and MASTER VOLUME.
        const int way = steps < 0 ? -1 : 1, end = steps < 0 ? 0 : kVolumePage;
        int pedal = now.pedal;
        for (int left = std::abs(steps); left > 0 && pedal != end; --left)
            do
                pedal += way;
            while (!pageExists(pedal));
        rack.setPedal(pedal);
    } else if (page >= 1 && page <= kVolumePage) {
        const auto& control = controlOn(page);
        const int step = fast && std::string_view(control.id) == "dd_time" ? 10 : 1;
        const float was = now.values[static_cast<size_t>(page - 1)];
        const float wanted = juce::jlimit(control.least, control.most, was + static_cast<float>(steps * step));
        if (wanted != was)
            rack.moveSetting(control.id, wanted);
    } else if (page == kNamePage) {
        auto name = padded(now.name);
        auto& letter = name[static_cast<size_t>(cursor)];
        letter = static_cast<char>(juce::jlimit(32, 127, letter + steps));
        rack.rename(name);
    }
}

void FrontPanel::turnMidi(int steps) {
    auto midi = rack.midi();
    if (page == kChannelPage)
        midi.channel = juce::jlimit(1, 16, midi.channel + steps);
    if (page == kOmniPage && steps != 0)
        midi.omni = steps > 0;
    rack.setMidi(midi);
    if (page < kExpressionPage)
        return;
    const int now = page == kExpressionPage ? midi.expression : midi.mute;
    const int taken = page == kExpressionPage ? midi.mute : midi.expression;
    const int last = RackProcessor::kControllers - 1, way = steps < 0 ? -1 : 1;
    int wanted = juce::jlimit(0, last, now + steps);
    if (wanted == taken)  // over it, or back if it is at the end
        wanted += juce::isPositiveAndNotGreaterThan(wanted + way, last) ? way : -way;
    assign(wanted);
}

// Each pedal has a number of its own.
void FrontPanel::assign(int controller) {
    auto midi = rack.midi();
    const bool expression = page == kExpressionPage;
    if (controller == (expression ? midi.mute : midi.expression))
        return;
    (expression ? midi.expression : midi.mute) = controller;
    rack.setMidi(midi);
}

void FrontPanel::open(int control) {
    openEffects();
    page = control + 1;
    settle();
}

// Also with POWER off, so that what was changed can still be stored or dropped once it is on.
void FrontPanel::openEffects() {
    settle();
    messageTicks = 0;
    inValue = bankWaits = false;
    mode = Mode::edit;
    page = 0;
}

FrontPanel::View FrontPanel::view() const {
    View view;
    view.lines.fill(padded(""));
    if (!powered())
        return view;
    const int slot = mode == Mode::copy ? destination : rack.slot();
    view.group = slot < 64 ? 'A' : 'B';
    view.bank = slot / 8 % 8 + 1;
    view.number = slot % 8 + 1;
    view.firstPoint = mode != Mode::play;
    view.secondPoint = inValue;
    view.bankFlashes = bankWaits;
    if (messageTicks > 0) {
        view.lines = message;
        return view;
    }
    if (mode == Mode::copy) {
        view.lines = {padded("DESTINATION"), padded(std::string("GP-") + view.group + " BK-" + std::to_string(view.bank) +
                                                    " NB-" + std::to_string(view.number))};
        return view;
    }
    if (mode == Mode::midi) {
        const auto midi = rack.midi();
        if (page == kChannelPage)
            view.lines = {padded("MIDI CHANNEL"), valueLine("CHANNEL", std::to_string(midi.channel))};
        else if (page == kOmniPage)
            view.lines = {padded("OMNI ON/OFF"), valueLine("OMNI", midi.omni ? "ON" : "OFF")};
        else if (page == kExpressionPage)
            view.lines = {"EXPRESSION PEDAL", valueLine("CONTROLLER", std::to_string(midi.expression))};
        else
            view.lines = {padded("MUTE PEDAL"), valueLine("CONTROLLER", std::to_string(midi.mute))};
        if (inValue)
            flashValue(view);
        return view;
    }
    const auto patch = rack.current();
    if (mode == Mode::play)
        view.lines = {padded(patch.name), rack.muted() ? "     MUTED      " : effectsLine(patch.on)};
    else if (page == 0)
        view.lines = {padded("EFFECT ON/OFF"), effectsLine(patch.on)};
    else if (page == kPedalPage)
        view.lines = {padded("EV-5 PARAMETER"), padded(pedalName(patch.pedal))};
    else if (page == kNamePage)
        view.lines = {padded("NAME EDIT"), padded(patch.name)};
    else
        view.lines = {padded(titleOf(controlOn(page))),
                      controlLine(controlOn(page), patch.values[static_cast<size_t>(page - 1)])};
    if (inValue && page == kNamePage) {
        view.flashFrom = cursor;
        view.flashLength = 1;
    } else if (inValue && page > 0) {
        flashValue(view);
    }
    return view;
}
