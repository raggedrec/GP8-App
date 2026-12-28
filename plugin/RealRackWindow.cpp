#include "plugin/RealRackWindow.h"

#include "plugin/Branding.h"

namespace {

constexpr const char* kBefore =
    "Copies the rack's 128 patches to this computer. Nothing on the rack changes. Connect both MIDI cables and set the switch "
    "on its back to MIDI IN.";
constexpr const char* kNoPorts = "This computer sees no MIDI interface. Plug it in and it will show up here.";
constexpr const char* kChoose = "Choose a MIDI port in both lists first.";
constexpr const char* kTaken = "Another program is using that MIDI port. Quit it and try again.";
constexpr const char* kFinding = "Looking for the rack...";
constexpr const char* kListening =
    "The rack does not answer. Check that its MIDI OUT goes to the interface's IN and its MIDI IN to the OUT, and the switch "
    "on its back, then press STOP and START.\n\nOr send the patches by hand: on the rack press MIDI, turn to BULK DUMP, press "
    "VALUE, turn to ALL, press MIDI, then WRITE.";
constexpr const char* kSaved = "All 128 patches are saved.";
constexpr const char* kNotSaved = "The patches came over, but the file could not be saved.";
constexpr const char* kStopped = "Stopped. No backup was saved.";

class ComputersPorts : public RackPorts, private juce::MidiInputCallback {
public:
    explicit ComputersPorts(juce::AudioDeviceManager& manager) : app(manager) {}
    ~ComputersPorts() override { close(); }

    juce::Array<juce::MidiDeviceInfo> from() override { return juce::MidiInput::getAvailableDevices(); }
    juce::Array<juce::MidiDeviceInfo> to() override { return juce::MidiOutput::getAvailableDevices(); }

    bool open(const juce::String& fromPort, const juce::String& toPort,
              std::function<void(const juce::MidiMessage&)> callback) override {
        close();
        heard = std::move(callback);
        out = juce::MidiOutput::openDevice(toPort);
        if (out == nullptr)
            return false;
        // The app may have the port open already, for pedals. On Windows it cannot be opened twice.
        if (app.isMidiInputDeviceEnabled(fromPort)) {
            shared = fromPort;
            app.addMidiInputDeviceCallback(shared, this);
            return true;
        }
        in = juce::MidiInput::openDevice(fromPort, this);
        if (in == nullptr) {
            close();
            return false;
        }
        in->start();
        return true;
    }

    void send(const juce::MidiMessage& message) override { out->sendMessageNow(message); }

    void close() override {
        if (shared.isNotEmpty())
            app.removeMidiInputDeviceCallback(shared, this);
        shared.clear();
        in.reset();
        out.reset();
    }

private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message) override { heard(message); }

    juce::AudioDeviceManager& app;
    std::function<void(const juce::MidiMessage&)> heard;
    juce::String shared;  // the port that the app has open
    std::unique_ptr<juce::MidiInput> in;
    std::unique_ptr<juce::MidiOutput> out;
};

// Keeps the choice. A port that is alone needs no choosing.
void list(juce::ComboBox& box, juce::Array<juce::MidiDeviceInfo>& known, const juce::Array<juce::MidiDeviceInfo>& now) {
    if (known == now)
        return;
    const auto chosen = known[box.getSelectedItemIndex()].identifier;
    known = now;
    box.clear(juce::dontSendNotification);
    for (int i = 0; i < known.size(); ++i)
        box.addItem(known[i].name, i + 1);
    for (int i = 0; i < known.size(); ++i)
        if (known.size() == 1 || known[i].identifier == chosen)
            box.setSelectedItemIndex(i, juce::dontSendNotification);
}

}  // namespace

std::unique_ptr<RackPorts> computersPorts(juce::AudioDeviceManager& app) { return std::make_unique<ComputersPorts>(app); }

RealRackWindow::RealRackWindow(std::unique_ptr<RackPorts> rackPorts, juce::File backups)
    : ports(std::move(rackPorts)), folder(std::move(backups)) {
    const auto add = [this](juce::Component& part, const char* id, const juce::String& spoken) {
        part.setComponentID(id);
        part.setTitle(spoken);
        addAndMakeVisible(part);
    };
    add(fromName, "from_name", fromName.getText());
    add(toName, "to_name", toName.getText());
    add(from, "from", fromName.getText());
    add(to, "to", toName.getText());
    add(go, "go", {});
    add(bar, "bar", "Patches copied");
    add(text, "text", {});
    add(files, "files", {});
    for (auto* box : {&from, &to})
        box->setTextWhenNothingSelected("Choose a port");
    text.setFont(juce::FontOptions(16.0f));
    text.setJustificationType(juce::Justification::topLeft);
    text.setMinimumHorizontalScale(1.0f);
    go.onClick = [this] { rack.busy() ? end(kStopped) : start(); };
    files.onClick = [this] { latest.revealToUser(); };
    setSize(560, 370);
    listPorts();
    show();
    startTimerHz(60);
}

