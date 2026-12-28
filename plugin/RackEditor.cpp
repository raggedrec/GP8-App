#include "plugin/RackEditor.h"

#include "plugin/Branding.h"
#include "plugin/DotMatrix.h"
#include "plugin/FrontPanel.h"
#include "plugin/RealRackWindow.h"

#include <BinaryData.h>
#include <juce_audio_utils/juce_audio_utils.h>
// Needs the line above.
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <functional>
#include <vector>

namespace {

constexpr int kWidth = 1100;
constexpr int kRackHeight = 228, kClosedHeight = 278, kOpenHeight = 680;  // the strip and the drawer come below the rack
constexpr int kMeterWidth = 210;
constexpr int kFirstRow = 16, kRowHeight = 128, kFrameHeight = 106, kColumn = 88;  // in the drawer
constexpr int kRightCentre = 985;  // POWER, and the drawer's MASTER VOLUME
constexpr int kSwitchWidth = 40;
// How long RESTORE FACTORY PATCHES says something else, and how long it takes no answer, at 30 a second.
constexpr int kNoticeTicks = 150, kDeafTicks = 30;

// The effects' controls, in frames with one column for each control.
struct ControlPlace {
    const char *id, *name;  // the ID is that of the setting
    enum { dial, milliseconds, turbo, upDown } kind = dial;
};
struct Section {
    const char *title, *spoken, *on;  // as on the rack's lid, as a screen reader says it, and the setting that switches it
    int left, row;
    std::vector<ControlPlace> controls;
    int width = kColumn * static_cast<int>(controls.size());

    juce::Rectangle<int> frame() const {
        return {left, kFirstRow + row * kRowHeight, width, kFrameHeight};
    }
    static constexpr int kTitle = kSwitchWidth + 32;  // where the title starts, after the switch and the number
};
const std::vector<Section>& sections() {
    static const std::vector<Section> all{
        {"DYNAMIC FILTER", "Dynamic Filter", "df_on", 64, 0,
         {{"df_sens", "SENS"}, {"df_cutoff", "CUTOFF"}, {"df_q", "Q"}, {"df_up", "UP / DOWN", ControlPlace::upDown}}},
        {"COMPRESSOR", "Compressor", "cs_on", 430, 0, {{"cs_attack", "ATTACK"}, {"cs_sustain", "SUSTAIN"}}},
        {"OVER DRIVE", "Overdrive", "od_on", 620, 0,
         {{"od_tone", "TONE"}, {"od_drive", "DRIVE"}, {"od_turbo", "TURBO", ControlPlace::turbo}}},
        {"DISTORTION", "Distortion", "ds_on", 64, 1, {{"ds_tone", "TONE"}, {"ds_dist", "DIST"}}},
        {"PHASER", "Phaser", "ph_on", 254, 1,
         {{"ph_rate", "RATE"}, {"ph_depth", "DEPTH"}, {"ph_resonance", "RESONANCE"}}},
        {"EQUALIZER", "Equalizer", "eq_on", 532, 1,
         {{"eq_hi", "HI"}, {"eq_mid", "MID"}, {"eq_lo", "LO"}, {"eq_level", "OUT LEVEL"}}},
        {"DIGITAL DELAY", "Digital Delay", "dd_on", 64, 2,
         {{"dd_level", "E.LEVEL"}, {"dd_time", "D.TIME", ControlPlace::milliseconds}, {"dd_feedback", "F.BACK"}}},
        {"DIGITAL CHORUS", "Digital Chorus", "dc_on", 342, 2,
         {{"dc_rate", "RATE"}, {"dc_depth", "DEPTH"}, {"dc_level", "E.LEVEL"}, {"dc_predelay", "PRE DELAY"},
          {"dc_feedback", "F.BACK"}}, 542}};  // wider, so that it ends where the others do
    return all;
}

const juce::Colour kPanel(0xff141414), kLettering(0xffe8e6e0), kButtonLight(0xffffc400), kRed(0xffe03020),
    kGreen(0xff58c860);

// The lettering comes with the app, so the panel looks the same on every computer.
juce::Font lettering(float height, float spacing = 0.0f) {
    static const auto typeface =
        juce::Typeface::createSystemTypefaceFor(BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
    return juce::Font(juce::FontOptions(typeface).withHeight(height).withKerningFactor(spacing));
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::Slider::textBoxTextColourId, kLettering);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxHighlightColourId, kButtonLight.withAlpha(0.5f));
        setColour(juce::Label::backgroundWhenEditingColourId, juce::Colours::black);
        setColour(juce::Label::textWhenEditingColourId, juce::Colours::white);
        setColour(juce::TextEditor::focusedOutlineColourId, kButtonLight);
        setColour(juce::CaretComponent::caretColourId, kButtonLight);
    }

    juce::Label* createSliderTextBox(juce::Slider& slider) override {
        auto* box = LookAndFeel_V4::createSliderTextBox(slider);
        box->setFont(lettering(15.0f));
        return box;
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position, float startAngle,
                          float endAngle, juce::Slider& slider) override {
        const auto area = juce::Rectangle<int>(x, y, width, height).toFloat();
        const auto centre = area.getCentre();
        const float outer = juce::jmin(area.getWidth(), area.getHeight()) / 2.0f, radius = outer - 9.0f;
        for (int i = 0; i <= 10; ++i) {
            const float angle = startAngle + (endAngle - startAngle) * static_cast<float>(i) / 10.0f;
            g.setColour(kLettering.withAlpha(i % 5 == 0 ? 0.9f : 0.45f));
            g.drawLine({centre.getPointOnCircumference(outer - 5.0f, angle),
                        centre.getPointOnCircumference(outer - 0.5f, angle)},
                       1.4f);
        }
        const auto knob = juce::Rectangle<float>(radius * 2.0f, radius * 2.0f).withCentre(centre);
        const bool lifted = slider.isMouseOverOrDragging();
        g.setGradientFill({juce::Colour(lifted ? 0xff4a4a4a : 0xff404040), centre.x, knob.getY(),
                           juce::Colour(0xff1c1c1c), centre.x, knob.getBottom(), false});
        g.fillEllipse(knob);
        g.setColour(juce::Colours::black);
        g.drawEllipse(knob, 1.5f);
        g.setGradientFill({juce::Colour(0xff262626), centre.x, knob.getY(), juce::Colour(0xff323232), centre.x,
                           knob.getBottom(), false});
        g.fillEllipse(knob.reduced(radius * 0.2f));
        const float angle = startAngle + (endAngle - startAngle) * position;
        g.setColour(kLettering);
        g.drawLine({centre.getPointOnCircumference(radius * 0.38f, angle),
                    centre.getPointOnCircumference(radius * 0.92f, angle)},
                   3.0f);
    }

    int getSliderThumbRadius(juce::Slider&) override { return 9; }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float position, float, float,
                          juce::Slider::SliderStyle, juce::Slider& slider) override {
        const auto area = juce::Rectangle<int>(x, y, width, height).toFloat();
        const float middle = area.getCentreY();
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(area.withSizeKeepingCentre(area.getWidth(), 5.0f), 2.5f);
        g.setColour(kLettering.withAlpha(0.6f));  // the start value, 0 dB
        g.fillRect(area.getCentreX() - 0.75f, middle - 10.0f, 1.5f, 5.0f);
        g.fillRect(area.getCentreX() - 0.75f, middle + 5.0f, 1.5f, 5.0f);
        const auto thumb = juce::Rectangle<float>(12.0f, 22.0f).withCentre({position, middle});
        g.setColour(juce::Colour(slider.isMouseOverOrDragging() ? 0xff5a5a5a : 0xff4a4a4a));
        g.fillRoundedRectangle(thumb, 2.0f);
        g.setColour(juce::Colours::black);
        g.drawRoundedRectangle(thumb, 2.0f, 1.0f);
        g.setColour(kLettering);
        g.fillRect(juce::Rectangle<float>(1.6f, 16.0f).withCentre({position, middle}));
    }
};

