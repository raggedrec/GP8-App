#include "plugin/RackEditor.h"

#include "plugin/Branding.h"
#include "plugin/DotMatrix.h"

#include <BinaryData.h>
#include <juce_audio_utils/juce_audio_utils.h>
// Needs the line above.
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <functional>
#include <vector>

std::array<std::string, 2> displayLines(bool power, const std::array<bool, 8>& on, const std::string& topLine) {
    std::string top(16, ' '), bottom(16, ' ');
    if (!power)
        return {top, bottom};
    top.replace(0, topLine.size(), topLine);
    for (size_t i = 0; i < on.size(); ++i)
        bottom[2 * i] = on[i] ? static_cast<char>('1' + i) : '*';
    return {top, bottom};
}

namespace {

constexpr int kWidth = 1100, kHeight = 598;
constexpr int kMeterWidth = 300;
constexpr int kStripTop = 146, kStripBottom = 196;  // the strip between the rack and the effects' controls
constexpr int kFirstRow = 212, kRowHeight = 128, kFrameHeight = 106, kColumn = 88;
constexpr int kRightCentre = 985;  // POWER and MASTER VOLUME

// The effects' controls, in frames with one column for each control.
struct ControlPlace {
    const char *id, *name;  // the ID is that of the setting
    enum { dial, milliseconds, turbo, upDown } kind = dial;
};
struct Section {
    const char *title, *message, *on;  // as on the rack's lid, as on the display, and the setting that switches it
    int left, row;
    std::vector<ControlPlace> controls;
    int width = kColumn * static_cast<int>(controls.size());

    juce::Rectangle<int> frame() const {
        return {left, kFirstRow + row * kRowHeight, width, kFrameHeight};
    }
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
    std::function<void()> touched = [] {};
    void mouseDown(const juce::MouseEvent& e) override {
        touched();
        Slider::mouseDown(e);
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
        touched();
        Slider::mouseWheelMove(e, wheel);
    }
    void mouseDoubleClick(const juce::MouseEvent&) override { showTextBox(); }
};

class PanelButton : public juce::Button {
public:
    PanelButton() : Button({}) { setClickingTogglesState(true); }
    std::function<void(juce::Graphics&, juce::Rectangle<float>, const PanelButton&)> draw;
    std::function<void()> touched = [] {};  // by hand. onClick also comes when a music program moves the setting
    void paintButton(juce::Graphics& g, bool, bool) override { draw(g, getLocalBounds().toFloat(), *this); }

protected:
    void internalClickCallback(const juce::ModifierKeys& keys) override {
        touched();
        Button::internalClickCallback(keys);
    }
};

// A rubber key with a light in it.
void drawKey(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, bool lit, const PanelButton& button) {
    const bool over = button.isOver();
    area = area.reduced(1.5f);
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    auto key = area.reduced(2.5f);
    if (button.isDown())
        key = key.translated(0.0f, 1.0f);
    g.setGradientFill({juce::Colour(over ? 0xff464646 : 0xff3c3c3c), 0.0f, key.getY(), juce::Colour(0xff282828), 0.0f,
                       key.getBottom(), false});
    g.fillRoundedRectangle(key, 3.0f);
    const auto light = juce::Rectangle<float>(16.0f, 6.0f).withCentre({key.getCentreX(), key.getY() + 11.0f});
    if (lit) {
        g.setColour(kButtonLight.withAlpha(0.18f));
        g.fillRoundedRectangle(light.expanded(5.0f), 6.0f);
    }
    g.setColour(lit ? kButtonLight : juce::Colour(0xff3d3208));
    g.fillRoundedRectangle(light, 1.5f);
    g.setColour(kLettering);
    g.setFont(lettering(17.0f));
    g.drawText(text, key.withTrimmedTop(14.0f), juce::Justification::centred);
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
            g.fillRect(step * static_cast<float>(i) + 1.0f, 2.0f, step - 2.0f, static_cast<float>(getHeight()) - 4.0f);
        }
    }

