#include "plugin/PluginProcessor.h"

#include "plugin/Branding.h"
#include "plugin/RackEditor.h"
#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kFadeSeconds = 0.010;   // POWER, INPUT, the mute pedal and a host's own bypass
constexpr double kGlideSeconds = 0.020;  // INPUT LEVEL
constexpr float kMeterFloorDb = -100.0f;
constexpr double kMeterFallDbPerSecond = 20.0;

// JUCE's own switch keeps a value such as 0.7 from the music program, even after a song has turned it fully on.
struct Switch : juce::AudioParameterBool {
    using AudioParameterBool::AudioParameterBool;
    float getValue() const override { return get() ? 1.0f : 0.0f; }
};

juce::AudioProcessorValueTreeState::ParameterLayout makeParameters() {
    using juce::ParameterID;
    // The version is that of the stage that added the setting. Some hosts need it to keep a song's automation in place.
    int version = 1;
    const auto dial = [&version](const char* id, const char* label, int start, int least = 0, int most = 100) {
        return std::make_unique<juce::AudioParameterInt>(ParameterID(id, version), label, least, most, start);
    };
    const auto button = [&version](const char* id, const char* label, bool start) {
        return std::make_unique<Switch>(ParameterID(id, version), label, start);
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

template <size_t count, typename IdOf>
std::array<const std::atomic<float>*, count> settings(const juce::AudioProcessorValueTreeState& params, IdOf&& idOf) {
    std::array<const std::atomic<float>*, count> all;
    for (size_t i = 0; i < count; ++i)
        all[i] = params.getRawParameterValue(idOf(i));
    return all;
}

float atPedal(const Control& control, int position) {
    return std::round(control.least + (control.most - control.least) * static_cast<float>(position) / 127.0f);
}

}  // namespace

juce::String readable(const std::string& text) {
    return juce::String(text).replaceCharacters("\x5c\x7e\x7f", juce::String(L"\u00a5\u2192\u2190"));
}

RackProcessor::RackProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Guitar", juce::AudioChannelSet::stereo())
                         .withOutput("Output", juce::AudioChannelSet::stereo())),
      params(*this, nullptr, "RackEight", makeParameters()), power(params.getRawParameterValue("power")),
      inputSocket(params.getRawParameterValue("input_socket")),
      inputLevel(params.getRawParameterValue("input_level")),
      outputSocket(params.getRawParameterValue("output_socket")),
      effectOn(settings<8>(params, [](size_t i) { return kEffects[i].on; })),
      values(settings<27>(params, [](size_t i) { return kControls[i].id; })) {
    loadPatch(0);
    startTimerHz(60);
}

const juce::String RackProcessor::getName() const { return branding::kProductName; }

bool RackProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono || in == stereo) && (out == mono || out == stereo);
}

unit::Knobs RackProcessor::knobs() const noexcept {
    std::array<bool, 8> on;
    std::array<float, 27> at;
    for (size_t i = 0; i < on.size(); ++i)
        on[i] = setting(effectOn[i]) > 0.5f;
    for (size_t i = 0; i < at.size(); ++i)
        at[i] = setting(values[i]);
    // Heard at once, and in the middle of a block. The setting itself follows in followMidi(). A pedal that moved after a
    // program change is for the patch that has still to load.
    if (const int position = pedalPosition, pedal = pedalNow; position >= 0 && pedal > 0 && wantedSlot < 0) {
        const auto moved = static_cast<size_t>(pedal - 1);
        at[moved] = atPedal(kControls[moved], position);
    }
    auto k = knobsFor(on, at);
    k.socket = setting(outputSocket) > 0.5f ? unit::Socket::lineOut : unit::Socket::output;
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
    for (auto* fade : {&powerFade, &socketFade, &muteFade, &sidesFade})
        fade->reset(sampleRate, kFadeSeconds);
    jump = true;
    knobsNow = knobs();
    fallPerSample = kMeterFallDbPerSecond / sampleRate;
    peakDb.store(kMeterFloorDb, std::memory_order_relaxed);
}

void RackProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) { play(audio, midi, false); }

// A host's own bypass button: both channels as they came, but as late as the rack would make them.
void RackProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    play(audio, midi, true);
}