// Double-click to type a number. (Alt-click to go back to the start value is built in.)
class Dial : public juce::Slider {
public:
    void mouseDoubleClick(const juce::MouseEvent&) override { showTextBox(); }
};

class PanelButton : public juce::Button {
public:
    PanelButton() : Button({}) {
        setClickingTogglesState(true);
        setMouseClickGrabsKeyboardFocus(false);  // RETURN would press it again, and the music program would not get it
    }
    std::function<void(juce::Graphics&, juce::Rectangle<float>, const PanelButton&)> draw;
    std::function<void()> touched = [] {};  // by hand. onClick also comes when a music program moves the setting
    void paintButton(juce::Graphics& g, bool, bool) override { draw(g, getLocalBounds().toFloat(), *this); }

protected:
    void internalClickCallback(const juce::ModifierKeys& keys) override {
        touched();
        Button::internalClickCallback(keys);
    }
};

// A rubber key.
void drawKey(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, juce::Colour colour, float height,
             const PanelButton& button) {
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    auto key = area.reduced(2.5f);
    if (button.isDown())
        key = key.translated(0.0f, 1.0f);
    g.setGradientFill({juce::Colour(button.isOver() ? 0xff464646 : 0xff3c3c3c), 0.0f, key.getY(), juce::Colour(0xff282828),
                       0.0f, key.getBottom(), false});
    g.fillRoundedRectangle(key, 3.0f);
    g.setColour(colour);
    g.setFont(lettering(height, 0.03f));
    g.drawText(text, key, juce::Justification::centred);
}

// An effect's switch in the drawer, with its light in it.
void drawSwitch(juce::Graphics& g, juce::Rectangle<float> area, bool on, bool over) {
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(on ? kButtonLight : juce::Colour(over ? 0xff383838 : 0xff282828));
    g.fillRoundedRectangle(area.reduced(2.0f), 3.0f);
    g.setColour(on ? juce::Colours::black : kLettering.withAlpha(0.7f));
    g.setFont(lettering(11.5f));
    g.drawText(on ? "ON" : "OFF", area, juce::Justification::centred);
}

// A rocker switch. "I" is on, "O" is off, and the pressed end sinks.
void drawRocker(juce::Graphics& g, juce::Rectangle<float> area, bool on, bool over) {
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    const auto rocker = area.reduced(5.0f);
    const auto top = rocker.withHeight(rocker.getHeight() / 2.0f), bottom = top.translated(0.0f, top.getHeight());
    const juce::Colour raised(over ? 0xff505050 : 0xff484848), sunk(over ? 0xff262626 : 0xff1e1e1e);
    g.setColour(on ? sunk : raised);
    g.fillRect(top);
    g.setColour(on ? raised : sunk);
    g.fillRect(bottom);
    g.setFont(lettering(15.0f));
    g.setColour(kLettering.withAlpha(on ? 1.0f : 0.5f));
    g.drawText("I", top, juce::Justification::centred);
    g.setColour(kLettering.withAlpha(on ? 0.5f : 1.0f));
    g.drawText("O", bottom, juce::Justification::centred);
}

// Two words, side by side or one above the other. The chosen one is lit.
void drawChoice(juce::Graphics& g, juce::Rectangle<float> area, const std::array<const char*, 2>& words, size_t chosen,
                bool stacked, bool over) {
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    area = area.reduced(3.0f);
    for (const size_t i : {0u, 1u}) {
        auto rest = area;
        auto cell = stacked ? rest.removeFromTop(area.getHeight() / 2.0f) : rest.removeFromLeft(area.getWidth() / 2.0f);
        if (i == 1)
            cell = rest;
        cell = stacked ? cell.reduced(0.0f, 1.0f) : cell.reduced(1.0f, 0.0f);
        g.setColour(i == chosen ? kLettering : juce::Colour(over ? 0xff383838 : 0xff282828));
        g.fillRoundedRectangle(cell, 2.5f);
        g.setColour(i == chosen ? juce::Colours::black : kLettering.withAlpha(0.7f));
        g.setFont(lettering(stacked ? 13.0f : 14.0f));
        g.drawText(words[i], cell, juce::Justification::centred);
    }
}

