// The panel, worked the way a person works it: by clicking where things are drawn.
#include "plugin/Branding.h"
#include "plugin/DotMatrix.h"
#include "plugin/RackEditor.h"

#include <juce_audio_utils/juce_audio_utils.h>
// Needs the line above.
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>

using Catch::Approx;

namespace {

struct Panel {
    juce::ScopedJuceInitialiser_GUI juce;
    std::unique_ptr<RackProcessor> own;
    RackProcessor& rack;
    std::unique_ptr<juce::AudioProcessorEditor> editor{rack.createEditorAndMakeActive()};

    Panel() : own(std::make_unique<RackProcessor>()), rack(*own) {
        for (auto* setting : rack.getParameters())  // not on a patch
            setting->setValueNotifyingHost(setting->getDefaultValue());
        editor->setVisible(true);
    }
    explicit Panel(RackProcessor& app) : rack(app) { editor->setVisible(true); }
    ~Panel() { rack.editorBeingDeleted(editor.get()); }

    template <typename Visit>
    static void eachPart(juce::Component& in, Visit&& visit) {
        visit(in);
        for (auto* child : in.getChildren())
            eachPart(*child, visit);
    }
    juce::Component* find(const juce::String& id) {
        juce::Component* found = nullptr;
        eachPart(*editor, [&](juce::Component& c) { found = c.getComponentID() == id ? &c : found; });
        return found;
    }
    juce::Component& part(const juce::String& id) {
        auto* found = find(id);
        INFO(id.toStdString());
        REQUIRE(found != nullptr);
        return *found;
    }
    juce::Slider& slider(const juce::String& id) { return dynamic_cast<juce::Slider&>(part(id)); }
    float get(const char* id) { return rack.params.getRawParameterValue(id)->load(); }
    void set(const char* id, float value) {
        auto* p = rack.params.getParameter(id);
        p->setValueNotifyingHost(p->convertTo0to1(value));
    }

    static juce::MouseEvent mouse(juce::Component& on, juce::Point<float> at, juce::ModifierKeys keys) {
        const auto now = juce::Time::getCurrentTime();
        return {juce::Desktop::getInstance().getMainMouseSource(), at, keys, 1.0f, 0, 0, 0, 0, &on, &on, now, at, now,
                1, false};
    }
    // Presses whatever is on top in the middle of the part with this ID.
    void click(const juce::String& id, int keys = 0) {
        auto& wanted = part(id);
        const auto middle = wanted.getLocalBounds().getCentre();
        auto* hit = editor->getComponentAt(editor->getLocalPoint(&wanted, middle));
        INFO(id.toStdString() << " is covered by something else");
        REQUIRE((hit == &wanted || wanted.isParentOf(hit)));
        const juce::ModifierKeys down(juce::ModifierKeys::leftButtonModifier | keys);
        hit->mouseDown(mouse(*hit, middle.toFloat(), down));
        hit->mouseUp(mouse(*hit, middle.toFloat(), down));
    }
    static bool sameLook(juce::Component& a, juce::Component& b) {
        const auto one = a.createComponentSnapshot(a.getLocalBounds()), two = b.createComponentSnapshot(b.getLocalBounds());
        const juce::Image::BitmapData x(one, juce::Image::BitmapData::readOnly), y(two, juce::Image::BitmapData::readOnly);
        for (int row = 0; row < x.height; ++row)
            for (int column = 0; column < x.width; ++column)
                if (x.getPixelColour(column, row) != y.getPixelColour(column, row))
                    return false;
        return x.width == y.width && x.height == y.height;
    }
    // How many pixels of a part glow in the display's lit colour.
    int glowing(const juce::String& id) {
        const auto image = part(id).createComponentSnapshot(part(id).getLocalBounds());
        const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);
        int count = 0;
        for (int y = 0; y < pixels.height; ++y)
            for (int x = 0; x < pixels.width; ++x)
                count += pixels.getPixelColour(x, y).getRed() > 200 ? 1 : 0;
        return count;
    }
};

