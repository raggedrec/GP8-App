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
#include <set>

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

    static juce::MouseEvent mouse(juce::Component& on, juce::Point<float> at, juce::ModifierKeys keys,
                                  juce::Time when = juce::Time::getCurrentTime()) {
        return {juce::Desktop::getInstance().getMainMouseSource(), at, keys, 1.0f, 0, 0, 0, 0, &on, &on, when, at, when,
                1, false};
    }
    // The panel's own timer runs 30 times a second.
    void wait(int ticks) {
        eachPart(*editor, [ticks](juce::Component& c) {
            if (auto* timer = dynamic_cast<juce::Timer*>(&c); timer != nullptr && dynamic_cast<juce::TooltipWindow*>(&c) == nullptr)
                for (int i = 0; i < ticks; ++i)
                    timer->timerCallback();
        });
    }
    // Clicks these parts one after the other, and returns what the display then tells a screen reader.
    std::string after(std::initializer_list<const char*> ids) {
        for (const char* id : ids)
            click(id);
        wait(1);
        return part("display").getDescription().toStdString();
    }
    std::string display() { return after({}); }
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

// With the drawer open.
struct OpenPanel : Panel {
    OpenPanel() { click("all_knobs"); }
};

struct Effect {
    const char* on;
    std::vector<const char*> knobs;
};
const std::vector<Effect> kEffectParts{{"df_on", {"df_sens", "df_cutoff", "df_q"}},
                                   {"cs_on", {"cs_attack", "cs_sustain"}},
                                   {"od_on", {"od_tone", "od_drive"}},
                                   {"ds_on", {"ds_tone", "ds_dist"}},
                                   {"ph_on", {"ph_rate", "ph_depth", "ph_resonance"}},
                                   {"eq_on", {"eq_hi", "eq_mid", "eq_lo", "eq_level"}},
                                   {"dd_on", {"dd_level", "dd_time", "dd_feedback"}},
                                   {"dc_on", {"dc_rate", "dc_depth", "dc_level", "dc_predelay", "dc_feedback"}}};

// Every button that flips a setting: the part's ID and the setting's.
std::vector<std::pair<const char*, const char*>> buttons() {
    std::vector<std::pair<const char*, const char*>> all{
        {"power", "power"}, {"input_socket", "input_socket"}, {"od_turbo", "od_turbo"}, {"df_up", "df_up"},
        {"output_socket", "output_socket"}};
    for (const auto& effect : kEffectParts)
        all.push_back({effect.on, effect.on});
    return all;
}

// Every knob and slider. Their IDs are those of their settings.
std::vector<const char*> knobs() {
    std::vector<const char*> all{"input_level", "master_volume"};
    for (const auto& effect : kEffectParts)
        all.insert(all.end(), effect.knobs.begin(), effect.knobs.end());
    return all;
}

// The rack's own keys.
const std::vector<const char*> kKeys{"edit", "value", "midi", "group", "write", "escape", "copy", "bank",
                                     "key1", "key2",  "key3", "key4",  "key5",  "key6",   "key7", "key8"};

}  // namespace

TEST_CASE("the keys on the panel are the rack's") {
    Panel panel;
    panel.rack.loadPatch(0);
    panel.wait(1);
    CHECK(panel.display() == "Tune Up?, * 2 * * * 6 7 8");
    CHECK(panel.after({"group"}) == "Dynamic Filter, 1 * * * * * * *");
    CHECK(panel.rack.slot() == 64);
    panel.after({"bank", "key3"});
    CHECK(panel.rack.slot() == 64 + 16);
    panel.after({"key8", "group", "bank", "key1", "key1"});
    CHECK(panel.rack.slot() == 0);
    CHECK(panel.after({"edit"}) == "EFFECT ON/OFF, * 2 * * * 6 7 8");
    panel.part("dial").keyPressed(juce::KeyPress(juce::KeyPress::upKey));
    CHECK(panel.display() == "2.COMPRESSOR, ATTACK      =100");
    panel.after({"value"});
    panel.part("dial").keyPressed(juce::KeyPress(juce::KeyPress::downKey));
    CHECK(panel.display() == "2.COMPRESSOR, ATTACK      = 99");
    CHECK(panel.get("cs_attack") == 99.0f);
    CHECK(panel.after({"escape"}) == "2.COMPRESSOR, ATTACK      =100");
    CHECK(panel.after({"write"}).substr(0, 11) == "WRITING....");
    panel.wait(20);
    CHECK(panel.after({"copy"}) == "DESTINATION, GP-A BK-1 NB-1");
    CHECK(panel.after({"escape", "midi"}) == "MIDI CHANNEL, CHANNEL     =  1");
}