// How hard the guitar hits the rack.
class Meter : public juce::Component {
public:
    static constexpr float kFloorDb = -60.0f, kHotDb = -3.0f;

    Meter() { setOpaque(true); }
    void show(float newDb) {
        const int now = lights(newDb);
        if (std::exchange(lit, now) != now)
            repaint();
    }
    static float position(float db) { return juce::jlimit(0.0f, 1.0f, 1.0f - db / kFloorDb); }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff060606));
        const float step = static_cast<float>(getWidth()) / kLights;
        for (int i = 0; i < kLights; ++i) {
            const float db = kFloorDb * (1.0f - static_cast<float>(i) / kLights);
            const auto colour = db >= kHotDb ? kRed : kGreen;
            g.setColour(i < lit ? colour : colour.withMultipliedBrightness(0.22f));
            g.fillRect(step * static_cast<float>(i) + 0.5f, 2.0f, step - 1.0f, static_cast<float>(getHeight()) - 4.0f);
        }
    }

private:
    static constexpr int kLights = 60;  // one for each dB
    static int lights(float db) { return juce::roundToInt(std::ceil(position(db) * kLights)); }
    int lit = 0;
};

// BANK and NUMBER in green, each with a point. 0 is dark.
class Digits : public juce::Component {
public:
    struct Shown {
        int bank = 0, number = 0;
        bool firstPoint = false, secondPoint = false;
        bool operator==(const Shown&) const = default;
    };

    Digits() { setOpaque(true); }
    void show(Shown now) {
        if (std::exchange(shown, now) != now)
            repaint();
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff060a07));
        auto area = getLocalBounds().toFloat();
        const auto left = area.removeFromLeft(area.getWidth() / 2.0f);
        drawDigit(g, left, shown.bank, shown.firstPoint);
        drawDigit(g, area, shown.number, shown.secondPoint);
    }

private:
    static void drawDigit(juce::Graphics& g, juce::Rectangle<float> cell, int digit, bool point) {
        // The segments that are lit for 1 to 8: top, upper right, lower right, bottom, lower left, upper left, middle.
        static constexpr std::array<int, 9> kLit{0x00, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F};
        const juce::Colour lit(0xff4dff7c), dark(0xff10261a);
        const float w = 17.0f, h = 17.0f, gap = 1.6f;  // of one segment
        const auto middle = cell.getCentre().translated(-3.0f, 0.0f);
        const std::array<juce::Line<float>, 7> segments{{{-w / 2 + gap, -h, w / 2 - gap, -h},
                                                         {w / 2, -h + gap, w / 2, -gap},
                                                         {w / 2, gap, w / 2, h - gap},
                                                         {-w / 2 + gap, h, w / 2 - gap, h},
                                                         {-w / 2, gap, -w / 2, h - gap},
                                                         {-w / 2, -h + gap, -w / 2, -gap},
                                                         {-w / 2 + gap, 0.0f, w / 2 - gap, 0.0f}}};
        const auto slant = juce::AffineTransform::shear(-0.12f, 0.0f).translated(middle);
        for (size_t i = 0; i < segments.size(); ++i) {
            juce::Path path;
            path.addLineSegment(segments[i], 4.2f);
            g.setColour((kLit[static_cast<size_t>(digit)] >> i & 1) != 0 ? lit : dark);
            g.fillPath(path, slant);
        }
        g.setColour(point ? lit : dark);
        g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre(middle.translated(w / 2 + 6.5f, h)));
    }
    Shown shown;
};

// A or B, with a yellow light under it.
class Lamp : public juce::Component {
public:
    explicit Lamp(const char* name) : letter(name) {}
    void show(bool on) {
        if (std::exchange(lit, on) != on)
            repaint();
    }
    void paint(juce::Graphics& g) override {
        const auto area = getLocalBounds().toFloat();
        g.setColour(kLettering);
        g.setFont(lettering(14.0f));
        g.drawText(letter, area.withHeight(18.0f), juce::Justification::centred);
        const auto light = juce::Rectangle<float>(11.0f, 11.0f).withCentre({area.getCentreX(), area.getBottom() - 13.0f});
        if (lit) {
            g.setColour(kButtonLight.withAlpha(0.2f));
            g.fillEllipse(light.expanded(5.0f));
        }
        g.setColour(lit ? kButtonLight : juce::Colour(0xff3d3208));
        g.fillEllipse(light);
        g.setColour(juce::Colours::black);
        g.drawEllipse(light, 1.0f);
    }

private:
    juce::String letter;
    bool lit = false;
};

