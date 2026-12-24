#include "plugin/RackEditor.h"

#include "plugin/Branding.h"
#include "plugin/DotMatrix.h"

#include <BinaryData.h>
#include <juce_audio_utils/juce_audio_utils.h>
// Needs the line above.
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <functional>

std::array<std::string, 2> displayLines(bool power, bool overdriveOn) {
    if (!power)
        return {std::string(16, ' '), std::string(16, ' ')};
    return {"Overdrive       ", overdriveOn ? "* * 3 * * * * * " : "* * * * * * * * "};
}

namespace {

constexpr int kWidth = 1100, kHeight = 330;
constexpr int kMeterWidth = 300;
constexpr int kStripTop = 146, kStripBottom = 196;  // the strip between the rack and the overdrive's controls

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
    PanelButton() : Button({}) { setClickingTogglesState(true); }
    std::function<void(juce::Graphics&, juce::Rectangle<float>, const PanelButton&)> draw;
    void paintButton(juce::Graphics& g, bool, bool) override { draw(g, getLocalBounds().toFloat(), *this); }
};

// A square rubber key with a light in it.
void drawKey(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, bool lit, bool down, bool over) {
    area = area.reduced(1.5f);
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    auto key = area.reduced(2.5f);
    if (down)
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
    g.setFont(lettering(18.0f));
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

// Two numbers side by side. The chosen one is lit.
void drawSocketSwitch(juce::Graphics& g, juce::Rectangle<float> area, bool second, bool over) {
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(area, 4.0f);
    area = area.reduced(3.0f);
    for (const bool half : {false, true}) {
        const auto cell = (half ? area.withTrimmedLeft(area.getWidth() / 2.0f) : area.withTrimmedRight(area.getWidth() / 2.0f)).reduced(1.0f, 0.0f);
        const bool chosen = half == second;
        g.setColour(chosen ? kLettering : juce::Colour(over ? 0xff383838 : 0xff282828));
        g.fillRoundedRectangle(cell, 2.5f);
        g.setColour(chosen ? juce::Colours::black : kLettering.withAlpha(0.7f));
        g.setFont(lettering(14.0f));
        g.drawText(half ? "2" : "1", cell, juce::Justification::centred);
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

        // The window in front of the display.
        const juce::Rectangle<float> window(290.0f, 22.0f, 372.0f, 102.0f);
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(window, 5.0f);
        g.setColour(juce::Colour(0xff1a0505));
        g.fillRoundedRectangle(window.reduced(5.0f), 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawRoundedRectangle(window, 5.0f, 1.0f);

        // A line around the three controls that belong to the overdrive, open where its name goes.
        juce::Path frame;
        frame.startNewSubPath(164.0f, 212.0f);
        frame.lineTo(748.0f, 212.0f);
        frame.lineTo(748.0f, 318.0f);
        frame.lineTo(64.0f, 318.0f);
        frame.lineTo(64.0f, 212.0f);
        frame.lineTo(80.0f, 212.0f);
        g.setColour(kLettering.withAlpha(0.55f));
        g.strokePath(frame, juce::PathStrokeType(1.2f));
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
        addPart(display, "display", {305, 40, 342, 66});

        addButton(effect, "effect3", "Overdrive on or off", {706, 26, 66, 66});
        effect.draw = [this](auto& g, auto area, auto& b) {
            drawKey(g, area, "3", b.getToggleState() && power.getToggleState(), b.isDown(), b.isOver());
        };
        addLettering("OVER DRIVE", {684, 98, 110, 16}, 12.0f, 0.04f, juce::Justification::centred);

        addButton(power, "power", "Power. Off passes the guitar straight through", {938, 46, 74, 62});
        power.draw = [](auto& g, auto area, auto& b) { drawRocker(g, area, b.getToggleState(), b.isOver()); };
        addLettering("POWER", {925, 26, 100, 16}, 12.0f, 0.04f, juce::Justification::centred);

        addLettering("INPUT", {60, 163, 46, 16}, 12.0f, 0.04f);
        addButton(socket, "input_socket",
                  "The input your guitar is plugged into. In a music program, 1 is the left side of the track and 2 the right",
                  {108, 157, 64, 28});
        socket.draw = [](auto& g, auto area, auto& b) { drawSocketSwitch(g, area, b.getToggleState(), b.isOver()); };
        addLettering("INPUT LEVEL", {198, 163, 94, 16}, 12.0f, 0.04f);
        addPart(inputLevel, "input_level", {292, 156, 256, 30});
        inputLevel.setSliderStyle(juce::Slider::LinearHorizontal);
        inputLevel.setTextBoxStyle(juce::Slider::TextBoxRight, false, 72, 22);
        inputLevel.setTooltip("How hard the guitar hits the rack. Hard strums should reach about -12");
        addPart(meter, "meter", {576, 157, kMeterWidth, 16});
        for (const int db : {-60, -48, -36, -24, -12, 0})
            addLettering(juce::String(db),
                         {576 - 20 + juce::roundToInt(kMeterWidth * Meter::position(static_cast<float>(db))), 175, 40, 14},
                         10.5f, 0.0f, juce::Justification::centred);

        addLettering("OVER DRIVE", {80, 204, 84, 16}, 12.0f, 0.04f, juce::Justification::centred);
        addKnob(tone, "tone", "TONE", 200);
        addKnob(drive, "drive", "DRIVE", 400);
        addButton(turbo, "turbo", "Turbo switches to a second, stronger overdrive circuit", {567, 242, 66, 66});
        turbo.draw = [this](auto& g, auto area, auto& b) {
            const bool on = b.getToggleState();
            drawKey(g, area, on ? "ON" : "OFF", on && power.getToggleState(), b.isDown(), b.isOver());
        };
        addLettering("TURBO", {550, 222, 100, 16}, 12.0f, 0.04f, juce::Justification::centred);
        addKnob(master, "master", "MASTER VOLUME", 900);

        using Sliders = juce::AudioProcessorValueTreeState::SliderAttachment;
        for (const auto& [slider, id] : {std::pair<juce::Slider&, const char*>{inputLevel, "input_level"},
                                         {tone, "od_tone"},
                                         {drive, "od_drive"},
                                         {master, "master_volume"}})
            sliderLinks.push_back(std::make_unique<Sliders>(rack.params, id, slider));
        inputLevel.setTextValueSuffix(" dB");
        using Buttons = juce::AudioProcessorValueTreeState::ButtonAttachment;
        for (const auto& [button, id] : {std::pair<juce::Button&, const char*>{effect, "od_on"},
                                         {power, "power"},
                                         {socket, "input_socket"},
                                         {turbo, "od_turbo"}})
            buttonLinks.push_back(std::make_unique<Buttons>(rack.params, id, button));
        power.onStateChange = effect.onStateChange = [this] { showState(); };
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

    void addButton(PanelButton& button, const juce::String& id, const juce::String& tip, juce::Rectangle<int> bounds) {
        addPart(button, id, bounds);
        button.setTitle(id);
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

    void addKnob(Dial& knob, const juce::String& id, const juce::String& name, int centre) {
        addLettering(name, {centre - 80, 222, 160, 16}, 12.0f, 0.04f, juce::Justification::centred);
        addPart(knob, id, {centre - 40, 238, 80, 78});
        knob.setTitle(name);
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 18);
        knob.setTooltip("Drag to turn. Double-click to type a number. Alt-click to reset");
    }

    // Only the app has this. It starts muted every time, so an open microphone and speakers cannot howl.
    void addMuteButton() {
        auto* app = juce::StandalonePluginHolder::getInstance();
        if (rack.wrapperType != juce::AudioProcessor::wrapperType_Standalone || app == nullptr)
            return;
        app->getMuteInputValue().setValue(true);
        app->processorHasPotentialFeedbackLoop = false;  // hides JUCE's own warning bar. This button replaces it
        addButton(mute, "mute", "Muted: the guitar is silent. Click to play", {900, 157, 112, 28});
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
        display.setLines(displayLines(power.getToggleState(), effect.getToggleState()));
        effect.repaint();
        turbo.repaint();
    }

    void timerCallback() override { meter.show(rack.inputPeakDb()); }

    RackProcessor& rack;
    Look look;
    Metalwork metalwork;
    DotMatrix display;
    PanelButton effect, power, socket, turbo, mute;
    Dial inputLevel, tone, drive, master;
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