void RackProcessor::play(juce::AudioBuffer<float>& audio, const juce::MidiBuffer& midi, bool bypassed) noexcept {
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
    int at = 0;
    for (const auto message : midi) {
        const int next = juce::jlimit(at, audio.getNumSamples(), message.samplePosition);
        playUntilMessage(audio, at, next - at, bypassed);
        hear(message);
        at = next;
    }
    playUntilMessage(audio, at, audio.getNumSamples() - at, bypassed);
}

void RackProcessor::hear(const juce::MidiMessageMetadata& message) noexcept {
    const auto* bytes = message.data;
    if (message.numBytes < 2 || !(omni || (bytes[0] & 0x0F) + 1 == midiChannel))
        return;
    const int kind = bytes[0] & 0xF0, number = bytes[1] & 0x7F;
    if (kind == 0xC0) {
        pedalPosition = -1;
        wantedSlot = number;
    } else if (kind == 0xB0 && message.numBytes > 2 && number < kControllers) {
        const int position = bytes[2] & 0x7F;
        lastController = number;
        if (number == expression)
            pedalPosition = position;
        if (number == mutePedal)
            mutedNow = position >= 64;
    }
}

void RackProcessor::playUntilMessage(juce::AudioBuffer<float>& audio, int start, int count, bool bypassed) noexcept {
    if (count == 0)
        return;
    const auto turnTo = [this](juce::SmoothedValue<float>& knob, float value) {
        jump ? knob.setCurrentAndTargetValue(value) : knob.setTargetValue(value);
    };
    turnTo(level, inputGain());
    turnTo(powerFade, setting(power) > 0.5f && !bypassed ? 1.0f : 0.0f);
    turnTo(socketFade, setting(inputSocket) > 0.5f ? 1.0f : 0.0f);
    turnTo(muteFade, mutedNow ? 0.0f : 1.0f);
    turnTo(sidesFade, bypassed ? 1.0f : 0.0f);
    jump = false;
    const int loadsBefore = loadsDone.load();
    if (const auto wanted = knobs(); loading.load() == 0 && loadsDone.load() == loadsBefore)
        knobsNow = wanted;
    rack.setKnobs(knobsNow);
    const int chunk = static_cast<int>(wet[0].size());
    for (int done = 0; done < count; done += chunk)
        processChunk(audio, start + done, std::min(chunk, count - done));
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
            rack.setKnobs(knobsNow);
        }
        rack.process(wet[0].data(), wet[1].data(), count);
    }
    rackAwake = audible;

    // With only one jack used, the rack joins both sides in it, half of each.
    const bool mono = getTotalNumOutputChannels() < 2;
    for (size_t i = 0; i < samples; ++i) {
        const float on = powerFade.getNextValue(), loud = muteFade.getNextValue();
        const float half = 0.5f * (wet[0][i] + wet[1][i]);
        for (size_t c = 0; c < 2; ++c) {
            const float volts = mono ? half : wet[c][i];
            const float rackOut = audible ? loud * juce::jlimit(-ceiling, ceiling, volts / toVolts) : 0.0f;
            dry[c][i] += on * (rackOut - dry[c][i]);
        }
    }
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        audio.copyFrom(channel, start, dry[channel % 2].data(), count);
}

Patch RackProcessor::current() const {
    Patch patch;
    for (size_t i = 0; i < patch.on.size(); ++i)
        patch.on[i] = setting(effectOn[i]) > 0.5f;
    for (size_t i = 0; i < patch.values.size(); ++i)
        patch.values[i] = std::round(setting(values[i]));  // JUCE keeps some a hair off, 58.999996 for 59
    patch.pedal = pedalNow.load();
    const juce::ScopedLock us(nameLock);
    patch.name = nameNow;
    return patch;
}

void RackProcessor::loadPatch(int slot) {
    forgetMidi();
    load(slot);
}

// What the pedals did before a patch or a song was chosen here does not count.
void RackProcessor::forgetMidi() noexcept {
    wantedSlot = -1;
    pedalPosition = -1;
    mutedNow = false;
}

void RackProcessor::dropEdits() {
    forgetMidi();
    Patch before;
    {
        const juce::ScopedLock us(nameLock);
        before = kept;
    }
    use(before, slot());
}

juce::Result RackProcessor::writePatch(int to) {
    const auto patch = current();
    const auto result = bank.write(to, patch);
    if (result.wasOk() && to == slot())
        keep(patch);
    return result;
}