// Turns without end. It only says how far it was turned.
class EndlessDial : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void(int steps, bool fast)> turned = [](int, bool) {};

    EndlessDial() { setWantsKeyboardFocus(true); }

    void mouseDown(const juce::MouseEvent& e) override {
        rest = 0.0f;
        last = e.position;
        grip = middle().getDistanceFrom(last);
        round = grip > radius() * 0.75f;
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        float pixels = last.y - e.position.y;
        if (round) {  // along the edge
            const float swept = middle().getAngleToPoint(e.position) - middle().getAngleToPoint(last);
            pixels = grip * std::remainder(swept, juce::MathConstants<float>::twoPi);
        }
        last = e.position;
        move(pixels, e.eventTime);
    }
    void mouseUp(const juce::MouseEvent&) override { rest = 0.0f; }  // the wheel starts afresh
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
        const float up = wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
        if (wheel.isInertial || up == 0.0f)
            return;
        wheel.isSmooth ? move(up * 512.0f, e.eventTime)  // JUCE counts 512 pixels as 1
                       : turn(up > 0.0f ? 1 : -1, e.eventTime);
    }
    bool keyPressed(const juce::KeyPress& key) override {
        const bool more = key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey;
        if (!more && key != juce::KeyPress::downKey && key != juce::KeyPress::leftKey)
            return false;
        turn(more ? 1 : -1, juce::Time::getCurrentTime());
        return true;
    }
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider);
    }

    void paint(juce::Graphics& g) override {
        const auto knob = juce::Rectangle<float>(radius() * 2.0f, radius() * 2.0f).withCentre(middle()).reduced(2.0f);
        g.setGradientFill({juce::Colour(isMouseOverOrDragging() ? 0xff4a4a4a : 0xff404040), middle().x, knob.getY(),
                           juce::Colour(0xff181818), middle().x, knob.getBottom(), false});
        g.fillEllipse(knob);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        for (int i = 0; i < 40; ++i) {  // the grip
            const float at = angle + juce::MathConstants<float>::twoPi * static_cast<float>(i) / 40.0f;
            g.drawLine({middle().getPointOnCircumference(radius() - 7.0f, at),
                        middle().getPointOnCircumference(radius() - 2.5f, at)},
                       1.5f);
        }
        const auto top = knob.reduced(8.0f);
        g.setGradientFill({juce::Colour(0xff2a2a2a), middle().x, top.getY(), juce::Colour(0xff383838), middle().x,
                           top.getBottom(), false});
        g.fillEllipse(top);
        const auto dent = juce::Rectangle<float>(15.0f, 15.0f)
                              .withCentre(middle().getPointOnCircumference(radius() * 0.52f, angle));
        g.setGradientFill({juce::Colour(0xff121212), dent.getX(), dent.getY(), juce::Colour(0xff4a4a4a), dent.getX(),
                           dent.getBottom(), false});
        g.fillEllipse(dent);
        g.setColour(hasKeyboardFocus(false) ? kButtonLight : juce::Colours::black);
        g.drawEllipse(knob, 1.5f);
    }

private:
    static constexpr float kPixelsPerStep = 4.0f, kFastSteps = 20.0f;  // a second

    juce::Point<float> middle() const { return getLocalBounds().toFloat().getCentre(); }
    float radius() const { return static_cast<float>(getWidth()) / 2.0f; }
    void move(float pixels, juce::Time when) {
        rest += pixels / kPixelsPerStep;
        const int steps = static_cast<int>(rest);
        rest -= static_cast<float>(steps);
        if (steps != 0)
            turn(steps, when);
    }
    void turn(int steps, juce::Time when) {
        constexpr float memory = 0.15f;  // seconds, so that two quick steps by chance are not yet fast
        const auto since = static_cast<float>(std::max(0.0, (when - lastTurn).inSeconds()));
        speed = speed * std::exp(-since / memory) + static_cast<float>(std::abs(steps)) / memory;
        lastTurn = when;
        angle = std::remainder(angle + static_cast<float>(steps) * kPixelsPerStep / radius(),
                               juce::MathConstants<float>::twoPi);
        repaint();
        turned(steps, speed > kFastSteps);
    }

    juce::Point<float> last;
    float rest = 0.0f, grip = 0.0f, speed = 0.0f, angle = 0.7f;
    bool round = false;
    juce::Time lastTurn;
};

// Brushed black metal, rack ears with screws, and the lines between the sections. Drawn once, then kept as a picture.
class Metalwork : public juce::Component {
public:
    Metalwork() {
        setOpaque(true);
        setInterceptsMouseClicks(false, false);
        setBufferedToImage(true);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(kPanel);
        juce::Random random(8);
        for (float y = 0.0f; y < kOpenHeight; y += 0.5f) {
            g.setColour((random.nextBool() ? juce::Colours::white : juce::Colours::black)
                            .withAlpha(random.nextFloat() * 0.055f));
            g.fillRect(0.0f, y, static_cast<float>(kWidth), 0.5f);
        }
        g.setGradientFill({juce::Colours::white.withAlpha(0.05f), 0.0f, 0.0f, juce::Colours::black.withAlpha(0.15f),
                           0.0f, static_cast<float>(kRackHeight), false});
        g.fillRect(0, 0, kWidth, kRackHeight);

        g.setColour(juce::Colour(0xff0b0b0b));
        g.fillRect(0, kRackHeight, kWidth, kClosedHeight - kRackHeight);
        g.setColour(juce::Colours::black);
        for (const int x : {46, kWidth - 47})
            g.fillRect(x, 0, 1, kRackHeight);
        g.setColour(juce::Colours::white.withAlpha(0.09f));
        for (const int x : {47, kWidth - 46})
            g.fillRect(x, 0, 1, kRackHeight);
        g.fillRect(0, 0, kWidth, 1);
        g.fillRect(0, kRackHeight, kWidth, 1);
        g.fillRect(0, kClosedHeight, kWidth, 1);

        float turn = 0.4f;
        for (const float x : {23.0f, kWidth - 23.0f})
            for (const float y : {28.0f, kRackHeight - 28.0f})
                drawScrew(g, {x, y}, turn += 0.9f);

        // The window in front of the display and the list of effects.
        const juce::Rectangle<float> window(440.0f, 16.0f, 486.0f, 102.0f);
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(window, 5.0f);
        g.setColour(juce::Colour(0xff1a0505));
        g.fillRoundedRectangle(window.reduced(5.0f).withLeft(560.0f), 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawRoundedRectangle(window, 5.0f, 1.0f);

        // The guitar's socket. It is only for show.
        const auto jack = juce::Rectangle<float>(42.0f, 42.0f).withCentre({84.0f, 175.0f});
        g.setGradientFill({juce::Colour(0xff8c8c8c), jack.getTopLeft(), juce::Colour(0xff3c3c3c), jack.getBottomRight(), false});
        g.fillEllipse(jack);
        g.setColour(juce::Colour(0xff202020));
        g.fillEllipse(jack.reduced(5.0f));
        g.setColour(juce::Colours::black);
        g.fillEllipse(jack.reduced(12.0f));

        // A line around each effect's controls, open where its name goes.
        g.setColour(kLettering.withAlpha(0.55f));
        for (const auto& section : sections()) {
            const auto frame = section.frame().translated(0, kClosedHeight).toFloat();
            const float name = juce::GlyphArrangement::getStringWidth(lettering(12.0f, 0.04f), section.title);
            juce::Path line;
            line.startNewSubPath(frame.getX() + Section::kTitle + name + 6.0f, frame.getY());
            line.lineTo(frame.getTopRight());
            line.lineTo(frame.getBottomRight());
            line.lineTo(frame.getBottomLeft());
            line.lineTo(frame.getTopLeft());
            line.lineTo(frame.getX() + 6.0f, frame.getY());
            g.strokePath(line, juce::PathStrokeType(1.2f));
        }
    }

private:
    static void drawScrew(juce::Graphics& g, juce::Point<float> centre, float turn) {
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(juce::Rectangle<float>(34.0f, 22.0f).withCentre(centre), 11.0f);
        const auto head = juce::Rectangle<float>(19.0f, 19.0f).withCentre(centre);
        g.setGradientFill({juce::Colour(0xffa8a8a8), head.getTopLeft(), juce::Colour(0xff4c4c4c), head.getBottomRight(),
                           false});
        g.fillEllipse(head);
        juce::Path cross;
        cross.addRectangle(-5.5f, -1.2f, 11.0f, 2.4f);
        cross.addRectangle(-1.2f, -5.5f, 2.4f, 11.0f);
        g.setColour(juce::Colour(0xff1a1a1a));
        g.fillPath(cross, juce::AffineTransform::rotation(turn).translated(centre));
    }
};

juce::StandalonePluginHolder* appAround(const RackProcessor& rack) {
    return rack.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? juce::StandalonePluginHolder::getInstance()
                                                                            : nullptr;
}

// The app opens on A-1-1 every time, as the rack does. The inputs, OUTPUT and the MIDI settings stay as they were.
RackProcessor& atLaunch(RackProcessor& rack) {
    if (appAround(rack) != nullptr)
        rack.loadPatch(0);
    return rack;
}

}  // namespace