TEST_CASE("each effect's switch in the drawer switches it") {
    OpenPanel panel;
    for (const auto& pressed : kEffectParts) {
        INFO(pressed.on);
        std::map<std::string, float> before;
        for (const auto& effect : kEffectParts)
            before[effect.on] = panel.get(effect.on);
        const int glow = panel.glowing(pressed.on);
        panel.click(pressed.on);
        for (const auto& effect : kEffectParts)
            CHECK(panel.get(effect.on) == (&effect == &pressed ? 1.0f - before[effect.on] : before[effect.on]));
        CHECK(panel.glowing(pressed.on) != glow);  // its light
        CHECK(panel.display().substr(0, 13) == "EFFECT ON/OFF");
    }
}

TEST_CASE("touching a knob opens its page") {
    OpenPanel panel;
    for (const auto& effect : kEffectParts)
        panel.set(effect.on, 1);
    CHECK(panel.after({"df_q"}) == "1.DYNAMIC FILTER, Q           = 50");
    CHECK(panel.after({"df_up"}) == "1.DYNAMIC FILTER, UP/DOWN    =DOWN");
    CHECK(panel.after({"dd_time"}) == "7.DIGITAL DELAY, D.TIME   = 300ms");
    CHECK(panel.after({"master_volume"}) == "MASTER VOLUME, LEVEL       = 70");
    CHECK(panel.after({"input_socket", "output_socket"}) == "MASTER VOLUME, LEVEL       = 70");  // not in a patch
    panel.set("ph_rate", 3);  // by a music program, not by hand
    CHECK(panel.display() == "MASTER VOLUME, LEVEL       = 70");
    // By a screen reader or by typing, without a click.
    panel.slider("eq_mid").setValue(-7, juce::sendNotificationSync);
    juce::Slider::ScopedDragNotification typing(panel.slider("eq_mid"));
    CHECK(panel.display() == "6.EQUALIZER, MID.LEVEL   = -7");
    panel.set("ph_on", 0);
    CHECK(panel.after({"ph_rate"}).substr(0, 13) == "EFFECT ON/OFF");
}

TEST_CASE("the digits and lights show the patch") {
    Panel panel;
    const auto look = [&panel](const char* id) {
        const auto image = panel.part(id).createComponentSnapshot(panel.part(id).getLocalBounds());
        const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);
        std::vector<juce::uint32> all;
        for (int y = 0; y < pixels.height; ++y)
            for (int x = 0; x < pixels.width; ++x)
                all.push_back(pixels.getPixelColour(x, y).getARGB());
        return all;
    };
    std::set<std::vector<juce::uint32>> digits;
    for (int slot = 0; slot < 64; ++slot) {
        panel.rack.loadPatch(slot);
        panel.wait(1);
        digits.insert(look("digits"));
    }
    CHECK(digits.size() == 64);
    const auto a = look("group_a"), b = look("group_b");
    panel.click("group");
    CHECK(look("group_a") != a);
    CHECK(look("group_b") != b);
    CHECK(panel.glowing("group_b") > panel.glowing("group_a"));
    const auto playing = look("digits");
    panel.click("edit");
    const auto editing = look("digits");
    panel.click("value");
    const auto changing = look("digits");
    CHECK((playing != editing && editing != changing && playing != changing));  // the points

    // BANK's digit goes dark twice a second while it waits.
    panel.after({"value", "escape", "bank"});
    std::vector<bool> lit;
    for (int tick = 0; tick < 60; ++tick) {
        lit.push_back(look("digits") == playing);
        panel.wait(1);
    }
    CHECK(lit.front());
    int changes = 0;
    for (size_t i = 1; i < lit.size(); ++i)
        changes += lit[i] != lit[i - 1] ? 1 : 0;
    CHECK(changes >= 6);
    CHECK(changes <= 8);
}