struct Effect {
    const char *key, *on;
    std::vector<const char*> knobs;
};
const std::vector<Effect> kEffectParts{{"key1", "df_on", {"df_sens", "df_cutoff", "df_q"}},
                                   {"key2", "cs_on", {"cs_attack", "cs_sustain"}},
                                   {"key3", "od_on", {"od_tone", "od_drive"}},
                                   {"key4", "ds_on", {"ds_tone", "ds_dist"}},
                                   {"key5", "ph_on", {"ph_rate", "ph_depth", "ph_resonance"}},
                                   {"key6", "eq_on", {"eq_hi", "eq_mid", "eq_lo", "eq_level"}},
                                   {"key7", "dd_on", {"dd_level", "dd_time", "dd_feedback"}},
                                   {"key8", "dc_on", {"dc_rate", "dc_depth", "dc_level", "dc_predelay", "dc_feedback"}}};

// Every button that flips a setting: the part's ID and the setting's.
std::vector<std::pair<const char*, const char*>> buttons() {
    std::vector<std::pair<const char*, const char*>> all{
        {"power", "power"}, {"input_socket", "input_socket"}, {"od_turbo", "od_turbo"}, {"df_up", "df_up"},
        {"output_socket", "output_socket"}};
    for (const auto& effect : kEffectParts)
        all.push_back({effect.key, effect.on});
    return all;
}

// Every knob and slider. Their IDs are those of their settings.
std::vector<const char*> knobs() {
    std::vector<const char*> all{"input_level", "master_volume"};
    for (const auto& effect : kEffectParts)
        all.insert(all.end(), effect.knobs.begin(), effect.knobs.end());
    return all;
}

}  // namespace

TEST_CASE("the display shows the number of each effect that is on") {
    using Lines = std::array<std::string, 2>;
    const auto lines = [](bool power, const std::array<bool, 8>& on) { return displayLines(power, on, "Compressor"); };
    CHECK(lines(true, {}) == Lines{"Compressor      ", "* * * * * * * * "});
    CHECK(lines(true, {false, true, true, false, false, true}) == Lines{"Compressor      ", "* 2 3 * * 6 * * "});
    CHECK(lines(true, {true, true, true, true, true, true, true, true}) == Lines{"Compressor      ", "1 2 3 4 5 6 7 8 "});
    CHECK(lines(false, {true, true}) == Lines{"                ", "                "});
}

TEST_CASE("the display names the effect touched last") {
    Panel panel;
    const auto shows = [&panel](const char* name) {
        std::array<bool, 8> on{};
        for (size_t i = 0; i < kEffectParts.size(); ++i)
            on[i] = panel.get(kEffectParts[i].on) > 0.5f;
        DotMatrix wanted;
        wanted.setBounds(panel.part("display").getLocalBounds());
        wanted.setLines(displayLines(true, on, name));
        return Panel::sameLook(wanted, panel.part("display"));
    };
    CHECK(shows("Overdrive"));
    panel.click("key6");
    CHECK(shows("Equalizer"));
    panel.click("df_q");
    CHECK(shows("Dynamic Filter"));
    panel.click("df_up");
    CHECK(shows("Dynamic Filter"));
    panel.click("dd_time");
    CHECK(shows("Digital Delay"));
    panel.click("key8");
    CHECK(shows("Digital Chorus"));
    panel.click("ph_rate");
    CHECK(shows("Phaser"));
    panel.click("master_volume");  // belongs to no effect, and neither does the next
    panel.click("output_socket");
    CHECK(shows("Phaser"));
    panel.set("cs_on", 1);  // by a music program, not by hand
    CHECK(shows("Phaser"));
}

TEST_CASE("each key switches its own effect") {
    Panel panel;
    for (const auto& pressed : kEffectParts) {
        INFO(pressed.key);
        std::map<std::string, float> before;
        for (const auto& effect : kEffectParts)
            before[effect.on] = panel.get(effect.on);
        const int glow = panel.glowing(pressed.key);
        panel.click(pressed.key);
        for (const auto& effect : kEffectParts)
            CHECK(panel.get(effect.on) == (&effect == &pressed ? 1.0f - before[effect.on] : before[effect.on]));
        CHECK(panel.glowing(pressed.key) != glow);  // its light
    }
}