class RackEditor::Face : public juce::Component, public juce::Timer {
public:
    std::function<void(int height)> shapeChanged = [](int) {};

    explicit Face(RackProcessor& processor) : rack(atLaunch(processor)) {
        setLookAndFeel(&look);
        setSize(kWidth, kClosedHeight);
        addAndMakeVisible(metalwork);
        metalwork.setBounds(0, 0, kWidth, kOpenHeight);
        addRack();
        addStrip();
        addDrawer();
        show();
        startTimerHz(30);
    }

    ~Face() override { setLookAndFeel(nullptr); }

    void timerCallback() override {
        meter.show(rack.inputPeakDb());
        front.tick();
        if (noticeTicks > 0 && --noticeTicks == 0)
            restoreSays("RESTORE FACTORY PATCHES", 0);
        ++ticks;
        show();
    }

private:
    void addPart(juce::Component& part, const juce::String& id, juce::Rectangle<int> bounds) {
        part.setComponentID(id);
        part.setBounds(bounds);
        parent->addAndMakeVisible(part);
    }

    // "name" is what a screen reader says.
    void addButton(PanelButton& button, const juce::String& id, const juce::String& name, const juce::String& tip,
                   juce::Rectangle<int> bounds) {
        addPart(button, id, bounds);
        button.setTitle(name);
        button.setTooltip(tip);
    }

    void addLettering(const juce::String& text, juce::Rectangle<int> bounds, float height, float spacing,
                      juce::Justification place = juce::Justification::centredLeft) {
        auto label = std::make_unique<juce::Label>(juce::String(), text);
        label->setFont(lettering(height, spacing));
        label->setJustificationType(place);
        label->setBorderSize({});
        label->setMinimumHorizontalScale(1.0f);
        label->setColour(juce::Label::textColourId, kLettering);
        label->setInterceptsMouseClicks(false, false);
        label->setBounds(bounds);
        parent->addAndMakeVisible(*label);
        labels.push_back(std::move(label));
    }