TEST_CASE("all 96 letters can be told apart") {
    const juce::ScopedJuceInitialiser_GUI juce;
    std::map<std::vector<juce::uint32>, int> looks;
    for (int letter = 32; letter < 128; ++letter) {
        INFO(letter);
        DotMatrix display;
        display.setBounds(0, 0, 342, 66);
        display.setLines({std::string(1, static_cast<char>(letter)), ""});
        const auto image = display.createComponentSnapshot(display.getLocalBounds());
        const juce::Image::BitmapData pixels(image, juce::Image::BitmapData::readOnly);
        std::vector<juce::uint32> all;
        int glowing = 0;
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 30; ++x) {
                all.push_back(pixels.getPixelColour(x, y).getARGB());
                glowing += pixels.getPixelColour(x, y).getRed() > 200 ? 1 : 0;
            }
        CHECK((glowing > 0) == (letter != ' '));
        CHECK(looks.insert({all, letter}).second);
    }
}

TEST_CASE("the dial works by drag, wheel and arrow keys") {
    Panel panel;
    panel.rack.loadPatch(0);
    panel.after({"edit"});
    auto& dial = panel.part("dial");
    for (int i = 0; i < 7; ++i)
        dial.keyPressed(juce::KeyPress(juce::KeyPress::rightKey));
    REQUIRE(panel.after({"value"}) == "7.DIGITAL DELAY, E.LEVEL     = 74");
    const auto level = [&panel] { return juce::roundToInt(panel.get("dd_level")); };
    const auto middle = dial.getLocalBounds().toFloat().getCentre();
    auto when = juce::Time::getCurrentTime();
    const auto drag = [&](std::vector<juce::Point<float>> path, int msApart = 100) {
        when += juce::RelativeTime::seconds(1);
        dial.mouseDown(Panel::mouse(dial, path.front(), juce::ModifierKeys::leftButtonModifier, when));
        for (const auto& at : path)
            dial.mouseDrag(Panel::mouse(dial, at, juce::ModifierKeys::leftButtonModifier, when += juce::RelativeTime::milliseconds(msApart)));
        dial.mouseUp(Panel::mouse(dial, path.back(), juce::ModifierKeys::leftButtonModifier, when));
    };
    drag({middle, middle.translated(0, -3)});
    CHECK(level() == 74);
    drag({middle, middle.translated(0, -3), middle.translated(0, -8)});
    CHECK(level() == 76);
    drag({middle, middle.translated(0, 12)});
    CHECK(level() == 73);
    // A quarter of a turn with a finger on its edge.
    const float edge = static_cast<float>(dial.getWidth()) / 2.0f - 3.0f;
    std::vector<juce::Point<float>> round;
    for (int i = 0; i <= 10; ++i)
        round.push_back(middle.getPointOnCircumference(edge, 1.5f + 0.157f * static_cast<float>(i)));
    drag(round);
    const int turned = level() - 73;
    CHECK(turned == juce::roundToInt(std::floor(1.57f * edge / 4.0f)));
    std::reverse(round.begin(), round.end());
    drag(round);
    CHECK(level() == 73);

    const auto notch = [&](float up, bool smooth, bool inertial = false) {
        dial.mouseWheelMove(Panel::mouse(dial, middle, {}), {0.0f, up, false, smooth, inertial});
    };
    notch(0.04f, false);
    CHECK(level() == 74);
    notch(-0.23f, false);
    notch(-0.23f, false);
    CHECK(level() == 72);
    notch(16.0f / 512.0f, true);  // a trackpad: 16 pixels
    CHECK(level() == 76);
    notch(1.0f, true, true);  // rolling on after the fingers have gone
    CHECK(level() == 76);

    for (const int up : {juce::KeyPress::upKey, juce::KeyPress::rightKey})
        CHECK(dial.keyPressed(juce::KeyPress(up)));
    for (const int down : {juce::KeyPress::downKey, juce::KeyPress::leftKey})
        CHECK(dial.keyPressed(juce::KeyPress(down)));
    CHECK(level() == 76);
    CHECK_FALSE(dial.keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)));  // a music program's own
    CHECK(dial.getWantsKeyboardFocus());

    // Slowly 1 ms a step, quickly 10.
    panel.after({"value"});
    dial.keyPressed(juce::KeyPress(juce::KeyPress::rightKey));
    panel.after({"value"});
    REQUIRE(panel.get("dd_time") == 251.0f);
    std::vector<juce::Point<float>> up;
    for (int i = 0; i <= 10; ++i)
        up.push_back(middle.translated(0, -4.0f * static_cast<float>(i)));
    drag(up, 100);
    CHECK(panel.get("dd_time") == 261.0f);
    drag(up, 20);
    CHECK(panel.get("dd_time") > 300.0f);
}