TEST_CASE("clicking a button flips its setting, and clicking again flips it back") {
    Panel panel;
    for (const auto& [id, setting] : buttons()) {
        INFO(id);
        const float before = panel.get(setting);
        panel.click(id);
        CHECK(panel.get(setting) == 1.0f - before);
        panel.click(id);
        CHECK(panel.get(setting) == before);
    }
}

TEST_CASE("buttons follow settings changed elsewhere") {
    Panel panel;
    for (const auto& [id, setting] : buttons())
        for (const float value : {0.0f, 1.0f}) {
            INFO(id);
            panel.set(setting, value);
            CHECK(dynamic_cast<juce::Button&>(panel.part(id)).getToggleState() == (value > 0.5f));
        }
}

TEST_CASE("every knob moves its own setting") {
    Panel panel;
    for (const char* id : knobs())
        panel.set(id, 7);
    for (const char* id : knobs()) {
        INFO(id);
        panel.set(id, 13);
        CHECK(panel.slider(id).getValue() == Approx(13));
        panel.slider(id).setValue(21, juce::sendNotificationSync);
        for (const char* other : knobs())
            CHECK(panel.get(other) == Approx(other == id ? 21 : 7));
        panel.set(id, 7);
    }
}

TEST_CASE("alt-click returns a knob to where it started") {
    Panel panel;
    panel.set("od_drive", 87);
    panel.click("od_drive", juce::ModifierKeys::altModifier);
    CHECK(panel.get("od_drive") == 50);
    panel.set("master_volume", 12);
    panel.click("master_volume", juce::ModifierKeys::altModifier);
    CHECK(panel.get("master_volume") == 70);
    panel.set("eq_hi", 40);
    panel.click("eq_hi", juce::ModifierKeys::altModifier);
    CHECK(panel.get("eq_hi") == 0);
}

TEST_CASE("every control has a name of its own for screen readers") {
    Panel panel;
    auto parts = knobs();
    for (const auto& button : buttons())
        parts.push_back(button.first);
    std::map<juce::String, const char*> seen;
    for (const char* id : parts) {
        INFO(id);
        const auto name = panel.part(id).getTitle();
        CHECK(name.length() >= 4);
        CHECK_FALSE(name.containsAnyOf("_0123456789"));
        CHECK(seen.insert({name, id}).second);
    }
}

TEST_CASE("double-click a knob to type a number") {
    Panel panel;
    auto& tone = panel.slider("od_tone");
    tone.mouseDoubleClick(Panel::mouse(tone, {10, 10}, juce::ModifierKeys::leftButtonModifier));
    juce::TextEditor* typing = nullptr;
    Panel::eachPart(tone, [&](juce::Component& c) {
        if (auto* editor = dynamic_cast<juce::TextEditor*>(&c))
            typing = editor;
    });
    REQUIRE(typing != nullptr);
    CHECK(panel.get("od_tone") == 50);  // opening it must not change anything
    typing->setText("83");
    dynamic_cast<juce::Label&>(*typing->getParentComponent()).hideEditor(false);  // what the return key does
    CHECK(panel.get("od_tone") == 83);
}

TEST_CASE("D.TIME shows milliseconds and can be typed") {
    Panel panel;
    auto& time = panel.slider("dd_time");
    CHECK(time.getTextFromValue(time.getValue()) == "300 ms");
    juce::Label* box = nullptr;
    Panel::eachPart(time, [&](juce::Component& c) { box = dynamic_cast<juce::Label*>(&c) != nullptr ? dynamic_cast<juce::Label*>(&c) : box; });
    REQUIRE(box != nullptr);
    panel.set("dd_time", 1000);
    CHECK(box->getText() == "1000 ms");
    const float wide = juce::GlyphArrangement::getStringWidth(box->getFont(), box->getText());
    CHECK(wide < static_cast<float>(box->getWidth() - box->getBorderSize().getLeftAndRight()));  // all of it shows
    for (const auto& [typed, expected] : {std::pair{"450", 450.0f}, std::pair{"75 ms", 75.0f}, std::pair{"4000", 1000.0f}}) {
        INFO(typed);
        time.mouseDoubleClick(Panel::mouse(time, {10, 10}, juce::ModifierKeys::leftButtonModifier));
        REQUIRE(box->getCurrentTextEditor() != nullptr);
        box->getCurrentTextEditor()->setText(typed);
        box->hideEditor(false);
        CHECK(panel.get("dd_time") == expected);
    }
}

