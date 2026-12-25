#include "plugin/PluginProcessor.h"

#include "plugin/Branding.h"
#include "plugin/RackEditor.h"
#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kFadeSeconds = 0.010;   // POWER, INPUT and a host's own bypass
constexpr double kGlideSeconds = 0.020;  // INPUT LEVEL
constexpr float kMeterFloorDb = -100.0f;
constexpr double kMeterFallDbPerSecond = 20.0;

juce::AudioProcessorValueTreeState::ParameterLayout makeParameters() {
    using juce::ParameterID;
    // The version is that of the stage that added the setting. Some hosts need it to keep a song's automation in place.
    int version = 1;
    const auto dial = [&version](const char* id, const char* label, int start, int least = 0, int most = 100) {
        return std::make_unique<juce::AudioParameterInt>(ParameterID(id, version), label, least, most, start);
    };
    const auto button = [&version](const char* id, const char* label, bool start) {
        return std::make_unique<juce::AudioParameterBool>(ParameterID(id, version), label, start);
    };
    juce::AudioProcessorValueTreeState::ParameterLayout all;
    all.add(button("power", "POWER", true),
            std::make_unique<juce::AudioParameterChoice>(ParameterID("input_socket", 1), "INPUT",
                                                         juce::StringArray{"1 (left)", "2 (right)"}, 0),
            std::make_unique<juce::AudioParameterFloat>(ParameterID("input_level", 1), "INPUT LEVEL",
                                                        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
                                                        juce::AudioParameterFloatAttributes().withLabel("dB")),
            button("od_on", "OVERDRIVE", true), dial("od_tone", "OVERDRIVE TONE", 50),
            dial("od_drive", "OVERDRIVE DRIVE", 50), button("od_turbo", "OVERDRIVE TURBO", false),
            dial("master_volume", "MASTER VOLUME", 70));
    version = 2;
    all.add(button("df_on", "FILTER", false), dial("df_sens", "FILTER SENS", 50),
            dial("df_cutoff", "FILTER CUTOFF", 50), dial("df_q", "FILTER Q", 50), button("df_up", "FILTER UP", true));
    all.add(button("cs_on", "COMPRESSOR", false), dial("cs_attack", "COMPRESSOR ATTACK", 50),
            dial("cs_sustain", "COMPRESSOR SUSTAIN", 50));
    all.add(button("ds_on", "DISTORTION", false), dial("ds_tone", "DISTORTION TONE", 50),
            dial("ds_dist", "DISTORTION DIST", 50));
    all.add(button("ph_on", "PHASER", false), dial("ph_rate", "PHASER RATE", 50), dial("ph_depth", "PHASER DEPTH", 50),
            dial("ph_resonance", "PHASER RESONANCE", 50));
    all.add(button("eq_on", "EQUALIZER", false), dial("eq_hi", "EQUALIZER HI", 0, -50, 50),
            dial("eq_mid", "EQUALIZER MID", 0, -50, 50), dial("eq_lo", "EQUALIZER LO", 0, -50, 50),
            dial("eq_level", "EQUALIZER OUT LEVEL", 100));
    version = 3;
    // The knobs start as in two of the rack's own sounds, a delay and a chorus.
    all.add(button("dd_on", "DELAY", false), dial("dd_level", "DELAY E.LEVEL", 59),
            std::make_unique<juce::AudioParameterInt>(ParameterID("dd_time", version), "DELAY D.TIME", 0, 1000, 300,
                                                      juce::AudioParameterIntAttributes().withLabel("ms")),
            dial("dd_feedback", "DELAY F.BACK", 42));
    all.add(button("dc_on", "CHORUS", false), dial("dc_rate", "CHORUS RATE", 38), dial("dc_depth", "CHORUS DEPTH", 58),
            dial("dc_level", "CHORUS E.LEVEL", 100), dial("dc_predelay", "CHORUS PRE DELAY", 35),
            dial("dc_feedback", "CHORUS F.BACK", 0));
    all.add(std::make_unique<juce::AudioParameterChoice>(ParameterID("output_socket", version), "OUTPUT",
                                                         juce::StringArray{"NORMAL", "LINE OUT"}, 0));
    return all;
}

}  // namespace

RackProcessor::RackProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Guitar", juce::AudioChannelSet::stereo())
                         .withOutput("Output", juce::AudioChannelSet::stereo())),
      params(*this, nullptr, "RackEight", makeParameters()), power(params.getRawParameterValue("power")),
      inputSocket(params.getRawParameterValue("input_socket")),
      inputLevel(params.getRawParameterValue("input_level")),
      masterVolume(params.getRawParameterValue("master_volume")),
      outputSocket(params.getRawParameterValue("output_socket")),
      filter(settings("df_on", "df_sens", "df_cutoff", "df_q", "df_up")),
      compressor(settings("cs_on", "cs_attack", "cs_sustain")),
      overdrive(settings("od_on", "od_tone", "od_drive", "od_turbo")),
      distortion(settings("ds_on", "ds_tone", "ds_dist")),
      phaser(settings("ph_on", "ph_rate", "ph_depth", "ph_resonance")),
      equalizer(settings("eq_on", "eq_hi", "eq_mid", "eq_lo", "eq_level")),
      digitalDelay(settings("dd_on", "dd_level", "dd_time", "dd_feedback")),
      digitalChorus(settings("dc_on", "dc_rate", "dc_depth", "dc_level", "dc_predelay", "dc_feedback")) {}