TEST_CASE("restoring asks first") {
    OpenPanel panel;
    const auto says = [&panel] { return dynamic_cast<juce::Button&>(panel.part("restore")).getButtonText(); };
    const auto usual = says();
    CHECK(usual == "RESTORE FACTORY PATCHES");
    panel.click("restore");
    CHECK(says() == "NOTHING TO DO");
    panel.wait(150);
    CHECK(says() == usual);

    PatchBank bank;
    for (const int slot : {0, 1, 2, 3, 99})
        CHECK(bank.write(slot, factoryPatches()[50]).wasOk());
    panel.rack.loadPatch(1);
    panel.click("restore");
    CHECK(says() == "SURE? 5 WILL GO");
    panel.wait(149);
    CHECK(says() == "SURE? 5 WILL GO");
    panel.wait(1);
    CHECK(says() == usual);
    panel.click("restore");
    CHECK(says() == "SURE? 5 WILL GO");
    panel.click("restore");  // a double-click is not an answer
    panel.wait(29);
    panel.click("restore");
    CHECK(says() == "SURE? 5 WILL GO");
    CHECK(bank.written() == 5);
    panel.wait(1);
    panel.click("restore");
    CHECK(says() == usual);
    CHECK(bank.written() == 0);
    CHECK(panel.rack.slot() == 1);
    CHECK(panel.rack.current() == factoryPatches()[1]);
}

TEST_CASE("the drawer is closed at first and shows every control when open") {
    Panel panel;
    CHECK(panel.editor->getHeight() == 278);
    for (const auto& control : kControls)
        CHECK_FALSE(panel.part(control.id).isShowing());
    panel.click("all_knobs");
    CHECK(panel.editor->getWidth() == 1100);
    CHECK(panel.editor->getHeight() == 680);
    for (const auto& control : kControls) {
        INFO(control.id);
        CHECK(panel.part(control.id).getParentComponent()->isVisible());
    }
    panel.click("all_knobs");
    CHECK(panel.editor->getWidth() == 1100);
    CHECK(panel.editor->getHeight() == 278);
    // The width stays, whatever it is.
    panel.editor->setSize(1650, 417);
    panel.click("all_knobs");
    CHECK(panel.editor->getWidth() == 1650);
    CHECK(panel.editor->getHeight() == 1020);
}

TEST_CASE("a click leaves the keyboard to the music program and to the dial") {
    OpenPanel panel;
    int buttons = 0;
    Panel::eachPart(*panel.editor, [&buttons](juce::Component& c) {
        if (auto* button = dynamic_cast<juce::Button*>(&c)) {
            INFO(button->getComponentID().toStdString());
            CHECK_FALSE(button->getMouseClickGrabsKeyboardFocus());  // RETURN would press it again
            CHECK(button->getWantsKeyboardFocus());                  // the TAB key still gets there
            ++buttons;
        }
    });
    CHECK(buttons == 31);
    CHECK(panel.part("dial").getMouseClickGrabsKeyboardFocus());
}