RealRackWindow::~RealRackWindow() {
    if (rack.busy())
        end("The window was closed. No backup was saved.");
}

void RealRackWindow::resized() {
    auto area = getLocalBounds().reduced(20);
    const auto row = [&area] {
        const auto top = area.removeFromTop(30);
        area.removeFromTop(10);
        return top;
    };
    for (auto [name, box] : {std::pair{&fromName, &from}, std::pair{&toName, &to}}) {
        auto line = row();
        name->setBounds(line.removeFromLeft(170));
        box->setBounds(line);
    }
    auto line = row();
    go.setBounds(line.removeFromLeft(120));
    bar.setBounds(line.withTrimmedLeft(20));
    files.setBounds(area.removeFromBottom(30).removeFromLeft(180));
    text.setBounds(area.withTrimmedBottom(10));
}

void RealRackWindow::timerCallback() {
    if (rack.busy()) {
        std::vector<juce::MidiMessage> arrived;
        {
            const juce::ScopedLock us(lock);
            arrived.swap(heard);
        }
        const double now = ports->now();
        for (const auto& message : arrived)
            rack.receive(message, now);
        rack.tick(now);
        if (rack.state() == RealRack::State::done)
            end(kSaved);
        else if (rack.state() == RealRack::State::failed)
            end("Only " + juce::String(rack.complete()) +
                " of 128 patches arrived, then the rack fell silent. No backup was saved. Press START to try again.");
    } else if (++ticks % 60 == 0) {
        listPorts();
    }
    show();
}

void RealRackWindow::listPorts() {
    list(from, fromList, ports->from());
    list(to, toList, ports->to());
}

void RealRackWindow::start() {
    const auto in = fromList[from.getSelectedItemIndex()].identifier, out = toList[to.getSelectedItemIndex()].identifier;
    heard.clear();
    const auto hear = [this](const juce::MidiMessage& message) {
        const juce::ScopedLock us(lock);
        heard.push_back(message);
    };
    if (in.isEmpty() || out.isEmpty()) {
        result = kChoose;
    } else if (!ports->open(in, out, hear)) {
        result = kTaken;
    } else {
        result.clear();
        rack.start(ports->now());
    }
    show();
}

void RealRackWindow::end(juce::String how) {
    ports->close();
    latest = folder.getChildFile(juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S")).getNonexistentSibling();
    if (latest.createDirectory().failed())
        latest = juce::File();
    if (rack.state() == RealRack::State::done && !saveBackup())
        how = kNotSaved;
    if (latest != juce::File())
        latest.getChildFile("log.txt").replaceWithText(
            juce::String(branding::kProductName) + " " + JucePlugin_VersionString + " on " +
            juce::SystemStats::getOperatingSystemName() + "\nMIDI from the rack: " + from.getText() + "\nMIDI to the rack: " +
            to.getText() + "\nThe rack: " + (rack.channel() == 0 ? "no answer" : "channel " + juce::String(rack.channel())) +
            ", " + juce::String(rack.complete()) + " of 128 patches\n" + how + "\n\n" + rack.log().joinIntoString("\n") + "\n");
    result = how;
    rack.stop();
    show();
}

bool RealRackWindow::saveBackup() const {
    if (latest == juce::File())
        return false;
    const auto file = latest.getChildFile("patches.syx");
    const auto backup = backupOf(rack.images(), rack.channel());
    juce::MemoryBlock back;
    if (file.replaceWithData(backup.getData(), backup.getSize()) && file.loadFileAsData(back) &&
        imagesIn(back) == rack.images())
        return true;
    file.deleteFile();
    return false;
}

void RealRackWindow::show() {
    const bool busy = rack.busy(), canStart = !fromList.isEmpty() && !toList.isEmpty();
    text.setText(saying(), juce::dontSendNotification);
    go.setButtonText(busy ? "STOP" : "START");
    go.setEnabled(busy || canStart);
    from.setEnabled(!busy);
    to.setEnabled(!busy);
    bar.setVisible(busy);
    progress = rack.complete() == 0 ? -1.0 : rack.complete() / static_cast<double>(kPatches);  // -1 only shows that it works
    files.setVisible(!busy && latest != juce::File());
}

juce::String RealRackWindow::saying() const {
    if (rack.state() == RealRack::State::finding)
        return kFinding;
    if (rack.state() == RealRack::State::listening && rack.complete() == 0)
        return kListening;
    if (rack.busy())
        return "Copying patch " + juce::String(rack.complete() + 1) + " of 128: " + juce::String(slotName(rack.complete()));
    if (fromList.isEmpty() || toList.isEmpty())
        return result.isEmpty() ? kNoPorts : result + "\n\n" + kNoPorts;
    return result.isEmpty() ? kBefore : result;
}