void RackProcessor::keep(const Patch& patch) {
    const juce::ScopedLock us(nameLock);
    kept = patch;
}

void RackProcessor::use(const Patch& patch, int slot) {
    {
        const Loading guard(*this);
        const auto turn = [this](const char* id, float value) {
            auto* parameter = params.getParameter(id);
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        };
        for (size_t i = 0; i < patch.on.size(); ++i)
            turn(kEffects[i].on, patch.on[i] ? 1.0f : 0.0f);
        for (size_t i = 0; i < patch.values.size(); ++i)
            turn(kControls[i].id, patch.values[i]);
        slotNow = slot;
        setPedal(patch.pedal);
        rename(patch.name);
        keep(patch);
    }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

// What the pedals do while this runs stays for the next time.
void RackProcessor::followMidi() {
    if (int wanted = wantedSlot; wanted >= 0) {
        load(wanted);
        wantedSlot.compare_exchange_strong(wanted, -1);
    }
    int position = pedalPosition;
    if (position < 0 || wantedSlot >= 0)
        return;
    if (const int pedal = pedalNow; pedal > 0) {
        const auto& control = kControls[static_cast<size_t>(pedal - 1)];
        moveSetting(control.id, atPedal(control, position));
    }
    pedalPosition.compare_exchange_strong(position, -1);
}

void RackProcessor::moveSetting(const char* id, float value) {
    auto* parameter = params.getParameter(id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    parameter->endChangeGesture();
}

// These three are not settings, so a music program has to be told that the song has changed. Not while a patch or a song
// loads: that it knows.
void RackProcessor::tellProgram() {
    if (loading.load() == 0)
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void RackProcessor::setMidi(Midi midi) {
    midiChannel = midi.channel;
    omni = midi.omni;
    expression = midi.expression;
    mutePedal = midi.mute;
    tellProgram();
}

void RackProcessor::rename(const std::string& name) {
    {
        const juce::ScopedLock us(nameLock);
        nameNow = tidyName(name);
    }
    tellProgram();
}

void RackProcessor::setPedal(int pedal) {
    pedalNow = pedal > 0 && pedal <= static_cast<int>(kControls.size()) ? pedal : 0;
    tellProgram();
}

// Music programs choose the slot again after they open a song. That must not drop the song's edits.
void RackProcessor::setCurrentProgram(int index) {
    if (index != slot() && juce::isPositiveAndBelow(index, kPatches))
        loadPatch(index);
}

const juce::String RackProcessor::getProgramName(int index) {
    if (!juce::isPositiveAndBelow(index, kPatches))
        return {};
    return (juce::String(slotName(index)) + " " + readable(bank.read(index).name)).trimEnd();
}

void RackProcessor::getStateInformation(juce::MemoryBlock& out) {
    auto song = params.copyState();
    const auto patch = current();
    song.setProperty("slot", slot(), nullptr);
    song.setProperty("name", juce::String(patch.name), nullptr);
    song.setProperty("pedal", patch.pedal, nullptr);
    song.setProperty("channel", midiChannel.load(), nullptr);
    song.setProperty("omni", omni ? 1 : 0, nullptr);
    song.setProperty("expression", expression.load(), nullptr);
    song.setProperty("mute_pedal", mutePedal.load(), nullptr);
    if (const auto xml = song.createXml())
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
    forgetMidi();
    const Loading guard(*this);
    params.replaceState(song);
    const int slot = song["slot"];
    slotNow = juce::isPositiveAndBelow(slot, kPatches) ? slot : 0;
    setPedal(song["pedal"]);
    rename(song.getProperty("name", "No Name").toString().toStdString());
    keep(current());
    const auto known = [&song](const char* name, int least, int most, int otherwise) {
        const int value = song.getProperty(name, otherwise);
        return value >= least && value <= most ? value : otherwise;
    };
    const Midi usual;
    setMidi({known("channel", 1, 16, usual.channel), known("omni", 0, 1, usual.omni) != 0,
             known("expression", 0, kControllers - 1, usual.expression),
             known("mute_pedal", 0, kControllers - 1, usual.mute)});
}

juce::AudioProcessorEditor* RackProcessor::createEditor() { return new RackEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackProcessor(); }