TEST_CASE("the app's window gets narrower on a screen that is too low or too narrow") {
    CHECK(widthOnScreen(1100, 680, 3440, 1380) == 1100);
    CHECK(widthOnScreen(1100, 680, 1440, 600) == 970);   // too low
    CHECK(widthOnScreen(1100, 680, 1024, 715) == 1024);  // too narrow
    CHECK(widthOnScreen(1100, 680, 1024, 600) == 970);   // both
    CHECK(widthOnScreen(1100, 680, 640, 400) == 825);    // as narrow as it gets
    CHECK(widthOnScreen(825, 680, 640, 400) == 825);
}

TEST_CASE("opening the drawer keeps the app's window on the screen") {
    Panel panel;
    juce::DocumentWindow window("Rack Eight", juce::Colours::black, 0, false);
    window.setContentNonOwned(panel.editor.get(), true);
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    REQUIRE(display != nullptr);
    const auto screen = display->userBounds.toNearestInt();
    window.setTopLeftPosition(screen.getX() + 5, screen.getBottom() - window.getHeight() - 5);
    const int width = panel.editor->getWidth();
    panel.click("all_knobs");
    CHECK((screen.contains(window.getBounds()) || panel.editor->getWidth() == 825));
    CHECK(panel.editor->getHeight() == juce::roundToInt(panel.editor->getWidth() * 680 / 1100.0));
    if (screen.getHeight() > 720 && screen.getWidth() > 1110)
        CHECK(panel.editor->getWidth() == width);
    // Too tall for any screen: narrower, so that all of it can be seen.
    panel.click("all_knobs");
    panel.editor->setSize(2200, 556);
    panel.click("all_knobs");
    CHECK(window.getY() >= screen.getY());
    CHECK((window.getBottom() <= screen.getBottom() || panel.editor->getWidth() == 825));
    window.clearContentComponent();
}

TEST_CASE("with POWER off the rack is dark and its keys do nothing") {
    Panel panel;
    panel.rack.loadPatch(0);
    panel.wait(1);
    const int digits = panel.glowing("group_a");
    panel.after({"power"});
    CHECK(panel.glowing("display") == 0);
    CHECK(panel.glowing("group_a") < digits);
    for (const char* key : {"key5", "group", "edit", "write", "copy", "midi", "value", "escape", "bank"})
        panel.click(key);
    panel.part("dial").keyPressed(juce::KeyPress(juce::KeyPress::upKey));
    CHECK(panel.rack.slot() == 0);
    CHECK(panel.rack.patches().written() == 0);
    panel.click("power");
    CHECK(panel.display() == "Tune Up?, * 2 * * * 6 7 8");
}

TEST_CASE("clicking a button flips its setting, and clicking again flips it back") {
    OpenPanel panel;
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
    OpenPanel panel;
    for (const auto& [id, setting] : buttons())
        for (const float value : {0.0f, 1.0f}) {
            INFO(id);
            panel.set(setting, value);
            CHECK(dynamic_cast<juce::Button&>(panel.part(id)).getToggleState() == (value > 0.5f));
        }
}

TEST_CASE("every knob moves its own setting") {
    OpenPanel panel;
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
    OpenPanel panel;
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
    OpenPanel panel;
    auto parts = knobs();
    for (const auto& button : buttons())
        parts.push_back(button.first);
    parts.insert(parts.end(), kKeys.begin(), kKeys.end());
    parts.insert(parts.end(), {"dial", "all_knobs", "restore"});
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
    OpenPanel panel;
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
    OpenPanel panel;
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
    panel.wait(1);
    const int on = panel.glowing("display");
    CHECK(on > 500);
    panel.after({"power"});
    CHECK(panel.glowing("display") == 0);
    panel.after({"power"});
    CHECK(panel.glowing("display") == on);
    panel.set("od_on", 0);
    panel.wait(1);
    CHECK(panel.glowing("display") != on);  // the 3 becomes a star
}