const juce::String RackProcessor::getName() const { return branding::kProductName; }

bool RackProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono || in == stereo) && (out == mono || out == stereo);
}

unit::Knobs RackProcessor::knobs() const noexcept {
    const auto on = [this](Setting button) { return setting(button) > 0.5f; };
    // Every knob has whole numbers. JUCE keeps some of them a hair off, 58.999996 for 59.
    const auto at = [this](Setting knob) { return std::round(static_cast<double>(setting(knob))); };
    unit::Knobs k;
    k.filter = {on(filter[0]), at(filter[1]), at(filter[2]), at(filter[3]), on(filter[4])};
    k.compressor = {on(compressor[0]), at(compressor[1]), at(compressor[2])};
    k.overdrive = {on(overdrive[0]), at(overdrive[1]), at(overdrive[2]), on(overdrive[3])};
    k.distortion = {on(distortion[0]), at(distortion[1]), at(distortion[2])};
    k.phaser = {on(phaser[0]), at(phaser[1]), at(phaser[2]), at(phaser[3])};
    k.equalizer = {on(equalizer[0]), at(equalizer[1]), at(equalizer[2]), at(equalizer[3]), at(equalizer[4])};
    k.delay = {on(digitalDelay[0]), at(digitalDelay[1]), juce::roundToInt(at(digitalDelay[2])), at(digitalDelay[3])};
    k.chorus = {on(digitalChorus[0]), at(digitalChorus[1]), at(digitalChorus[2]),
                at(digitalChorus[3]), at(digitalChorus[4]), at(digitalChorus[5])};
    k.masterVolume = at(masterVolume);
    k.socket = on(outputSocket) ? unit::Socket::lineOut : unit::Socket::output;
    return k;
}

float RackProcessor::inputGain() const noexcept { return juce::Decibels::decibelsToGain(setting(inputLevel)); }

// Until the echoes are 60 dB down. The delay and the chorus each repeat, and what the delay leaves goes round the chorus.
double RackProcessor::getTailLengthSeconds() const {
    constexpr double most = 20.0, wiring = 0.1;
    const auto now = knobs();
    const auto ringing = [](double seconds, double lossDb) { return seconds * (1.0 + 60.0 / lossDb); };
    double tail = 0.0;
    if (now.delay.on)
        tail += ringing(now.delay.timeMs / 1000.0, unit::delayLossDb(now.delay.feedback));
    if (now.chorus.on)
        tail += ringing((unit::chorusPreDelayMs(now.chorus.preDelay) + unit::chorusDepthMs(now.chorus.depth)) / 1000.0,
                        unit::chorusLossDb(now.chorus.feedback));
    return std::min(tail, most) + wiring;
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
    for (auto& w : wet)
        w.assign(static_cast<size_t>(block), 0.0f);

    level.reset(sampleRate, kGlideSeconds);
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
    if (wet[0].empty()) {  // not prepared
        audio.clear();
        return;
    }
    if (startAfresh.exchange(false, std::memory_order_relaxed)) {
        rackAwake = false;
        for (auto& d : delay)
            d.clear();
    }
    const auto turnTo = [this](juce::SmoothedValue<float>& knob, float value) {
        jump ? knob.setCurrentAndTargetValue(value) : knob.setTargetValue(value);
    };
    turnTo(level, inputGain());
    turnTo(powerFade, setting(power) > 0.5f && !bypassed ? 1.0f : 0.0f);
    turnTo(socketFade, setting(inputSocket) > 0.5f ? 1.0f : 0.0f);
    turnTo(sidesFade, bypassed ? 1.0f : 0.0f);
    jump = false;
    rack.setKnobs(knobs());
    const int chunk = static_cast<int>(wet[0].size());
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
        wet[0][i] = driven * toVolts;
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
        rack.process(wet[0].data(), wet[1].data(), count);
    }
    rackAwake = audible;

    // With only one jack used, the rack joins both sides in it, half of each.
    const bool mono = getTotalNumOutputChannels() < 2;
    for (size_t i = 0; i < samples; ++i) {
        const float on = powerFade.getNextValue();
        const float half = 0.5f * (wet[0][i] + wet[1][i]);
        for (size_t c = 0; c < 2; ++c) {
            const float volts = mono ? half : wet[c][i];
            const float rackOut = audible ? juce::jlimit(-ceiling, ceiling, volts / toVolts) : 0.0f;
            dry[c][i] += on * (rackOut - dry[c][i]);
        }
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
    if (xml == nullptr || !xml->hasTagName(params.state.getType()))
        return;
    auto song = juce::ValueTree::fromXml(*xml);
    // A song from an earlier version says nothing about the newer settings. They go back to where they start.
    for (auto* parameter : getParameters()) {
        const auto& known = dynamic_cast<const juce::RangedAudioParameter&>(*parameter);
        if (!song.getChildWithProperty("id", known.paramID).isValid())
            song.appendChild({"PARAM", {{"id", known.paramID}, {"value", known.convertFrom0to1(known.getDefaultValue())}}},
                             nullptr);
    }
    params.replaceState(song);
}

juce::AudioProcessorEditor* RackProcessor::createEditor() { return new RackEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackProcessor(); }