    void link(juce::Slider& slider, const char* id) {
        sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(rack.params, id, slider));
    }
    void link(juce::Button& button, const char* id) {
        buttonLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(rack.params, id, button));
    }

    void addRack() {
        const auto centred = juce::Justification::centred;
        addLettering(juce::String(branding::kProductName).toUpperCase(), {60, 18, 190, 28}, 25.0f, 0.02f);
        addLettering(branding::kSubtitle, {60, 46, 190, 14}, 11.0f, 0.04f);
        addLettering("INPUT", {113, 167, 50, 16}, 12.0f, 0.04f);

        addLettering("GROUP", {258, 20, 60, 16}, 12.0f, 0.04f, centred);
        addPart(groupA, "group_a", {262, 44, 26, 50});
        addPart(groupB, "group_b", {288, 44, 26, 50});
        addLettering("BANK", {332, 20, 48, 16}, 12.0f, 0.04f, centred);
        addLettering("NUMBER", {372, 20, 60, 16}, 12.0f, 0.04f, centred);
        addPart(digits, "digits", {334, 42, 90, 56});
        for (size_t i = 0; i < sections().size(); ++i)
            addLettering(juce::String(i + 1) + ". " + sections()[i].title, {451, 23 + static_cast<int>(i) * 11, 108, 11}, 9.6f,
                         0.02f);
        addPart(display, "display", {572, 34, 342, 66});
        display.setTitle("Display");

        addLettering("POWER", {kRightCentre - 50, 26, 100, 16}, 12.0f, 0.04f, centred);
        addButton(power, "power", "Power", "Power. Off passes the guitar straight through", {kRightCentre - 35, 46, 70, 62});
        power.draw = [](auto& g, auto area, auto& b) { drawRocker(g, area, b.getToggleState(), b.isOver()); };
        link(power, "power");

        addKeys();
        addPart(dial, "dial", {800, 129, 90, 90});
        dial.setTitle("Dial");
        dial.setTooltip("Drag up or down, or drag its edge round. The wheel and the arrow keys turn it too");
        dial.turned = [this](int steps, bool fast) {
            front.turn(steps, fast);
            show();
        };
    }

    void addKeys() {
        struct KeyPlace {
            FrontPanel::Key key;
            const char *id, *text, *name, *tip;
        };
        using Key = FrontPanel::Key;
        static constexpr const char* choose = "Chooses a patch. After BANK, a bank. In Value, switches an effect";
        static const std::array<KeyPlace, 16> places{{
            {Key::edit, "edit", "EDIT", "Edit", "Then the dial goes through everything in the patch"},
            {Key::value, "value", "VALUE", "Value", "In Edit and MIDI: the dial changes what the display shows"},
            {Key::midi, "midi", "MIDI", "MIDI", "The channel, and which pedals do what"},
            {Key::group, "group", "GROUP", "Group", "Goes from group A to B and back"},
            {Key::write, "write", "WRITE", "Write", "In Edit: stores your changes. In Copy: stores the copy"},
            {Key::escape, "escape", "ESCAPE", "Escape", "Goes back without your changes"},
            {Key::copy, "copy", "COPY", "Copy", "Then choose a place, and WRITE stores this sound there"},
            {Key::bank, "bank", "BANK", "Bank", "Then 1 to 8 choose a bank"},
            {Key::n1, "key1", "1", "Key one", choose},
            {Key::n2, "key2", "2", "Key two", choose},
            {Key::n3, "key3", "3", "Key three", choose},
            {Key::n4, "key4", "4", "Key four", choose},
            {Key::n5, "key5", "5", "Key five", choose},
            {Key::n6, "key6", "6", "Key six", choose},
            {Key::n7, "key7", "7 <", "Key seven", "Chooses a patch. In NAME EDIT, moves to the letter before"},
            {Key::n8, "key8", "8 >", "Key eight", "Chooses a patch. In NAME EDIT, moves to the next letter"},
        }};
        for (size_t i = 0; i < places.size(); ++i) {
            const auto& place = places[i];
            const int column = static_cast<int>(i % 4), row = static_cast<int>(i / 4 % 2);
            const bool number = i >= 8;
            auto& button = keys[i];
            addButton(button, place.id, place.name, place.tip,
                      {number ? 502 + column * 60 : 200 + column * 68, 131 + row * 45, number ? 56 : 64, 42});
            button.setClickingTogglesState(false);
            button.setTriggeredOnMouseDown(true);
            button.draw = [&place, number](auto& g, auto area, auto& b) {
                drawKey(g, area, place.text, place.key == Key::write ? kRed.brighter(0.25f) : kLettering,
                        number ? 18.0f : 13.0f, b);
            };
            button.touched = [this, &place] {
                front.press(place.key);
                show();
            };
        }
    }

    // What belongs to the computer, not to the patch.
    void addStrip() {
        addLettering("INPUT", {20, 245, 44, 16}, 12.0f, 0.04f);
        addButton(socket, "input_socket", "Input socket",
                  "The input your guitar is plugged into. In a music program, 1 is the left side of the track and 2 the right",
                  {64, 239, 58, 28});
        socket.draw = [](auto& g, auto area, auto& b) {
            drawChoice(g, area, {"1", "2"}, b.getToggleState() ? 1 : 0, false, b.isOver());
        };
        link(socket, "input_socket");
        addLettering("INPUT LEVEL", {140, 245, 84, 16}, 12.0f, 0.04f);
        addPart(inputLevel, "input_level", {224, 238, 208, 30});
        inputLevel.setTitle("Input level");
        inputLevel.setSliderStyle(juce::Slider::LinearHorizontal);
        inputLevel.setTextBoxStyle(juce::Slider::TextBoxRight, false, 66, 22);
        inputLevel.setTooltip("How hard the guitar hits the rack. Hard strums should reach about -12");
        link(inputLevel, "input_level");
        inputLevel.setTextValueSuffix(" dB");
        constexpr int meterLeft = 446;
        addPart(meter, "meter", {meterLeft, 239, kMeterWidth, 16});
        for (const int db : {-60, -48, -36, -24, -12, 0})
            addLettering(juce::String(db),
                         {meterLeft - 20 + juce::roundToInt(kMeterWidth * Meter::position(static_cast<float>(db))), 257, 40, 14},
                         10.5f, 0.0f, juce::Justification::centred);

        addLettering("OUTPUT", {676, 245, 52, 16}, 12.0f, 0.04f);
        addButton(output, "output_socket", "Output socket",
                  "NORMAL is for a guitar amplifier. LINE OUT sounds like one, for headphones, speakers and recording",
                  {730, 239, 158, 28});
        output.draw = [](auto& g, auto area, auto& b) {
            drawChoice(g, area, {"NORMAL", "LINE OUT"}, b.getToggleState() ? 1 : 0, false, b.isOver());
        };
        link(output, "output_socket");
        addMuteButton();

        addButton(allKnobs, "all_knobs", "All knobs", "Shows every control of the patch at once", {982, 239, 100, 28});
        allKnobs.draw = [](auto& g, auto area, auto& b) {
            g.setColour(juce::Colour(b.isOver() ? 0xff383838 : 0xff282828));
            g.fillRoundedRectangle(area, 4.0f);
            g.setColour(kLettering);
            g.setFont(lettering(12.0f, 0.02f));
            g.drawText("ALL KNOBS", area.withTrimmedLeft(9.0f), juce::Justification::centredLeft);
            const float x = area.getRight() - 13.0f, y = area.getCentreY(), way = b.getToggleState() ? -3.0f : 3.0f;
            juce::Path arrow;
            arrow.addTriangle(x - 4.5f, y - way, x + 4.5f, y - way, x, y + way);
            g.fillPath(arrow);
        };
        allKnobs.onClick = [this] {
            const bool open = allKnobs.getToggleState();
            drawer.setVisible(open);
            setSize(kWidth, open ? kOpenHeight : kClosedHeight);
            shapeChanged(getHeight());
        };
    }

    // Only the app has this. It starts muted every time, so an open microphone and speakers cannot howl.
    void addMuteButton() {
        auto* app = appAround(rack);
        if (app == nullptr)
            return;
        app->getMuteInputValue().setValue(true);
        app->processorHasPotentialFeedbackLoop = false;  // hides JUCE's own warning bar. This button replaces it
        addButton(mute, "mute", "Mute", "Muted: the guitar is silent. Click to play", {898, 239, 74, 28});
        mute.getToggleStateValue().referTo(app->getMuteInputValue());
        mute.draw = [](auto& g, auto area, auto& b) {
            const bool muted = b.getToggleState();
            area = area.reduced(1.0f);
            g.setColour(muted ? kRed.darker(b.isOver() ? 0.15f : 0.3f) : juce::Colour(b.isOver() ? 0xff303030 : 0xff242424));
            g.fillRoundedRectangle(area, 4.0f);
            g.setColour(muted ? kRed.brighter(0.2f) : kGreen);
            g.drawRoundedRectangle(area, 4.0f, 1.2f);
            g.setColour(muted ? juce::Colours::white : kGreen);
            g.setFont(lettering(14.0f, 0.04f));
            g.drawText(muted ? "MUTED" : "LIVE", area, juce::Justification::centred);
        };
    }

    void addDrawer() {
        addChildComponent(drawer);
        drawer.setBounds(0, kClosedHeight, kWidth, kOpenHeight - kClosedHeight);
        drawer.setInterceptsMouseClicks(false, true);
        parent = &drawer;
        for (const auto& section : sections())
            addSection(section);
        addKnob("master_volume", "MASTER VOLUME", kRightCentre, kFirstRow, "MASTER VOLUME");
        addButton(restore, "restore", "Restore factory patches", "Puts back all 128. A copy of your own stays on the computer",
                  {kRightCentre - 74, kFirstRow + 2 * kRowHeight + 34, 148, 46});
        drawPlain(restore);
        restore.onClick = [this] { restoreClicked(); };
        restoreSays("RESTORE FACTORY PATCHES", 0);
        addRealRackButton();
    }

    // Only the app has this. Not every music program passes such messages on.
    void addRealRackButton() {
        auto* app = appAround(rack);
        if (app == nullptr)
            return;
        addButton(realRack, "real_rack", "Back up a real rack", "Copies all 128 patches from the rack to this computer, over MIDI",
                  {kRightCentre - 74, kFirstRow + kRowHeight + 34, 148, 46});
        drawPlain(realRack);
        realRack.setButtonText("BACK UP A REAL RACK");
        realRack.onClick = [this, app] {
            juce::DialogWindow::LaunchOptions window;
            window.content.setOwned(new RealRackWindow(computersPorts(app->deviceManager),
                                                       PatchBank::file().getSiblingFile("Real rack")));
            window.dialogTitle = "Back up a real rack";
            window.dialogBackgroundColour = window.content->findColour(juce::ResizableWindow::backgroundColourId);
            window.componentToCentreAround = this;
            window.useNativeTitleBar = true;
            window.resizable = false;
            window.launchAsync();
        };
    }

    static void drawPlain(PanelButton& button) {
        button.setClickingTogglesState(false);
        button.draw = [](auto& g, auto area, auto& b) {
            g.setColour(juce::Colour(b.isOver() ? 0xff383838 : 0xff282828));
            g.fillRoundedRectangle(area, 4.0f);
            g.setColour(kLettering);
            g.setFont(lettering(12.0f, 0.03f));
            g.drawFittedText(b.getButtonText(), area.toNearestInt().reduced(14, 4), juce::Justification::centred, 2, 1.0f);
        };
    }

    void addSection(const Section& section) {
        const auto frame = section.frame();
        auto& on = *switches.emplace_back(std::make_unique<PanelButton>());
        addButton(on, section.on, section.spoken, juce::String(section.spoken) + " on or off",
                  {frame.getX() + 12, frame.getY() - 10, kSwitchWidth, 20});
        on.draw = [](auto& g, auto area, auto& b) { drawSwitch(g, area, b.getToggleState(), b.isOver()); };
        on.touched = [this] { front.openEffects(); };
        link(on, section.on);
        addLettering(juce::String(&section - sections().data() + 1),
                     {frame.getX() + Section::kTitle - 14, frame.getY() - 8, 12, 16}, 12.0f, 0.04f);
        addLettering(section.title, {frame.getX() + Section::kTitle, frame.getY() - 8, 140, 16}, 12.0f, 0.04f);

        const int columns = static_cast<int>(section.controls.size());
        int column = 0;
        for (const auto& control : section.controls) {
            const int centre = frame.getX() + frame.getWidth() * (2 * column++ + 1) / (2 * columns);
            const auto spoken = juce::String(section.spoken) + " " + control.name;
            if (control.kind == ControlPlace::dial || control.kind == ControlPlace::milliseconds)
                addKnob(control.id, control.name, centre, frame.getY(), spoken,
                        control.kind == ControlPlace::milliseconds ? " ms" : "");
            else
                addSwitch(control, centre, frame.getY(), spoken);
        }
    }

    // Whoever moves a control here can store or drop it on the rack, so the rack opens the control's page.
    void openPage(const char* id) {
        for (size_t i = 0; i < kControls.size(); ++i)
            if (juce::StringRef(kControls[i].id) == juce::StringRef(id))
                front.open(static_cast<int>(i));
    }

    void addKnob(const char* id, const char* name, int centre, int top, const juce::String& spoken,
                 const char* unitName = "") {
        auto& knob = *knobs.emplace_back(std::make_unique<Dial>());
        addLettering(name, {centre - 60, top + 10, 120, 16}, 12.0f, 0.04f, juce::Justification::centred);
        addPart(knob, id, {centre - 40, top + 26, 80, 78});
        knob.setTitle(spoken);
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 18);
        if (*unitName != 0) {
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
            knob.setTextValueSuffix(unitName);
        }
        knob.setTooltip("Drag to turn. Double-click to type a number. Alt-click to reset");
        knob.onDragStart = [this, id] { openPage(id); };  // also for the wheel, for typing and for a screen reader
        link(knob, id);
    }

    void addSwitch(const ControlPlace& control, int centre, int top, const juce::String& spoken) {
        auto& button = *switches.emplace_back(std::make_unique<PanelButton>());
        addLettering(control.name, {centre - 44, top + 10, 88, 16}, 12.0f, 0.04f, juce::Justification::centred);
        const bool turbo = control.kind == ControlPlace::turbo;
        addButton(button, control.id, spoken,
                  turbo ? "Turbo switches to a second, stronger overdrive circuit"
                        : "Which way the filter moves when you play harder",
                  {centre - 28, top + 34, 56, 58});
        button.draw = [turbo](auto& g, auto area, auto& b) {
            const auto words = turbo ? std::array<const char*, 2>{"ON", "OFF"} : std::array<const char*, 2>{"UP", "DOWN"};
            drawChoice(g, area, words, b.getToggleState() ? 0 : 1, true, b.isOver());
        };
        button.touched = [this, id = control.id] { openPage(id); };
        link(button, control.id);
    }

    void restoreSays(const juce::String& text, int forTicks) {
        restore.setButtonText(text);
        restore.setDescription(text);
        restore.repaint();
        noticeTicks = forTicks;
        if (forTicks == 0)
            sure = false;
    }

    // The first click asks, and only a second one soon after does it. A double-click is no answer.
    void restoreClicked() {
        if (sure && noticeTicks > kNoticeTicks - kDeafTicks)
            return;
        auto& bank = rack.patches();
        if (!std::exchange(sure, false)) {
            const int own = bank.written();
            sure = own > 0;
            restoreSays(own > 0 ? "SURE? " + juce::String(own) + " WILL GO" : "NOTHING TO DO", kNoticeTicks);
            return;
        }
        if (const auto done = bank.restoreFactory(); done.failed()) {
            restoreSays(done.getErrorMessage(), kNoticeTicks);
            return;
        }
        restoreSays("RESTORE FACTORY PATCHES", 0);
        rack.loadPatch(rack.slot());
    }

    void show() {
        const auto view = front.view();
        if (std::exchange(shown, view) != view)
            ticks = 0;  // what has just changed is lit first
        const bool dark = ticks / 8 % 2 != 0;  // about twice a second
        display.setLines(view.lines, view.flashFrom, dark ? view.flashLength : 0);
        display.setDescription(readable(view.lines[0]).trimEnd() + ", " + readable(view.lines[1]).trimEnd());
        digits.show({view.bankFlashes && dark ? 0 : view.bank, view.number, view.firstPoint, view.secondPoint});
        groupA.show(view.group == 'A');
        groupB.show(view.group == 'B');
    }

    RackProcessor& rack;
    FrontPanel front{rack};
    FrontPanel::View shown;
    int ticks = 0, noticeTicks = 0;
    bool sure = false;

    Look look;
    Metalwork metalwork;
    juce::Component drawer, *parent = this;  // where new parts go
    DotMatrix display;
    Digits digits;
    Lamp groupA{"A"}, groupB{"B"};
    EndlessDial dial;
    std::array<PanelButton, 16> keys;
    PanelButton power, socket, output, mute, allKnobs, restore, realRack;
    std::vector<std::unique_ptr<PanelButton>> switches;
    Dial inputLevel;
    std::vector<std::unique_ptr<Dial>> knobs;
    Meter meter;
    std::vector<std::unique_ptr<juce::Label>> labels;
    juce::TooltipWindow tooltips{this, 900};
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
};