TEST_CASE("the panel carries no Roland names") {
    OpenPanel panel;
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

TEST_CASE("a plugin does not offer to back up a real rack") {
    OpenPanel panel;
    CHECK(panel.find("real_rack") == nullptr);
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

TEST_CASE("the app offers to back up a real rack") {
    const juce::ScopedJuceInitialiser_GUI juce;
    juce::PropertySet settings;
    juce::StandalonePluginHolder app(&settings, false);
    Panel panel(dynamic_cast<RackProcessor&>(*app.processor));
    panel.click("all_knobs");
    panel.click("real_rack");
    auto* window = dynamic_cast<juce::DialogWindow*>(juce::Component::getCurrentlyModalComponent());
    REQUIRE(window != nullptr);
    CHECK(window->getName() == "Back up a real rack");
    CHECK(window->getContentComponent()->findChildWithID("go") != nullptr);
    window->exitModalState(0);
    delete window;
}

TEST_CASE("the app opens on A-1-1") {
    const juce::ScopedJuceInitialiser_GUI juce;
    juce::PropertySet settings;
    juce::StandalonePluginHolder app(&settings, false);
    auto& rack = dynamic_cast<RackProcessor&>(*app.processor);
    rack.loadPatch(9);
    rack.setMidi({3, false, 11, 64});
    auto* level = rack.params.getParameter("input_level");
    level->setValueNotifyingHost(level->convertTo0to1(-6.0f));
    app.savePluginState();
    rack.loadPatch(20);
    app.reloadPluginState();
    REQUIRE(rack.slot() == 9);
    Panel panel(rack);
    CHECK(rack.slot() == 0);
    CHECK(rack.current() == factoryPatches()[0]);
    CHECK(panel.get("input_level") == Approx(-6.0f));
    CHECK(rack.midi() == RackProcessor::Midi{3, false, 11, 64});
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
        panel.set("master_volume", 70);  // A-1-1 has it at 19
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
    for (const bool open : {false, true}) {
        INFO((open ? "open" : "closed"));
        Panel panel;
        if (open)
            panel.click("all_knobs");
        const int height = open ? 680 : 278;
        CHECK(panel.editor->getWidth() == 1100);
        CHECK(panel.editor->getHeight() == height);
        CHECK(panel.editor->isResizable());
        for (const int width : {825, 1100, 1650, 2200}) {
            INFO(width << " wide");
            auto* limits = panel.editor->getConstrainer();
            REQUIRE(limits != nullptr);
            limits->setBoundsForComponent(panel.editor.get(), {0, 0, width, 100}, false, false, false, true);
            CHECK(panel.editor->getWidth() == width);
            CHECK(panel.editor->getHeight() == Approx(width * height / 1100.0).margin(1));
            std::vector<const char*> parts{"input_level", "meter", "display", "digits", "group_a", "group_b", "dial"};
            parts.insert(parts.end(), kKeys.begin(), kKeys.end());
            std::vector<std::pair<const char*, const char*>> flips{
                {"power", "power"}, {"input_socket", "input_socket"}, {"output_socket", "output_socket"}};
            if (open) {
                parts = knobs();
                parts.push_back("restore");
                flips = buttons();
            }
            for (const auto& flip : flips)
                parts.push_back(flip.first);
            for (const char* id : parts) {
                INFO(id);
                auto& part = panel.part(id);
                CHECK(panel.editor->getLocalBounds().contains(
                    panel.editor->getLocalArea(&part, part.getLocalBounds())));
                const auto middle = part.getLocalBounds().getCentre();
                auto* top = panel.editor->getComponentAt(panel.editor->getLocalPoint(&part, middle));
                CHECK((top == &part || part.isParentOf(top)));
            }
            for (const auto& [id, setting] : flips) {
                const float before = panel.get(setting);
                panel.click(id);
                CHECK(panel.get(setting) == 1.0f - before);
            }
        }
        panel.editor->getConstrainer()->setBoundsForComponent(panel.editor.get(), {0, 0, 5000, 5000}, false, false,
                                                             false, true);
        CHECK(panel.editor->getWidth() == 2200);
    }
}