private:
    static constexpr int kLights = 60;  // one for each dB
    static int lights(float db) { return juce::roundToInt(std::ceil(position(db) * kLights)); }
    int lit = 0;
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
        for (float y = 0.0f; y < kHeight; y += 0.5f) {
            g.setColour((random.nextBool() ? juce::Colours::white : juce::Colours::black)
                            .withAlpha(random.nextFloat() * 0.055f));
            g.fillRect(0.0f, y, static_cast<float>(kWidth), 0.5f);
        }
        g.setGradientFill({juce::Colours::white.withAlpha(0.05f), 0.0f, 0.0f, juce::Colours::black.withAlpha(0.15f),
                           0.0f, static_cast<float>(kStripTop), false});
        g.fillRect(0, 0, kWidth, kStripTop);

        g.setColour(juce::Colour(0xff0b0b0b));
        g.fillRect(0, kStripTop, kWidth, kStripBottom - kStripTop);
        g.setColour(juce::Colours::black);
        for (const int x : {46, kWidth - 47})
            g.fillRect(x, 0, 1, kStripTop);
        g.setColour(juce::Colours::white.withAlpha(0.09f));
        for (const int x : {47, kWidth - 46})
            g.fillRect(x, 0, 1, kStripTop);
        g.fillRect(0, 0, kWidth, 1);
        g.fillRect(0, kStripTop, kWidth, 1);
        g.fillRect(0, kStripBottom, kWidth, 1);

        float turn = 0.4f;
        for (const float x : {23.0f, kWidth - 23.0f})
            for (const float y : {28.0f, kStripTop - 28.0f})
                drawScrew(g, {x, y}, turn += 0.9f);

        // The window in front of the display and the list of effects.
        const juce::Rectangle<float> window(244.0f, 22.0f, 486.0f, 102.0f);
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(window, 5.0f);
        g.setColour(juce::Colour(0xff1a0505));
        g.fillRoundedRectangle(window.reduced(5.0f).withLeft(364.0f), 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawRoundedRectangle(window, 5.0f, 1.0f);

        // A line around each effect's controls, open where its name goes.
        g.setColour(kLettering.withAlpha(0.55f));
        for (const auto& section : sections()) {
            const auto frame = section.frame().toFloat();
            const float name = juce::GlyphArrangement::getStringWidth(lettering(12.0f, 0.04f), section.title);
            juce::Path line;
            line.startNewSubPath(frame.getX() + 34.0f + name + 8.0f, frame.getY());
            line.lineTo(frame.getTopRight());
            line.lineTo(frame.getBottomRight());
            line.lineTo(frame.getBottomLeft());
            line.lineTo(frame.getTopLeft());
            line.lineTo(frame.getX() + 12.0f, frame.getY());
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

}  // namespace

class RackEditor::Face : public juce::Component, private juce::Timer {
public:
    explicit Face(RackProcessor& processor) : rack(processor) {
        setLookAndFeel(&look);
        setSize(kWidth, kHeight);
        addAndMakeVisible(metalwork);
        metalwork.setBounds(getLocalBounds());

        addLettering(juce::String(branding::kProductName).toUpperCase(), {60, 16, 224, 28}, 25.0f, 0.02f);
        addLettering(branding::kSubtitle, {60, 44, 224, 14}, 11.0f, 0.08f);
        addPart(display, "display", {376, 40, 342, 66});
        addKeys();

        addButton(power, "power", "Power", "Power. Off passes the guitar straight through", {kRightCentre - 35, 46, 70, 62});
        power.draw = [](auto& g, auto area, auto& b) { drawRocker(g, area, b.getToggleState(), b.isOver()); };
        addLettering("POWER", {kRightCentre - 50, 26, 100, 16}, 12.0f, 0.04f, juce::Justification::centred);

        addLettering("INPUT", {60, 163, 46, 16}, 12.0f, 0.04f);
        addButton(socket, "input_socket", "Input socket",
                  "The input your guitar is plugged into. In a music program, 1 is the left side of the track and 2 the right",
                  {108, 157, 64, 28});
        socket.draw = [](auto& g, auto area, auto& b) {
            drawChoice(g, area, {"1", "2"}, b.getToggleState() ? 1 : 0, false, b.isOver());
        };
        addLettering("INPUT LEVEL", {198, 163, 94, 16}, 12.0f, 0.04f);
        addPart(inputLevel, "input_level", {292, 156, 256, 30});
        inputLevel.setTitle("Input level");
        inputLevel.setSliderStyle(juce::Slider::LinearHorizontal);
        inputLevel.setTextBoxStyle(juce::Slider::TextBoxRight, false, 72, 22);
        inputLevel.setTooltip("How hard the guitar hits the rack. Hard strums should reach about -12");
        addPart(meter, "meter", {576, 157, kMeterWidth, 16});
        for (const int db : {-60, -48, -36, -24, -12, 0})
            addLettering(juce::String(db),
                         {576 - 20 + juce::roundToInt(kMeterWidth * Meter::position(static_cast<float>(db))), 175, 40, 14},
                         10.5f, 0.0f, juce::Justification::centred);

        for (const auto& section : sections())
            addSection(section);
        addKnob(master, "master_volume", "MASTER VOLUME", kRightCentre, kFirstRow + kRowHeight);
        addLettering("OUTPUT", {kRightCentre - 50, kFirstRow + 2 * kRowHeight + 10, 100, 16}, 12.0f, 0.04f,
                     juce::Justification::centred);
        addButton(output, "output_socket", "Output socket",
                  "NORMAL is for a guitar amplifier. LINE OUT sounds like one, for headphones, speakers and recording",
                  {kRightCentre - 41, kFirstRow + 2 * kRowHeight + 34, 82, 58});
        output.draw = [](auto& g, auto area, auto& b) {
            drawChoice(g, area, {"NORMAL", "LINE OUT"}, b.getToggleState() ? 1 : 0, true, b.isOver());
        };
        link(output, "output_socket");

        link(inputLevel, "input_level");
        inputLevel.setTextValueSuffix(" dB");
        link(socket, "input_socket");
        link(power, "power");
        power.onStateChange = [this] { showState(); };
        showState();

        addMuteButton();
        startTimerHz(30);
    }

    ~Face() override { setLookAndFeel(nullptr); }

private:
    void addPart(juce::Component& part, const juce::String& id, juce::Rectangle<int> bounds) {
        part.setComponentID(id);
        part.setBounds(bounds);
        addAndMakeVisible(part);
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
        addAndMakeVisible(*label);
        labels.push_back(std::move(label));
    }

    void addKnob(Dial& knob, const char* id, const char* name, int centre, int top, const char* unitName = "") {
        addLettering(name, {centre - 60, top + 10, 120, 16}, 12.0f, 0.04f, juce::Justification::centred);
        addPart(knob, id, {centre - 40, top + 26, 80, 78});
        knob.setTitle(name);
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 18);
        if (*unitName != 0) {
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
            knob.setTextValueSuffix(unitName);
        }
        knob.setTooltip("Drag to turn. Double-click to type a number. Alt-click to reset");
        link(knob, id);
    }

    void link(juce::Slider& slider, const char* id) {
        sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(rack.params, id, slider));
    }
    void link(juce::Button& button, const char* id) {
        buttonLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(rack.params, id, button));
    }

    // The keys 1 to 8, in two rows as on the rack, and the list of what they switch.
    void addKeys() {
        for (size_t i = 0; i < keys.size(); ++i) {
            const auto number = juce::String(i + 1);
            const int place = static_cast<int>(i);
            const juce::String name = sections()[i].message;
            addLettering(number + ". " + sections()[i].title, {255, 29 + place * 11, 108, 11}, 9.6f, 0.02f);
            auto& key = keys[i];
            addButton(key, "key" + number, name, name + " on or off",
                      {742 + place % 4 * 46, 22 + place / 4 * 52, 44, 50});
            key.draw = [this, number](auto& g, auto area, auto& b) {
                drawKey(g, area, number, b.getToggleState() && power.getToggleState(), b);
            };
            link(key, sections()[i].on);
            key.onStateChange = [this] { showState(); };
            key.touched = [this, i] { touch(sections()[i]); };
        }
    }

    static juce::String spoken(const Section& section, const ControlPlace& control) {
        return juce::String(section.message) + " " + control.name;
    }

    void addSection(const Section& section) {
        const auto frame = section.frame();
        const auto number = juce::String(&section - sections().data() + 1);
        addLettering(number, {frame.getX() + 20, frame.getY() - 8, 12, 16}, 12.0f, 0.04f);
        addLettering(section.title, {frame.getX() + 34, frame.getY() - 8, 150, 16}, 12.0f, 0.04f);
        const int columns = static_cast<int>(section.controls.size());
        int column = 0;
        for (const auto& control : section.controls) {
            const int centre = frame.getX() + frame.getWidth() * (2 * column++ + 1) / (2 * columns);
            if (control.kind == ControlPlace::dial || control.kind == ControlPlace::milliseconds) {
                auto& knob = *dials.emplace_back(std::make_unique<Dial>());
                addKnob(knob, control.id, control.name, centre, frame.getY(),
                        control.kind == ControlPlace::milliseconds ? " ms" : "");
                knob.setTitle(spoken(section, control));
                knob.touched = [this, &section] { touch(section); };
            } else {
                addSwitch(section, control, centre, frame.getY());
            }
        }
    }

    void addSwitch(const Section& section, const ControlPlace& control, int centre, int top) {
        auto& button = *switches.emplace_back(std::make_unique<PanelButton>());
        addLettering(control.name, {centre - 44, top + 10, 88, 16}, 12.0f, 0.04f, juce::Justification::centred);
        if (control.kind == ControlPlace::turbo) {
            addButton(button, control.id, spoken(section, control), "Turbo switches to a second, stronger overdrive circuit",
                      {centre - 33, top + 32, 66, 62});
            button.draw = [this](auto& g, auto area, auto& b) {
                const bool on = b.getToggleState();
                drawKey(g, area, on ? "ON" : "OFF", on && power.getToggleState(), b);
            };
        } else {
            addButton(button, control.id, spoken(section, control), "Which way the filter moves when you play harder",
                      {centre - 28, top + 34, 56, 58});
            button.draw = [](auto& g, auto area, auto& b) {
                drawChoice(g, area, {"UP", "DOWN"}, b.getToggleState() ? 0 : 1, true, b.isOver());
            };
        }
        link(button, control.id);
        button.touched = [this, &section] { touch(section); };
    }

    // The display names the effect that was last touched by hand.
    void touch(const Section& section) {
        lastTouched = section.message;
        showState();
    }

    // Only the app has this. It starts muted every time, so an open microphone and speakers cannot howl.
    void addMuteButton() {
        auto* app = juce::StandalonePluginHolder::getInstance();
        if (rack.wrapperType != juce::AudioProcessor::wrapperType_Standalone || app == nullptr)
            return;
        app->getMuteInputValue().setValue(true);
        app->processorHasPotentialFeedbackLoop = false;  // hides JUCE's own warning bar. This button replaces it
        addButton(mute, "mute", "Mute", "Muted: the guitar is silent. Click to play", {kRightCentre - 77, 157, 112, 28});
        mute.getToggleStateValue().referTo(app->getMuteInputValue());
        mute.draw = [](auto& g, auto area, auto& b) {
            const bool muted = b.getToggleState();
            area = area.reduced(1.0f);
            g.setColour(muted ? kRed.darker(b.isOver() ? 0.15f : 0.3f) : juce::Colour(b.isOver() ? 0xff303030 : 0xff242424));
            g.fillRoundedRectangle(area, 4.0f);
            g.setColour(muted ? kRed.brighter(0.2f) : kGreen);
            g.drawRoundedRectangle(area, 4.0f, 1.2f);
            g.setColour(muted ? juce::Colours::white : kGreen);
            g.setFont(lettering(14.0f, 0.06f));
            g.drawText(muted ? "MUTED" : "LIVE", area, juce::Justification::centred);
        };
    }

    void showState() {
        std::array<bool, 8> on{};
        for (size_t i = 0; i < keys.size(); ++i)
            on[i] = keys[i].getToggleState();
        display.setLines(displayLines(power.getToggleState(), on, lastTouched));
        for (auto& key : keys)
            key.repaint();
        for (auto& button : switches)
            button->repaint();
    }

    void timerCallback() override { meter.show(rack.inputPeakDb()); }

    RackProcessor& rack;
    Look look;
    Metalwork metalwork;
    DotMatrix display;
    std::string lastTouched = "Overdrive";
    std::array<PanelButton, 8> keys;
    PanelButton power, socket, output, mute;
    std::vector<std::unique_ptr<PanelButton>> switches;
    Dial inputLevel, master;
    std::vector<std::unique_ptr<Dial>> dials;
    Meter meter;
    std::vector<std::unique_ptr<juce::Label>> labels;
    juce::TooltipWindow tooltips{this, 900};
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
};

RackEditor::RackEditor(RackProcessor& rack) : AudioProcessorEditor(rack), face(std::make_unique<Face>(rack)) {
    addAndMakeVisible(*face);
    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kWidth) / kHeight);
    setSize(kWidth, kHeight);
}

RackEditor::~RackEditor() = default;

void RackEditor::resized() {
    face->setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kWidth));
}