RackEditor::RackEditor(RackProcessor& rack) : AudioProcessorEditor(rack), face(std::make_unique<Face>(rack)) {
    addAndMakeVisible(*face);
    face->shapeChanged = [this](int height) { setShape(height); };
    setSize(kWidth, kClosedHeight);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kClosedHeight * 3 / 4, kWidth * 2, kClosedHeight * 2);
    setShape(kClosedHeight);
}

RackEditor::~RackEditor() = default;

int widthOnScreen(int width, int height, int roomAcross, int roomDown) {
    return std::max(kWidth * 3 / 4, std::min({width, roomAcross, roomDown * kWidth / height}));
}

void RackEditor::setShape(int height) {
    auto& limits = *getConstrainer();
    limits.setSizeLimits(kWidth * 3 / 4, height * 3 / 4, kWidth * 2, height * 2);
    limits.setFixedAspectRatio(static_cast<double>(kWidth) / height);
    const auto fit = [this, height](int width) {
        setSize(width, juce::roundToInt(width * height / static_cast<double>(kWidth)));
    };
    fit(getWidth());

    // In the app the window is ours, and has to stay on the screen.
    auto* window = findParentComponentOfClass<juce::DocumentWindow>();
    if (window == nullptr)
        return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
    if (display == nullptr)
        return;
    const auto screen = display->userBounds.toNearestInt();
    fit(widthOnScreen(getWidth(), height, screen.getWidth() - (window->getWidth() - getWidth()),
                      screen.getHeight() - (window->getHeight() - getHeight())));
    window->setTopLeftPosition(window->getBounds().constrainedWithin(screen).getPosition());
}

void RackEditor::resized() {
    face->setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth));
}
