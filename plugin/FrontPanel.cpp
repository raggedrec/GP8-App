#include "plugin/FrontPanel.h"

#include <string_view>

namespace {

constexpr size_t kWidth = 16;
constexpr int kVolumePage = 27, kPedalPage = 28, kNamePage = 29;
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
    messageTicks = std::max(0, messageTicks - 1);
}

void FrontPanel::load(int slot) {
    rack.loadPatch(slot);
    settle();
}

void FrontPanel::store() {
    if (const auto result = rack.writePatch(rack.slot()); result.failed()) {
        say("NOT SAVED!", result.getErrorMessage().toStdString(), kFailedTicks);
        return;
    }
    mode = Mode::play;
    say("WRITING....", "", kStoredTicks);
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
    const int slot = rack.slot();
    switch (key) {
        case Key::edit:
            if (mode == Mode::play) {
                mode = Mode::edit;
                page = 0;
            }
            break;
        case Key::value:
            if (mode == Mode::edit) {
                before = rack.current();
                inValue = true;
            }
            break;
        case Key::write:
            if (mode == Mode::edit)
                store();
            break;
        case Key::escape:
            if (mode == Mode::edit && !bankWaited)
                load(slot);
            break;
        case Key::group: load(slot ^ 64); break;
        case Key::bank: bankWaits = !bankWaited; break;
        case Key::midi:
        case Key::copy: break;
        default: {  // 1 to 8
            const int number = static_cast<int>(key) - static_cast<int>(Key::n1);
            load(bankWaited ? (slot & ~0x38) | number << 3 : (slot & ~0x07) | number);
        }
    }
}

void FrontPanel::pressInValue(Key key) {
    switch (key) {
        case Key::edit:
        case Key::value: inValue = false; break;
        case Key::escape:
            putBack();
            inValue = false;
            break;
        case Key::write:
            inValue = false;
            store();
            break;
        default:
            if (const int number = static_cast<int>(key) - static_cast<int>(Key::n1); page == 0 && number >= 0) {
                const auto effect = static_cast<size_t>(number);
                rack.moveSetting(kEffects[effect].on, rack.current().on[effect] ? 0.0f : 1.0f);
            }
    }
}

// What the page changes goes back to what it was when VALUE was pressed.
void FrontPanel::putBack() {
    if (page == 0) {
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
    if (mode == Mode::play)
        return;
    const int way = steps < 0 ? -1 : 1, end = steps < 0 ? 0 : kNamePage;
    for (int left = std::abs(steps); left > 0 && page != end; --left)
        do
            page += way;
        while (!pageExists(page));
}

void FrontPanel::turnValue(int steps, bool fast) {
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
    }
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
    const int slot = rack.slot();
    view.group = slot < 64 ? 'A' : 'B';
    view.bank = slot / 8 % 8 + 1;
    view.number = slot % 8 + 1;
    view.firstPoint = mode == Mode::edit;
    view.secondPoint = inValue;
    view.bankFlashes = bankWaits;
    if (messageTicks > 0) {
        view.lines = message;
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
    return view;
}