TEST_CASE("the display glows with the power on and goes dark with it off") {
    Panel panel;
    const int on = panel.glowing("display");
    CHECK(on > 500);
    panel.click("power");
    CHECK(panel.glowing("display") == 0);
    panel.click("power");
    CHECK(panel.glowing("display") == on);
    panel.click("key3");
    CHECK(panel.glowing("display") != on);  // the 3 becomes a star
}

TEST_CASE("the panel carries no Roland names") {
    Panel panel;
    juce::StringArray words{branding::kProductName, branding::kSubtitle, branding::kCompanyName, panel.rack.getName()};
    int labels = 0;
    Panel::eachPart(*panel.editor, [&](juce::Component& c) {
        words.addArray({c.getName(), c.getTitle(), c.getDescription(), c.getHelpText()});
        if (auto* tip = dynamic_cast<juce::TooltipClient*>(&c))
            words.add(tip->getTooltip());
        if (auto* button = dynamic_cast<juce::Button*>(&c))
            words.add(button->getButtonText());
        if (auto* label = dynamic_cast<juce::Label*>(&c)) {
            words.add(label->getText());
            ++labels;
        }
    });
    CHECK(labels >= 8);  // the lettering is made of labels, so this search does see it
    for (const char* name : {"DYNAMIC FILTER", "COMPRESSOR", "OVER DRIVE", "DISTORTION", "PHASER", "EQUALIZER",
                             "DIGITAL DELAY", "DIGITAL CHORUS", "OUTPUT"})
        CHECK(words.contains(name));
    for (const auto& word : words) {
        INFO(word.toStdString());
        CHECK_FALSE(word.containsIgnoreCase("roland"));
        CHECK_FALSE(word.removeCharacters("- ").containsIgnoreCase("gp8"));
    }
}

TEST_CASE("the INPUT switch flips between 1 and 2") {
    Panel panel;
    CHECK(panel.get("input_socket") == 0.0f);
    panel.click("input_socket");
    CHECK(panel.get("input_socket") == 1.0f);
    panel.click("input_socket");
    CHECK(panel.get("input_socket") == 0.0f);
}

TEST_CASE("there is no mute button inside another program") {
    Panel panel;
    CHECK(panel.find("mute") == nullptr);
}

#if JUCE_LINUX  // elsewhere, opening the app's sound input could stop to ask for permission
TEST_CASE("the app starts muted, even if it was live when last closed") {
    const juce::ScopedJuceInitialiser_GUI juce;
    juce::PropertySet settings;
    settings.setValue("shouldMuteInput", false);
    juce::StandalonePluginHolder app(&settings, false);
    Panel panel(dynamic_cast<RackProcessor&>(*app.processor));
    auto& mute = dynamic_cast<juce::Button&>(panel.part("mute"));
    CHECK(mute.getToggleState());
    CHECK(static_cast<bool>(app.getMuteInputValue().getValue()));
    panel.click("mute");
    CHECK_FALSE(static_cast<bool>(app.getMuteInputValue().getValue()));
    panel.click("mute");
    CHECK(static_cast<bool>(app.getMuteInputValue().getValue()));
}
#endif

namespace {

// A pretend audio interface with some inputs and two outputs.
struct Interface : juce::AudioIODevice {
    int sockets;
    juce::BigInteger ins, outs;
    juce::AudioIODeviceCallback* app = nullptr;
    bool opened = false;

