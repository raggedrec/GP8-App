#include "plugin/PluginProcessor.h"

#include "plugin/Branding.h"
#include "plugin/RackEditor.h"
#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kFadeSeconds = 0.010;   // POWER, INPUT and a host's own bypass
constexpr double kGlideSeconds = 0.020;  // INPUT LEVEL and MASTER VOLUME
constexpr float kMeterFloorDb = -100.0f;
constexpr double kMeterFallDbPerSecond = 20.0;

juce::AudioProcessorValueTreeState::ParameterLayout makeParameters() {
    using juce::ParameterID;
    const auto dial = [](const char* id, const char* label, int start) {
        return std::make_unique<juce::AudioParameterInt>(ParameterID(id, 1), label, 0, 100, start);
    };
    const auto button = [](const char* id, const char* label, bool start) {
        return std::make_unique<juce::AudioParameterBool>(ParameterID(id, 1), label, start);
    };
    juce::AudioProcessorValueTreeState::ParameterLayout all;
    all.add(button("power", "POWER", true),
            std::make_unique<juce::AudioParameterChoice>(ParameterID("input_socket", 1), "INPUT",
                                                         juce::StringArray{"1 (left)", "2 (right)"}, 0),
            std::make_unique<juce::AudioParameterFloat>(ParameterID("input_level", 1), "INPUT LEVEL",
                                                        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
                                                        juce::AudioParameterFloatAttributes().withLabel("dB")),
            button("od_on", "OVERDRIVE", true), dial("od_tone", "TONE", 50), dial("od_drive", "DRIVE", 50),
            button("od_turbo", "TURBO", false), dial("master_volume", "MASTER VOLUME", 70));
    return all;
}

}  // namespace

RackProcessor::RackProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Guitar", juce::AudioChannelSet::stereo())
                         .withOutput("Output", juce::AudioChannelSet::stereo())),
      params(*this, nullptr, "RackEight", makeParameters()), power(params.getRawParameterValue("power")),
      inputSocket(params.getRawParameterValue("input_socket")),
      inputLevel(params.getRawParameterValue("input_level")), odOn(params.getRawParameterValue("od_on")),
      odTone(params.getRawParameterValue("od_tone")), odDrive(params.getRawParameterValue("od_drive")),
      odTurbo(params.getRawParameterValue("od_turbo")), masterVolume(params.getRawParameterValue("master_volume")) {}

const juce::String RackProcessor::getName() const { return branding::kProductName; }

bool RackProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

unit::Knobs RackProcessor::knobs() const noexcept {
    unit::Knobs k;
    k.overdrive = {setting(odOn) > 0.5f, static_cast<double>(setting(odTone)), static_cast<double>(setting(odDrive)),
                   setting(odTurbo) > 0.5f};
    return k;
}

float RackProcessor::inputGain() const noexcept { return juce::Decibels::decibelsToGain(setting(inputLevel)); }

// A plain gain for now. Stage 3 builds the rack's own volume circuit.
float RackProcessor::masterGain() const noexcept {
    return setting(masterVolume) / static_cast<float>(unit::kMasterUnity);
}

float RackProcessor::Delay::next(float in) noexcept {
    if (held.empty())
        return in;
    const float out = held[at];
    held[at] = in;
    at = at + 1 == held.size() ? 0 : at + 1;
    return out;
}

void RackProcessor::prepareToPlay(double sampleRate, int maxBlock) {
    const int block = std::max(1, maxBlock);
    rack.prepare(sampleRate, block);
    rackAwake = false;
    setLatencySamples(rack.latencySamples());
    for (auto& d : delay)
        d.prepare(rack.latencySamples());
    for (auto& d : dry)
        d.assign(static_cast<size_t>(block), 0.0f);
    wet.assign(static_cast<size_t>(block), 0.0f);

    level.reset(sampleRate, kGlideSeconds);
    volume.reset(sampleRate, kGlideSeconds);
    for (auto* fade : {&powerFade, &socketFade, &sidesFade})
        fade->reset(sampleRate, kFadeSeconds);
    jump = true;
    fallPerSample = kMeterFallDbPerSecond / sampleRate;
    peakDb.store(kMeterFloorDb, std::memory_order_relaxed);
}

void RackProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) { play(audio, false); }

// A host's own bypass button: both channels as they came, but as late as the rack would make them.
void RackProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) { play(audio, true); }

void RackProcessor::play(juce::AudioBuffer<float>& audio, bool bypassed) noexcept {
    const juce::ScopedNoDenormals noDenormals;
    if (wet.empty()) {  // not prepared
        audio.clear();
        return;
    }
    const auto turnTo = [this](juce::SmoothedValue<float>& knob, float value) {
        jump ? knob.setCurrentAndTargetValue(value) : knob.setTargetValue(value);
    };
    turnTo(level, inputGain());
    turnTo(volume, masterGain());
    turnTo(powerFade, setting(power) > 0.5f && !bypassed ? 1.0f : 0.0f);
    turnTo(socketFade, setting(inputSocket) > 0.5f ? 1.0f : 0.0f);
    turnTo(sidesFade, bypassed ? 1.0f : 0.0f);
    jump = false;
    rack.setKnobs(knobs());
    const int chunk = static_cast<int>(wet.size());
    for (int start = 0; start < audio.getNumSamples(); start += chunk)
        processChunk(audio, start, std::min(chunk, audio.getNumSamples() - start));
}

void RackProcessor::processChunk(juce::AudioBuffer<float>& audio, int start, int count) noexcept {
    const float* left = audio.getReadPointer(0, start);
    const float* right = getTotalNumInputChannels() > 1 ? audio.getReadPointer(1, start) : left;
    const auto clean = [](float v) { return std::isfinite(v) ? v : 0.0f; };
    const float toVolts = static_cast<float>(unit::kVoltsAtFullScale), ceiling = static_cast<float>(unit::kCeiling);

    float peak = 0.0f;
    const auto samples = static_cast<size_t>(count);
    for (size_t i = 0; i < samples; ++i) {
        const float side[2] = {clean(left[i]), clean(right[i])}, late[2] = {delay[0].next(side[0]), delay[1].next(side[1])};
        const float socket = socketFade.getNextValue(), apart = sidesFade.getNextValue();
        const float driven = (side[0] + socket * (side[1] - side[0])) * level.getNextValue();
        peak = std::max(peak, std::abs(driven));
        wet[i] = driven * toVolts;
        const float guitar = late[0] + socket * (late[1] - late[0]);
        for (int c = 0; c < 2; ++c)
            dry[c][i] = guitar + apart * (late[c] - guitar);
    }
    const double fallen = static_cast<double>(peakDb.load(std::memory_order_relaxed)) - fallPerSample * count;
    peakDb.store(std::max(juce::Decibels::gainToDecibels(peak, kMeterFloorDb), static_cast<float>(fallen)),
                 std::memory_order_relaxed);

    // With the power off the rack sleeps, and starts from rest when it comes back.
    const bool audible = powerFade.isSmoothing() || powerFade.getCurrentValue() > 0.0f;
    if (audible) {
        if (!rackAwake) {
            rack.reset();
            rack.setKnobs(knobs());
        }
        rack.process(wet.data(), count);
    }
    rackAwake = audible;

    for (size_t i = 0; i < samples; ++i) {
        const float gain = volume.getNextValue() / toVolts, on = powerFade.getNextValue();
        const float rackOut = audible ? juce::jlimit(-ceiling, ceiling, wet[i] * gain) : 0.0f;
        for (auto& out : dry)
            out[i] += on * (rackOut - out[i]);
    }
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        audio.copyFrom(channel, start, dry[channel % 2].data(), count);
}

void RackProcessor::getStateInformation(juce::MemoryBlock& out) {
    if (const auto xml = params.copyState().createXml())
        copyXmlToBinary(*xml, out);
}

void RackProcessor::setStateInformation(const void* data, int size) {
    if (data == nullptr || size <= 0)
        return;
    const auto xml = getXmlFromBinary(data, size);
    if (xml != nullptr && xml->hasTagName(params.state.getType()))
        params.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RackProcessor::createEditor() { return new RackEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackProcessor(); }