    explicit Interface(int inputs) : AudioIODevice("Interface", "Pretend"), sockets(inputs) {}
    juce::StringArray getOutputChannelNames() override { return {"Output 1", "Output 2"}; }
    juce::StringArray getInputChannelNames() override {
        juce::StringArray names;
        for (int i = 1; i <= sockets; ++i)
            names.add("Input " + juce::String(i));
        return names;
    }
    juce::Array<double> getAvailableSampleRates() override { return {48000.0}; }
    juce::Array<int> getAvailableBufferSizes() override { return {128}; }
    int getDefaultBufferSize() override { return 128; }
    juce::String open(const juce::BigInteger& in, const juce::BigInteger& out, double, int) override {
        ins = in;
        outs = out;
        ins.setRange(sockets, 256, false);
        outs.setRange(2, 256, false);
        opened = true;
        return {};
    }
    void close() override { opened = false; }
    bool isOpen() override { return opened; }
    void start(juce::AudioIODeviceCallback* callback) override {
        app = callback;
        if (app != nullptr)
            app->audioDeviceAboutToStart(this);
    }
    void stop() override {
        if (auto* was = std::exchange(app, nullptr))
            was->audioDeviceStopped();
    }
    bool isPlaying() override { return app != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return 128; }
    double getCurrentSampleRate() override { return 48000.0; }
    int getCurrentBitDepth() override { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return outs; }
    juce::BigInteger getActiveInputChannels() const override { return ins; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

    // Plays a guitar into one socket and returns the loudest sample out of each speaker.
    std::array<float, 2> play(int socket) {
        std::vector<std::array<float, 128>> in(static_cast<size_t>(sockets));
        std::array<std::array<float, 128>, 2> out{};
        std::vector<const float*> from;
        std::vector<float*> to;
        for (int i = 0; i < sockets; ++i)
            if (ins[i])
                from.push_back(in[static_cast<size_t>(i)].data());
        for (int i = 0; i < 2; ++i)
            if (outs[i])
                to.push_back(out[static_cast<size_t>(i)].data());
        std::array<float, 2> loudest{};
        for (int block = 0, n = 0; block < 200; ++block) {
            for (size_t i = 0; i < 128; ++i, ++n)
                in[static_cast<size_t>(socket)][i] = 0.1f * std::sin(0.0288f * static_cast<float>(n % 48000));
            app->audioDeviceIOCallbackWithContext(from.data(), static_cast<int>(from.size()), to.data(),
                                                  static_cast<int>(to.size()), 128, {});
            for (size_t c = 0; block > 100 && c < 2; ++c)
                for (const float v : out[c])
                    loudest[c] = std::max(loudest[c], std::abs(v));
        }
        return loudest;
    }
};

struct InterfaceType : juce::AudioIODeviceType {
    int sockets;
    Interface*& made;
    InterfaceType(int inputs, Interface*& device) : AudioIODeviceType("Pretend"), sockets(inputs), made(device) {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames(bool) const override { return {"Interface"}; }
    int getDefaultDeviceIndex(bool) const override { return 0; }
    int getIndexOfDevice(juce::AudioIODevice* device, bool) const override { return device != nullptr ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice(const juce::String&, const juce::String&) override {
        return made = new Interface(sockets);
    }
};

}  // namespace

TEST_CASE("the audio settings list inputs one by one, and one alone works with INPUT at 1 or 2") {
    Panel panel;
    juce::AudioProcessorPlayer player;
    player.setProcessor(&panel.rack);
    juce::AudioDeviceManager devices;
    Interface* interface = nullptr;
    devices.addAudioDeviceType(std::make_unique<InterfaceType>(4, interface));  // the only type, so no real device opens
    REQUIRE(devices.initialiseWithDefaultDevices(2, 2) == juce::String());
    devices.addAudioCallback(&player);
    REQUIRE(interface != nullptr);

    // Asks for pairs, as JUCE's own settings window does.
    juce::AudioDeviceSelectorComponent settings(devices, 0, 2, 0, 2, false, false, true, false);
    settings.setSize(500, 550);
    std::map<juce::String, juce::Button*> rows;
    Panel::eachPart(settings, [&](juce::Component& c) {
        if (auto* row = dynamic_cast<juce::ToggleButton*>(&c))
            rows[row->getButtonText()] = row;
    });
    for (const char* name : {"Input 1", "Input 2", "Input 3", "Input 4", "Output 1 + 2"}) {
        INFO(name);
        REQUIRE(rows.count(name) == 1);
    }
    CHECK(rows.size() == 5);

    rows["Input 1"]->setToggleState(false, juce::sendNotificationSync);
    CHECK(interface->ins.toString(2) == "10");  // only the second
    CHECK(interface->outs.toString(2) == "11");
    for (const float speaker : interface->play(0))
        CHECK(speaker < 1e-5f);
    for (const float socket : {0.0f, 1.0f}) {
        CAPTURE(socket);
        panel.set("input_socket", socket);
        for (const float speaker : interface->play(1))
            CHECK(speaker > 0.05f);
    }
}

#if JUCE_LINUX
// The app as it is on first start, with an ordinary interface and nothing changed in its audio settings.
TEST_CASE("the app hears a guitar in either socket of an audio interface") {
    for (const int sockets : {1, 2}) {
        CAPTURE(sockets);
        const juce::ScopedJuceInitialiser_GUI juce;
        juce::PropertySet settings;
        juce::StandalonePluginHolder app(&settings, false);
        Interface* interface = nullptr;
        app.deviceManager.addAudioDeviceType(std::make_unique<InterfaceType>(sockets, interface));
        app.deviceManager.setCurrentAudioDeviceType("Pretend", true);
        auto setup = app.deviceManager.getAudioDeviceSetup();
        setup.inputDeviceName = setup.outputDeviceName = "Interface";
        setup.useDefaultInputChannels = setup.useDefaultOutputChannels = true;
        REQUIRE(app.deviceManager.setAudioDeviceSetup(setup, true) == juce::String());
        REQUIRE(interface != nullptr);
        REQUIRE(interface->isPlaying());

        Panel panel(dynamic_cast<RackProcessor&>(*app.processor));
        CHECK(interface->play(0)[0] < 1e-5f);  // muted
        panel.click("mute");
        app.getMuteInputValue().getValueSource().sendChangeMessage(true);  // now, not with the next message
        for (int socket = 0; socket < sockets; ++socket) {
            CAPTURE(socket);
            for (const float speaker : interface->play(socket))
                CHECK(speaker > 0.05f);
            panel.click("input_socket");
        }
    }
}
#endif

TEST_CASE("every control stays in view and clickable at any size") {
    Panel panel;
    CHECK(panel.editor->getWidth() == 1100);
    CHECK(panel.editor->getHeight() == 598);
    CHECK(panel.editor->isResizable());
    for (const int width : {825, 1100, 1650, 2200}) {
        INFO(width << " wide");
        auto* limits = panel.editor->getConstrainer();
        REQUIRE(limits != nullptr);
        limits->setBoundsForComponent(panel.editor.get(), {0, 0, width, 100}, false, false, false, true);
        CHECK(panel.editor->getWidth() == width);
        CHECK(panel.editor->getHeight() == Approx(width * 598.0 / 1100.0).margin(1));
        auto parts = knobs();
        for (const auto& button : buttons())
            parts.push_back(button.first);
        parts.insert(parts.end(), {"meter", "display"});
        for (const char* id : parts) {
            INFO(id);
            auto& part = panel.part(id);
            CHECK(panel.editor->getLocalBounds().contains(
                panel.editor->getLocalArea(&part, part.getLocalBounds())));
        }
        for (const auto& [id, setting] : buttons()) {
            const float before = panel.get(setting);
            panel.click(id);
            CHECK(panel.get(setting) == 1.0f - before);
        }
    }
    panel.editor->getConstrainer()->setBoundsForComponent(panel.editor.get(), {0, 0, 5000, 5000}, false, false, false,
                                                         true);
    CHECK(panel.editor->getWidth() == 2200);
}
