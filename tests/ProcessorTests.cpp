// The app and plugin as a host sees them.
#include "Signals.h"
#include "plugin/PluginProcessor.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <thread>

using Catch::Approx;

namespace {
constexpr double kRate = 48000.0;
constexpr int kBlock = 128;

void set(RackProcessor& p, const char* id, float value) {
    auto* parameter = p.params.getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

float get(RackProcessor& p, const char* id) { return p.params.getRawParameterValue(id)->load(); }

juce::AudioProcessor::BusesLayout layout(int in, int out) {
    juce::AudioProcessor::BusesLayout l;
    l.inputBuses.add(juce::AudioChannelSet::canonicalChannelSet(in));
    l.outputBuses.add(juce::AudioChannelSet::canonicalChannelSet(out));
    return l;
}

// A host with a mono or stereo track.
struct Host {
    juce::ScopedJuceInitialiser_GUI juce;
    RackProcessor rack;
    int inputs, outputs, size, position = 0;
    int socket = 0;         // the input that the guitar is on: left or right
    bool bypassed = false;  // by the host's own button

    explicit Host(int ins = 1, int outs = 2, int blockSize = kBlock) : inputs(ins), outputs(outs), size(blockSize) {
        for (auto* setting : rack.getParameters())  // not on a patch
            setting->setValueNotifyingHost(setting->getDefaultValue());
        REQUIRE(rack.setBusesLayout(layout(ins, outs)));
        rack.prepareToPlay(kRate, size);
    }

    // Plays signal(sample number) into one input and returns every output channel. "messages" adds a block's MIDI, given the
    // number of the block's first sample.
    template <typename Signal>
    std::vector<std::vector<double>> play(double seconds, Signal&& signal,
                                          const std::function<void(juce::MidiBuffer&, int)>& messages = {}) {
        std::vector<std::vector<double>> out(static_cast<size_t>(outputs));
        juce::AudioBuffer<float> audio(std::max(inputs, outputs), size);
        for (int block = 0; block < static_cast<int>(seconds * kRate) / size; ++block) {
            juce::MidiBuffer midi;
            if (messages)
                messages(midi, position);
            audio.clear();
            for (int i = 0; i < size; ++i)
                audio.setSample(socket, i, static_cast<float>(signal(position++)));
            bypassed ? rack.processBlockBypassed(audio, midi) : rack.processBlock(audio, midi);
            for (int c = 0; c < outputs; ++c)
                for (int i = 0; i < size; ++i)
                    out[static_cast<size_t>(c)].push_back(audio.getSample(c, i));
        }
        return out;
    }

    // One silent block with these messages in it, and then the timer.
    void send(std::initializer_list<juce::MidiMessage> messages) {
        play(size / kRate * 1.01, [](int) { return 0.0; }, [&](juce::MidiBuffer& midi, int) {
            for (int at = 5; const auto& message : messages)
                midi.addEvent(message, at += 5);
        });
        rack.followMidi();
    }
};

juce::MidiMessage program(int number, int channel = 1) { return juce::MidiMessage::programChange(channel, number); }
juce::MidiMessage controller(int number, int value, int channel = 1) {
    return juce::MidiMessage::controllerEvent(channel, number, value);
}

auto sine(double hz, double peak) {
    return [=](int i) { return peak * std::sin(2.0 * std::numbers::pi * std::fmod(hz * i / kRate, 1.0)); };
}

// Every control of every effect, each at a value of its own.
const std::map<const char*, float> kAllMoved{
    {"df_on", 1.0f}, {"df_sens", 61.0f},  {"df_cutoff", 42.0f}, {"df_q", 73.0f},  {"df_up", 0.0f},
    {"cs_on", 1.0f}, {"cs_attack", 34.0f}, {"cs_sustain", 85.0f},
    {"od_on", 1.0f}, {"od_tone", 26.0f},  {"od_drive", 37.0f},  {"od_turbo", 1.0f},
    {"ds_on", 1.0f}, {"ds_tone", 68.0f},  {"ds_dist", 19.0f},
    {"ph_on", 1.0f}, {"ph_rate", 81.0f},  {"ph_depth", 92.0f},  {"ph_resonance", 13.0f},
    {"eq_on", 1.0f}, {"eq_hi", -14.0f},   {"eq_mid", 25.0f},    {"eq_lo", 36.0f}, {"eq_level", 57.0f},
    {"dd_on", 1.0f}, {"dd_level", 48.0f}, {"dd_time", 123.0f},  {"dd_feedback", 63.0f},
    {"dc_on", 1.0f}, {"dc_rate", 71.0f},  {"dc_depth", 82.0f},  {"dc_level", 93.0f}, {"dc_predelay", 24.0f},
    {"dc_feedback", 15.0f}, {"master_volume", 59.0f}, {"output_socket", 1.0f}};

unit::Knobs allMoved() {
    unit::Knobs k;
    k.filter = {true, 61, 42, 73, false};
    k.compressor = {true, 34, 85};
    k.overdrive = {true, 26, 37, true};
    k.distortion = {true, 68, 19};
    k.phaser = {true, 81, 92, 13};
    k.equalizer = {true, -14, 25, 36, 57};
    k.delay = {true, 48, 123, 63};
    k.chorus = {true, 71, 82, 93, 24, 15};
    k.masterVolume = 59;
    k.socket = unit::Socket::lineOut;
    return k;
}

// The largest difference between the app and the unit itself, on either side, while both play the same note. INPUT LEVEL
// is a gain before the unit.
double differenceFromUnit(Host& host, const unit::Knobs& knobs, double before = 1.0) {
    const auto note = sine(220, 0.05);
    unit::Rack alone;
    alone.prepare(kRate, kBlock);
    alone.setKnobs(knobs);
    host.rack.prepareToPlay(kRate, kBlock);
    host.position = 0;
    const auto found = host.play(0.5, note);
    std::vector<float> left(found[0].size()), right(found[0].size());
    for (size_t i = 0; i < left.size(); ++i)
        // In the app's own steps: a converter's 12 bits can turn the last digit of a sample into one step of 1.2 mV.
        left[i] = static_cast<float>(note(static_cast<int>(i))) * static_cast<float>(before) *
                  static_cast<float>(unit::kVoltsAtFullScale);
    for (size_t start = 0; start < left.size(); start += kBlock)
        alone.process(left.data() + start, right.data() + start, kBlock);
    double worst = 0.0;
    for (size_t i = 0; i < left.size(); ++i)
        worst = std::max({worst, std::abs(found[0][i] - left[i] / unit::kVoltsAtFullScale),
                          std::abs(found[1][i] - right[i] / unit::kVoltsAtFullScale)});
    return worst;
}

juce::MemoryBlock save(RackProcessor& p) {
    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    return saved;
}
void open(RackProcessor& p, const juce::MemoryBlock& saved) {
    p.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
}

// The same noise every time, between -1 and 1.
double noise(int i) {
    juce::Random random(i);
    return 2.0 * random.nextDouble() - 1.0;
}
}  // namespace

TEST_CASE("a guitar on a mono or stereo track comes out of both speakers") {
    for (const int inputs : {1, 2}) {
        INFO(inputs << " inputs");
        Host host(inputs, 2);
        const auto out = host.play(0.5, sine(440, 0.05));
        CHECK(rms(out[0]) > 0.01);
        CHECK(out[0] == out[1]);
        // The same with the power off.
        set(host.rack, "power", 0);
        host.play(0.1, sine(440, 0.05));
        const auto bypassed = host.play(0.1, sine(440, 0.05));
        CHECK(rms(bypassed[0]) > 0.01);
        CHECK(bypassed[0] == bypassed[1]);
    }
    Host mono(1, 1);
    CHECK(rms(mono.play(0.5, sine(440, 0.05))[0]) > 0.01);
}

TEST_CASE("refuses other speaker layouts") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const RackProcessor rack;
    CHECK(rack.checkBusesLayoutSupported(layout(1, 1)));
    CHECK(rack.checkBusesLayoutSupported(layout(1, 2)));
    CHECK(rack.checkBusesLayoutSupported(layout(2, 1)));
    CHECK(rack.checkBusesLayoutSupported(layout(2, 2)));
    CHECK_FALSE(rack.checkBusesLayoutSupported(layout(6, 6)));
    CHECK_FALSE(rack.checkBusesLayoutSupported(layout(1, 6)));
}

TEST_CASE("with the effect off it is as loud as the guitar") {
    Host host;
    set(host.rack, "od_on", 0);
    host.play(0.5, sine(1000, 0.1));
    const auto out = host.play(0.48, sine(1000, 0.1));
    CHECK(toDb(amplitudeAt(out[0], kRate, 1000)) == Approx(-20.0).margin(0.5));
}

TEST_CASE("POWER off passes the guitar through unchanged") {
    Host host;
    set(host.rack, "power", 0);
    host.play(0.1, noise);
    const int from = host.position, late = host.rack.getLatencySamples();
    const auto out = host.play(0.1, noise)[0];
    double worst = 0.0;
    for (size_t i = 0; i < out.size(); ++i)
        worst = std::max(worst, std::abs(out[i] - noise(from + static_cast<int>(i) - late)));
    CHECK(worst < 1e-4);
}

TEST_CASE("a host's own bypass keeps the timing and both channels") {
    Host host(2, 2);
    const int late = host.rack.getLatencySamples();
    REQUIRE(late > 0);
    REQUIRE(late < kBlock);
    juce::AudioBuffer<float> audio(2, kBlock);
    audio.clear();
    audio.setSample(0, 0, 0.5f);
    audio.setSample(1, 0, -0.25f);
    juce::MidiBuffer midi;
    host.rack.processBlockBypassed(audio, midi);
    CHECK(audio.getSample(0, late) == Approx(0.5));
    CHECK(audio.getSample(1, late) == Approx(-0.25));
    CHECK(audio.getMagnitude(0, late) == 0.0f);
}

TEST_CASE("INPUT chooses the side of a stereo track that the guitar is on") {
    for (const float power : {1.0f, 0.0f})
        for (const int socket : {0, 1})
            for (const int chosen : {0, 1}) {
                CAPTURE(power, socket, chosen);
                Host host(2, 2);
                host.socket = socket;
                set(host.rack, "power", power);
                set(host.rack, "input_socket", static_cast<float>(chosen));
                host.play(0.2, sine(220, 0.1));
                const auto out = host.play(0.1, sine(220, 0.1));
                for (const auto& speaker : out)
                    CHECK((rms(speaker) > 0.01) == (socket == chosen));
            }
    Host mono(1, 2);
    set(mono.rack, "input_socket", 1);
    mono.play(0.2, sine(220, 0.1));
    CHECK(rms(mono.play(0.1, sine(220, 0.1))[0]) > 0.01);  // there is only one to choose
}

TEST_CASE("INPUT and a host's own bypass switch without a click") {
    const auto note = sine(200, 0.1);
    const std::pair<const char*, void (*)(Host&, bool)> switches[] = {
        {"INPUT", [](Host& h, bool on) { set(h.rack, "input_socket", on ? 1.0f : 0.0f); }},
        {"bypass", [](Host& h, bool on) { h.bypassed = on; }},
    };
    for (const auto& [name, flick] : switches)
        for (const float drive : {0.0f, 100.0f})
            for (const int channels : {1, 2}) {
                CAPTURE(name, drive, channels);
                Host host(channels, 2);
                set(host.rack, "od_drive", drive);
                const auto before = host.play(0.5, note);
                flick(host, true);
                const auto there = host.play(0.1, note);
                const auto between = host.play(0.1, note);
                flick(host, false);
                const auto back = host.play(0.1, note);
                for (const size_t c : {0u, 1u}) {
                    CAPTURE(c);
                    const double steady = std::max(
                        largestStep(std::vector<double>(before[c].end() - 4800, before[c].end())), largestStep(between[c]));
                    CHECK(largestStep(there[c]) <= 1.5 * steady);
                    CHECK(largestStep(back[c]) <= 1.5 * steady);
                    CHECK(std::abs(there[c].front() - before[c].back()) <= 1.5 * steady);
                    CHECK(std::abs(back[c].front() - between[c].back()) <= 1.5 * steady);
                }
            }
}

TEST_CASE("POWER switches without a click") {
    for (const float drive : {0.0f, 100.0f}) {
        INFO("drive " << drive);
        Host host;
        set(host.rack, "od_drive", drive);
        const auto note = sine(200, 0.1);
        const auto on = host.play(0.5, note)[0];
        set(host.rack, "power", 0);
        const auto falling = host.play(0.1, note)[0];
        const auto off = host.play(0.1, note)[0];
        set(host.rack, "power", 1);
        const auto rising = host.play(0.1, note)[0];
        const double steady =
            std::max(largestStep(std::vector<double>(on.end() - 4800, on.end())), largestStep(off));
        CHECK(largestStep(falling) <= 1.5 * steady);
        CHECK(largestStep(rising) <= 1.5 * steady);
        CHECK(std::abs(falling.front() - on.back()) <= 1.5 * steady);
        CHECK(std::abs(rising.front() - off.back()) <= 1.5 * steady);
    }
}

TEST_CASE("the output never passes the safe ceiling") {
    Host host;
    set(host.rack, "input_level", 24);
    set(host.rack, "od_drive", 100);
    set(host.rack, "master_volume", 100);
    set(host.rack, "output_socket", 1);
    // The rack's own chips clip before a normal sound gets this loud at NORMAL. LINE OUT makes the top louder after them,
    // and the capacitors move the middle of narrow pulses away from 0 V.
    const auto pulses = [](int i) { return i % 100 < 10 ? 1.0 : -1.0; };
    double loudest = 0.0;
    for (const float on : {1.0f, 0.0f}) {
        set(host.rack, "od_on", on);
        const auto out = host.play(0.5, pulses);
        for (const double v : out[0])
            loudest = std::max(loudest, std::abs(v));
    }
    CHECK(loudest <= 0.8911);
    CHECK(loudest > 0.88);  // and it does reach it, so the limit is doing the work
}

TEST_CASE("invalid samples never reach the speakers") {
    for (const float power : {1.0f, 0.0f}) {
        INFO("power " << power);
        Host host;
        set(host.rack, "power", power);
        const auto bad = host.play(0.1, [](int i) { return i % 3 == 0 ? std::nan("") : HUGE_VAL; })[0];
        CHECK(std::all_of(bad.begin(), bad.end(), [](double v) { return std::isfinite(v); }));
        host.play(0.5, sine(440, 0.05));
        CHECK(rms(host.play(0.1, sine(440, 0.05))[0]) > 0.01);
        CHECK(std::isfinite(host.rack.inputPeakDb()));
    }
}

TEST_CASE("a project reopens with exactly the same settings") {
    auto wanted = kAllMoved;
    wanted.insert({{"power", 0.0f}, {"input_socket", 1.0f}, {"input_level", -7.5f}});
    juce::MemoryBlock saved;
    {
        Host host;
        for (const auto& [id, value] : wanted)
            set(host.rack, id, value);
        host.rack.getStateInformation(saved);
    }
    Host reopened;
    reopened.rack.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (const auto& [id, value] : wanted) {
        INFO(id);
        CHECK(get(reopened.rack, id) == Approx(value));
    }

    std::vector<char> garbage(100);
    for (size_t i = 0; i < garbage.size(); ++i)
        garbage[i] = static_cast<char>(i * 37 + 11);
    reopened.rack.setStateInformation(garbage.data(), 100);
    reopened.rack.setStateInformation(nullptr, 0);
    for (const auto& [id, value] : wanted)
        CHECK(get(reopened.rack, id) == Approx(value));
}

// A music program may send a switch any value from 0 to 1.
TEST_CASE("a song puts every setting back, whatever the music program had sent") {
    Host host;
    juce::MemoryBlock song;
    host.rack.getStateInformation(song);
    for (auto* setting : host.rack.getParameters()) {
        const float before = setting->getValue();
        for (const float sent : {0.3f, 0.7f}) {
            INFO(setting->getName(50).toStdString() << " after " << sent);
            setting->setValueNotifyingHost(sent);
            host.rack.setStateInformation(song.getData(), static_cast<int>(song.getSize()));
            CHECK(setting->getValue() == Approx(before));
        }
    }
}

TEST_CASE("every control means the same in the app as in the unit") {
    Host host;
    CHECK(differenceFromUnit(host, allMoved()) > 1e-3);  // they do change the sound
    for (const auto& [id, value] : kAllMoved)
        set(host.rack, id, value);
    CHECK(differenceFromUnit(host, allMoved()) < 1e-5);
}

// Saved by version 0.1.2.
TEST_CASE("a song made with stage 1 opens unchanged") {
    const auto song = juce::parseXML(R"(<?xml version="1.0" encoding="UTF-8"?>
<RackEight>
  <PARAM id="input_level" value="-7.5"/>
  <PARAM id="input_socket" value="0.0"/>
  <PARAM id="master_volume" value="41.0"/>
  <PARAM id="od_drive" value="12.0"/>
  <PARAM id="od_on" value="1.0"/>
  <PARAM id="od_tone" value="83.0"/>
  <PARAM id="od_turbo" value="1.0"/>
  <PARAM id="power" value="1.0"/>
</RackEight>)");
    REQUIRE(song != nullptr);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*song, saved);

    Host host;
    for (const auto& [id, value] : kAllMoved)  // whatever was playing before
        set(host.rack, id, value);
    host.rack.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (const auto& [id, value] : std::map<const char*, float>{{"input_level", -7.5f}, {"master_volume", 41.0f},
                                                                {"od_drive", 12.0f},    {"od_on", 1.0f},
                                                                {"od_tone", 83.0f},     {"od_turbo", 1.0f}}) {
        INFO(id);
        CHECK(get(host.rack, id) == Approx(value));
    }
    for (const char* id : {"df_on", "cs_on", "ds_on", "ph_on", "eq_on", "dd_on", "dc_on", "output_socket"}) {
        INFO(id);
        CHECK(get(host.rack, id) == 0.0f);
    }
    CHECK(host.rack.current().name == "No Name");
    CHECK(host.rack.slot() == 0);
    unit::Knobs wanted;
    wanted.overdrive = {true, 83, 12, true};
    wanted.masterVolume = 41;
    CHECK(differenceFromUnit(host, wanted, std::pow(10.0, -7.5 / 20.0)) < 1e-5);
}

// Up to 0.2.1 MASTER VOLUME was a plain gain, volume / 70. Now it is the rack's own chip.
TEST_CASE("a song made with 0.2.1 opens unchanged") {
    for (const int volume : {50, 70, 100}) {
        CAPTURE(volume);
        const auto song = juce::parseXML(juce::String(R"(<?xml version="1.0" encoding="UTF-8"?>
<RackEight>
  <PARAM id="cs_attack" value="50.0"/><PARAM id="cs_on" value="1.0"/><PARAM id="cs_sustain" value="64.0"/>
  <PARAM id="df_cutoff" value="50.0"/><PARAM id="df_on" value="0.0"/><PARAM id="df_q" value="50.0"/>
  <PARAM id="df_sens" value="50.0"/><PARAM id="df_up" value="1.0"/>
  <PARAM id="ds_dist" value="50.0"/><PARAM id="ds_on" value="0.0"/><PARAM id="ds_tone" value="50.0"/>
  <PARAM id="eq_hi" value="12.0"/><PARAM id="eq_level" value="70.0"/><PARAM id="eq_lo" value="0.0"/>
  <PARAM id="eq_mid" value="-8.0"/><PARAM id="eq_on" value="1.0"/>
  <PARAM id="input_level" value="0.0"/><PARAM id="input_socket" value="0.0"/>
  <PARAM id="master_volume" value="VOLUME"/>
  <PARAM id="od_drive" value="35.0"/><PARAM id="od_on" value="1.0"/><PARAM id="od_tone" value="60.0"/>
  <PARAM id="od_turbo" value="0.0"/>
  <PARAM id="ph_depth" value="50.0"/><PARAM id="ph_on" value="0.0"/><PARAM id="ph_rate" value="50.0"/>
  <PARAM id="ph_resonance" value="50.0"/><PARAM id="power" value="1.0"/>
</RackEight>)").replace("VOLUME", juce::String(volume)));
        REQUIRE(song != nullptr);
        juce::MemoryBlock saved;
        juce::AudioProcessor::copyXmlToBinary(*song, saved);
        Host host;
        for (const auto& [id, value] : kAllMoved)
            set(host.rack, id, value);
        host.rack.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        CHECK(get(host.rack, "dd_on") == 0.0f);
        CHECK(get(host.rack, "dc_on") == 0.0f);
        CHECK(get(host.rack, "output_socket") == 0.0f);
        CHECK(host.rack.current().name == "No Name");

        unit::Knobs then;  // as 0.2.1 played it: what comes out of SEND, times volume / 70
        then.compressor = {true, 50, 64};
        then.overdrive = {true, 60, 35, false};
        then.equalizer = {true, 12, -8, 0, 70};
        then.socket = unit::Socket::send;
        unit::Rack old;
        old.prepare(kRate, kBlock);
        old.setKnobs(then);
        const auto note = sine(440, 0.05);
        host.rack.prepareToPlay(kRate, kBlock);
        host.position = 0;
        const auto found = host.play(0.5, note)[0];
        std::vector<float> left(found.size()), right(found.size());
        for (size_t i = 0; i < left.size(); ++i)
            left[i] = static_cast<float>(note(static_cast<int>(i)) * unit::kVoltsAtFullScale);
        for (size_t start = 0; start < left.size(); start += kBlock)
            old.process(left.data() + start, right.data() + start, kBlock);
        const std::vector<double> before(left.end() - 9600, left.end()), now(found.end() - 9600, found.end());
        CHECK(toDb(rms(now)) == Approx(toDb(rms(before) * volume / 70.0 / unit::kVoltsAtFullScale)).margin(0.5));
    }
}

TEST_CASE("no setting has changed its default") {
    Host host;
    for (const auto& [id, value] : std::map<const char*, float>{
             {"df_on", 0.0f}, {"df_sens", 50.0f}, {"df_cutoff", 50.0f}, {"df_q", 50.0f}, {"df_up", 1.0f},
             {"cs_on", 0.0f}, {"cs_attack", 50.0f}, {"cs_sustain", 50.0f}, {"od_on", 1.0f}, {"ds_on", 0.0f},
             {"ds_tone", 50.0f}, {"ds_dist", 50.0f}, {"ph_on", 0.0f}, {"ph_rate", 50.0f}, {"ph_depth", 50.0f},
             {"ph_resonance", 50.0f}, {"eq_on", 0.0f}, {"eq_hi", 0.0f}, {"eq_mid", 0.0f}, {"eq_lo", 0.0f},
             {"eq_level", 100.0f}, {"dd_on", 0.0f}, {"dd_level", 59.0f}, {"dd_time", 300.0f}, {"dd_feedback", 42.0f},
             {"dc_on", 0.0f}, {"dc_rate", 38.0f}, {"dc_depth", 58.0f}, {"dc_level", 100.0f}, {"dc_predelay", 35.0f},
             {"dc_feedback", 0.0f}, {"master_volume", 70.0f}, {"output_socket", 0.0f}}) {
        INFO(id);
        CHECK(get(host.rack, id) == Approx(value));
    }
}

TEST_CASE("tells the host how late it is") {
    Host host;
    unit::Rack rack;
    rack.prepare(kRate, kBlock);
    CHECK(host.rack.getLatencySamples() == rack.latencySamples());
}

TEST_CASE("the meter shows the level after INPUT LEVEL, and falls 20 dB per second") {
    Host host;
    host.play(0.1, sine(1000, 0.1));
    CHECK(host.rack.inputPeakDb() == Approx(-20.0).margin(0.3));
    set(host.rack, "input_level", 12);
    host.play(0.2, sine(1000, 0.1));
    CHECK(host.rack.inputPeakDb() == Approx(-8.0).margin(0.3));
    host.play(0.5, [](int) { return 0.0; });
    CHECK(host.rack.inputPeakDb() == Approx(-18.0).margin(0.3));
}

TEST_CASE("MASTER VOLUME 70 is unity, and turning it does not click") {
    Host host;
    set(host.rack, "od_on", 0);
    const auto note = sine(200, 0.1);
    const auto before = host.play(0.5, note)[0];
    set(host.rack, "master_volume", 35);
    const auto during = host.play(0.1, note)[0];
    host.play(0.1, note);
    const auto after = host.play(0.1, note)[0];
    CHECK(toDb(rms(after) / rms(std::vector<double>(before.end() - 4800, before.end()))) ==
          Approx(20.0 * std::log10(unit::masterGain(unit::masterVolts(35)) / unit::masterGain(unit::masterVolts(70)))).margin(0.1));
    CHECK(largestStep(during) <= 1.5 * largestStep(std::vector<double>(before.end() - 4800, before.end())));
}

TEST_CASE("the chorus is stereo on a stereo track, and one speaker gets half of each side") {
    for (const auto& [inputs, socket] : {std::pair{1, 0.0f}, std::pair{1, 1.0f}, std::pair{2, 0.0f}}) {
        CAPTURE(inputs, socket);
        const auto play = [inputs = inputs, socket = socket](int outputs) {
            Host host(inputs, outputs);
            set(host.rack, "od_on", 0);
            set(host.rack, "dc_on", 1);
            set(host.rack, "dc_feedback", 50);
            set(host.rack, "output_socket", socket);
            host.play(0.3, sine(330, 0.05));
            return host.play(0.3, sine(330, 0.05));
        };
        const auto stereo = play(2), mono = play(1);
        double apart = 0.0, worst = 0.0;
        for (size_t i = 0; i < mono[0].size(); ++i) {
            apart = std::max(apart, std::abs(stereo[0][i] - stereo[1][i]));
            worst = std::max(worst, std::abs(mono[0][i] - (stereo[0][i] + stereo[1][i]) / 2.0));
        }
        CHECK(apart > 0.01);
        CHECK(worst < 1e-6);
    }
}

TEST_CASE("OUTPUT chooses the socket") {
    const auto level = [](float socket) {
        Host host;
        set(host.rack, "od_on", 0);
        set(host.rack, "output_socket", socket);
        host.play(0.3, sine(3000, 0.05));
        return toDb(rms(host.play(0.1, sine(3000, 0.05))[0]));
    };
    CHECK(level(1.0f) - level(0.0f) == Approx(8.1).margin(0.3));  // the bright bump of a guitar speaker
}

TEST_CASE("POWER off and on brings back no old echo") {
    const auto silence = [](int) { return 0.0; };
    Host host;
    set(host.rack, "od_on", 0);
    for (const auto& [id, value] : {std::pair{"dd_on", 1.0f}, std::pair{"dd_level", 100.0f}, std::pair{"dd_time", 1000.0f},
                                    std::pair{"dd_feedback", 100.0f}, std::pair{"dc_on", 1.0f}, std::pair{"dc_feedback", 100.0f}})
        set(host.rack, id, value);
    host.play(1.5, sine(440, 0.1));
    const auto echo = host.play(0.5, silence)[0];
    CHECK(toDb(rms(echo)) > -40.0);
    set(host.rack, "power", 0);
    host.play(0.1, silence);
    set(host.rack, "power", 1);
    CHECK(toDb(rms(host.play(1.5, silence)[0])) < -90.0);
}

TEST_CASE("a music program that asks to start afresh hears no old echo") {
    const auto silence = [](int) { return 0.0; };
    Host host;
    set(host.rack, "od_on", 0);
    for (const auto& [id, value] : {std::pair{"dd_on", 1.0f}, std::pair{"dd_level", 100.0f}, std::pair{"dd_time", 1000.0f},
                                    std::pair{"dd_feedback", 100.0f}, std::pair{"dc_on", 1.0f}, std::pair{"dc_feedback", 100.0f}})
        set(host.rack, id, value);
    host.play(1.5, sine(440, 0.1));
    REQUIRE(toDb(rms(host.play(0.5, silence)[0])) > -40.0);
    host.rack.reset();
    CHECK(toDb(rms(host.play(1.5, silence)[0])) < -90.0);
    CHECK(toDb(rms(host.play(0.5, sine(440, 0.1))[0])) > -30.0);  // and it plays on

    // With the POWER off the guitar is held back a moment, and that is old sound too.
    set(host.rack, "power", 0);
    host.play(0.5, noise);
    host.rack.reset();
    CHECK(rms(host.play(0.1, silence)[0]) == 0.0);
}

// Music programs ask, so that they do not cut a song off in the middle of an echo.
TEST_CASE("tells the host how long the echoes last") {
    const auto silence = [](int) { return 0.0; };
    Host host;
    set(host.rack, "od_on", 0);
    CHECK(host.rack.getTailLengthSeconds() == Approx(0.1));
    const auto after = [&](const char* id, float value) {
        set(host.rack, id, value);
        return host.rack.getTailLengthSeconds();
    };
    after("dd_time", 200);
    after("dd_feedback", 0);
    const double once = after("dd_on", 1), more = after("dd_feedback", 50), most = after("dd_feedback", 100);
    CHECK(once >= 0.3);
    CHECK(once < 0.8);
    CHECK(more > once);
    CHECK(most == Approx(0.1 + 0.2 * (1.0 + 60.0 / 3.6)).margin(0.2));
    CHECK(after("dd_time", 1000) == Approx(17.8).margin(0.5));
    after("dd_time", 200);

    // What is left by then is 60 dB down.
    host.play(1.0, sine(440, 0.1));
    const double loud = toDb(rms(host.play(0.1, sine(440, 0.1))[0]));
    host.play(most, silence);
    const double left = toDb(rms(host.play(0.2, silence)[0]));
    CHECK(left < loud - 55.0);
    set(host.rack, "dd_on", 0);
    set(host.rack, "dc_feedback", 100);
    CHECK(after("dc_on", 1) > 3.0);  // the chorus rings on, too
    CHECK(host.rack.getTailLengthSeconds() <= 20.1);
    CHECK(after("dc_feedback", 0) < 0.2);
}

TEST_CASE("a new song starts on A-1-1") {
    const juce::ScopedJuceInitialiser_GUI juce;
    RackProcessor rack;
    CHECK(rack.slot() == 0);
    CHECK(rack.current() == rack.patches().read(0));
    CHECK(rack.current().name == "Tune Up?");
}

TEST_CASE("each of the 128 patches loads as it is stored") {
    Host host;
    for (int slot = kPatches - 1; slot >= 0; --slot) {
        INFO(slotName(slot));
        const int before = host.rack.loads();
        host.rack.loadPatch(slot);
        CHECK(host.rack.slot() == slot);
        CHECK(host.rack.current() == factoryPatches()[static_cast<size_t>(slot)]);
        CHECK(host.rack.loads() == before + 1);
    }
}

TEST_CASE("loading a patch leaves the inputs, the output and POWER alone") {
    Host host;
    const std::map<const char*, float> own{
        {"power", 0.0f}, {"input_socket", 1.0f}, {"input_level", -7.5f}, {"output_socket", 1.0f}};
    for (const auto& [id, value] : own)
        set(host.rack, id, value);
    host.rack.loadPatch(20);
    for (const auto& [id, value] : own) {
        INFO(id);
        CHECK(get(host.rack, id) == Approx(value));
    }
}

TEST_CASE("a stored patch is there for every other copy") {
    Host host;
    RackProcessor other;
    host.rack.loadPatch(9);
    set(host.rack, "cs_attack", 11);
    set(host.rack, "dd_time", 777);
    set(host.rack, "ph_on", 1);
    host.rack.rename("Mine");
    const auto mine = host.rack.current();
    CHECK(host.rack.writePatch(5).wasOk());
    CHECK(host.rack.slot() == 9);
    CHECK(host.rack.current() == mine);
    other.loadPatch(5);
    CHECK(other.current() == mine);
    CHECK(other.current().values[4] == 11.0f);
    CHECK(other.current().name == "Mine");
}

TEST_CASE("names and pedal targets keep to the rack's limits") {
    Host host;
    host.rack.rename("A name that is far too long");
    CHECK(host.rack.current().name == "A name that is f");
    host.rack.setPedal(27);
    CHECK(host.rack.current().pedal == 27);
    for (const int nowhere : {28, -1}) {
        host.rack.setPedal(1);
        host.rack.setPedal(nowhere);
        CHECK(host.rack.current().pedal == 0);
    }
}

TEST_CASE("a song reopens with edits that were never stored") {
    Host host;
    host.rack.loadPatch(9);
    set(host.rack, "cs_attack", 12);
    host.rack.rename("Mine");
    host.rack.setPedal(27);
    const auto edited = host.rack.current();
    const auto song = save(host.rack);
    for (const bool changedSince : {false, true}) {
        INFO(changedSince);
        if (changedSince)
            CHECK(PatchBank().write(9, factoryPatches()[40]).wasOk());
        RackProcessor reopened;
        const int before = reopened.loads();
        open(reopened, song);
        CHECK(reopened.loads() == before + 1);
        reopened.setCurrentProgram(9);  // as music programs do after opening a song
        CHECK(reopened.slot() == 9);
        CHECK(reopened.current() == edited);
    }
}

TEST_CASE("a song made with 0.3.0 opens unchanged") {
    juce::XmlElement song("RackEight");
    for (const auto& [id, value] : kAllMoved) {
        auto* setting = song.createNewChildElement("PARAM");
        setting->setAttribute("id", id);
        setting->setAttribute("value", value);
    }
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(song, saved);
    Host host;
    host.rack.loadPatch(33);
    open(host.rack, saved);
    CHECK(host.rack.slot() == 0);
    CHECK(host.rack.current().name == "No Name");
    CHECK(host.rack.current().pedal == 0);
    host.rack.setCurrentProgram(0);
    for (const auto& [id, value] : kAllMoved) {
        INFO(id);
        CHECK(get(host.rack, id) == Approx(value));
    }
    CHECK(differenceFromUnit(host, allMoved()) < 1e-5);
}

TEST_CASE("a song with nonsense in it still opens") {
    const auto song = juce::parseXML(R"(<RackEight slot="900" pedal="-4" name="A name of forty letters, which is a lot.">
  <PARAM id="cs_attack" value="12.0"/></RackEight>)");
    REQUIRE(song != nullptr);
    juce::MemoryBlock saved;
    juce::AudioProcessor::copyXmlToBinary(*song, saved);
    Host host;
    host.rack.loadPatch(33);
    open(host.rack, saved);
    CHECK(host.rack.slot() == 0);
    CHECK(host.rack.current().pedal == 0);
    CHECK(host.rack.current().name == "A name of forty");
    CHECK(get(host.rack, "cs_attack") == 12.0f);
}

TEST_CASE("the host's list has all 128") {
    Host host;
    REQUIRE(host.rack.getNumPrograms() == 128);
    CHECK(host.rack.getProgramName(0) == "A-1-1 Tune Up?");
    CHECK(host.rack.getProgramName(127) == "B-8-8 BYPASS");
    host.rack.setCurrentProgram(127);
    CHECK(host.rack.getCurrentProgram() == 127);
    CHECK(host.rack.current() == factoryPatches()[127]);
    for (const int nowhere : {-1, 128}) {
        host.rack.setCurrentProgram(nowhere);
        CHECK(host.rack.getCurrentProgram() == 127);
        CHECK(host.rack.getProgramName(nowhere).isEmpty());
    }
    auto odd = factoryPatches()[0];
    odd.name = "\x5c \x7e \x7f";
    CHECK(PatchBank().write(1, odd).wasOk());
    CHECK(host.rack.getProgramName(1) == juce::String(juce::CharPointer_UTF8("A-1-2 \xc2\xa5 \xe2\x86\x92 \xe2\x86\x90")));
}

TEST_CASE("a block that plays while a patch loads keeps the old sound") {
    struct Meanwhile : juce::AudioProcessorParameter::Listener {
        std::function<void()> then;
        void parameterValueChanged(int, float) override { then(); }
        void parameterGestureChanged(int, bool) override {}
    };
    Host loading, waiting;
    std::vector<std::vector<double>> during;
    for (auto* host : {&loading, &waiting}) {
        host->rack.loadPatch(0);
        host->play(0.3, sine(220, 0.05));
    }
    Meanwhile meanwhile;
    meanwhile.then = [&] { during = loading.play(0.05, sine(220, 0.05)); };
    auto* last = loading.rack.params.getParameter("master_volume");  // by now, the others have changed
    last->addListener(&meanwhile);
    loading.rack.loadPatch(5);
    last->removeListener(&meanwhile);
    REQUIRE_FALSE(during.empty());
    CHECK(during == waiting.play(0.05, sine(220, 0.05)));
    CHECK(loading.play(0.05, sine(220, 0.05)) != waiting.play(0.05, sine(220, 0.05)));
}

// The six worst jumps of 128 in the planning, 2.4 times at most.
TEST_CASE("changing patches while a note rings makes no click") {
    const auto note = sine(200, 0.1 / unit::kVoltsAtFullScale);
    const auto at = [](int bank, int number) { return (bank - 1) * 8 + number - 1; };
    const std::vector<std::pair<int, int>> jumps{{at(6, 2), at(3, 1)}, {at(2, 3), at(5, 5)}, {at(6, 7), at(7, 2)},
                                                 {at(3, 5), at(1, 7)}, {at(3, 6), at(8, 5)}, {at(6, 4), at(7, 6)}};
    for (const auto& [from, to] : jumps) {
        INFO(slotName(from) << " to " << slotName(to));
        const auto start = [](Host& host, int slot) {
            host.rack.loadPatch(slot);
            host.rack.prepareToPlay(kRate, kBlock);
        };
        Host changing, alone;
        start(changing, from);
        start(alone, to);
        const auto before = changing.play(0.7, note), second = alone.play(0.9, note);
        changing.rack.loadPatch(to);
        auto during = changing.play(0.9, note);
        for (size_t c = 0; c < 2; ++c) {
            during[c].insert(during[c].begin(), before[c].back());
            CHECK(largestStep(during[c]) <= 3.0 * std::max(largestStep(before[c]), largestStep(second[c])));
        }
    }
}

TEST_CASE("patches can be loaded while another thread plays", "[threads]") {
    Host host;
    const auto chord = strummedChord(0.5, kRate);
    std::atomic<bool> stop{false};
    std::atomic<int> played{0};
    float loudest = 0.0f;
    bool finite = true;
    std::thread player([&] {
        juce::AudioBuffer<float> audio(2, kBlock);
        juce::MidiBuffer midi;
        for (size_t at = 0; !stop; ++played) {
            for (int i = 0; i < kBlock; ++i, at = (at + 1) % chord.size())
                audio.setSample(0, i, static_cast<float>(chord[at] / unit::kVoltsAtFullScale));
            host.rack.processBlock(audio, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < kBlock; ++i) {
                    finite = finite && std::isfinite(audio.getSample(c, i));
                    loudest = std::max(loudest, std::abs(audio.getSample(c, i)));
                }
        }
    });
    for (int slot = 0; slot < kPatches; ++slot) {
        for (const int was = played; played < was + 3;)
            std::this_thread::yield();
        host.rack.loadPatch(slot);
    }
    stop = true;
    player.join();
    CHECK(finite);
    CHECK(loudest > 0.01f);
    CHECK(loudest <= static_cast<float>(unit::kCeiling) + 1e-6f);
}

TEST_CASE("program changes 0 to 127 are A-1-1 to B-8-8") {
    Host host;
    CHECK(host.rack.acceptsMidi());
    for (const bool powered : {true, false}) {
        set(host.rack, "power", powered ? 1.0f : 0.0f);
        for (const int number : {127, 0, 63, 64}) {
            INFO(number);
            host.send({program(number, 5)});
            CHECK(host.rack.slot() == number);
            CHECK(host.rack.current() == factoryPatches()[static_cast<size_t>(number)]);
        }
    }
    host.rack.setMidi({1, false, 16, 80});
    host.send({program(3, 5)});
    CHECK(host.rack.slot() == 64);
    host.send({program(3, 1)});
    CHECK(host.rack.slot() == 3);
    // The same patch again drops the edits, as on the rack.
    set(host.rack, "cs_attack", 1);
    host.send({program(3, 1)});
    CHECK(host.rack.current() == factoryPatches()[3]);
}

TEST_CASE("the pedal moves the control the patch chose") {
    struct Gestures : juce::AudioProcessorParameter::Listener {
        int began = 0, ended = 0, moved = 0;
        void parameterValueChanged(int, float) override { moved += began == ended + 1 ? 1 : 0; }
        void parameterGestureChanged(int, bool starting) override { ++(starting ? began : ended); }
    } gestures;
    Host host;
    host.send({program(29)});  // A-4-6, D.TIME
    host.rack.params.getParameter("dd_time")->addListener(&gestures);
    for (const auto& [position, wanted] : std::vector<std::pair<int, float>>{{0, 0.0f}, {64, 504.0f}, {127, 1000.0f}}) {
        INFO(position);
        host.send({controller(16, position)});
        CHECK(get(host.rack, "dd_time") == Approx(wanted));
    }
    host.rack.params.getParameter("dd_time")->removeListener(&gestures);
    CHECK(gestures.began == 3);  // so that a music program can record it
    CHECK(gestures.ended == 3);
    CHECK(gestures.moved == 3);
    for (const int other : {17, 1, 7}) {
        host.send({controller(other, 0)});
        CHECK(get(host.rack, "dd_time") == Approx(1000.0f));
    }
    host.send({program(27), controller(16, 0)});  // A-4-4, the volume
    CHECK(get(host.rack, "master_volume") == 0.0f);

    host.rack.loadPatch(32);
    for (const auto& [pedal, id] : std::vector<std::pair<int, const char*>>{{4, "df_up"}, {9, "od_turbo"}}) {
        host.rack.setPedal(pedal);
        for (const int position : {63, 64, 63}) {
            INFO(id << " " << position);
            host.send({controller(16, position)});
            CHECK(get(host.rack, id) == (position == 64 ? 1.0f : 0.0f));
        }
    }
    host.rack.setMidi({1, true, 11, 80});
    host.rack.setPedal(1);
    host.send({controller(16, 99)});
    CHECK(get(host.rack, "df_sens") != 78.0f);
    host.send({controller(11, 99)});
    CHECK(get(host.rack, "df_sens") == Approx(78.0f));

    host.rack.loadPatch(0);  // A-1-1, none
    host.send({controller(11, 99)});
    CHECK(host.rack.current() == factoryPatches()[0]);
    host.rack.setPedal(1);  // a position from before does not count
    host.send({});
    CHECK(get(host.rack, "df_sens") == 50.0f);
}

TEST_CASE("a pedal sweep sounds the same at any buffer size") {
    const auto play = [](int size, bool moving) {
        Host host(1, 2, size);
        host.rack.loadPatch(24);  // A-4-1, the filter's CUTOFF FREQ
        host.rack.prepareToPlay(kRate, size);
        return host.play(1.1, sine(220, 0.05), [=](juce::MidiBuffer& midi, int from) {
            for (int position = 0; moving && position < 128; ++position)
                if (const int at = 4801 + position * 375 - from; at >= 0 && at < size)
                    midi.addEvent(controller(16, position), at);
        });
    };
    const auto small = play(32, true), large = play(1024, true), still = play(1024, false);
    double worst = 0.0, moved = 0.0;
    for (size_t c = 0; c < 2; ++c)
        for (size_t i = 0; i < large[c].size(); ++i) {
            worst = std::max(worst, std::abs(small[c][i] - large[c][i]));
            moved = std::max(moved, std::abs(still[c][i] - large[c][i]));
        }
    CAPTURE(moved);
    CHECK(worst < 1e-3);
    CHECK(worst < 0.01 * moved);  // the sweep is heard, and heard the same
}

TEST_CASE("the last thing moved wins") {
    Host host;
    host.rack.loadPatch(29);
    host.send({controller(16, 64)});
    REQUIRE(get(host.rack, "dd_time") == Approx(504.0f));
    set(host.rack, "dd_time", 300);
    for (int block = 0; block < 10; ++block)
        host.send({});
    CHECK(get(host.rack, "dd_time") == Approx(300.0f));
}

TEST_CASE("a pedal moved right after a program change moves the new patch") {
    Host host, untouched;
    host.send({program(29), controller(16, 127)});
    CHECK(host.rack.slot() == 29);
    CHECK(get(host.rack, "dd_time") == Approx(1000.0f));
    host.send({controller(16, 0), program(29)});  // moved before it: forgotten
    CHECK(host.rack.current() == factoryPatches()[29]);

    // Until the timer has loaded the new patch, the pedal leaves the old one alone.
    const auto note = sine(220, 0.05);
    for (auto* each : {&host, &untouched}) {
        each->rack.loadPatch(27);  // the volume
        each->rack.prepareToPlay(kRate, kBlock);
        each->position = 0;
        each->play(0.2, note);
    }
    const auto playing = host.play(0.05, note, [](juce::MidiBuffer& midi, int) {
        midi.addEvent(program(29), 3);
        midi.addEvent(controller(16, 0), 4);
    });
    CHECK(playing == untouched.play(0.05, note));
}

TEST_CASE("a music program hears of changes that are not settings, so that it asks to save them") {
    struct Program : juce::AudioProcessorListener {
        int told = 0;
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& what) override {
            told += what.nonParameterStateChanged ? 1 : 0;
        }
    } program;
    Host host;
    host.rack.addListener(&program);
    host.rack.rename("Mine");
    CHECK(program.told == 1);
    host.rack.setPedal(5);
    CHECK(program.told == 2);
    host.rack.setMidi({3, false, 11, 64});
    CHECK(program.told == 3);
    // What the program did itself is no news to it.
    juce::MemoryBlock song;
    host.rack.getStateInformation(song);
    host.rack.setStateInformation(song.getData(), static_cast<int>(song.getSize()));
    host.rack.loadPatch(7);
    CHECK(program.told == 3);
    host.rack.removeListener(&program);
}

TEST_CASE("the mute pedal silences both outputs without a click") {
    const auto note = sine(200, 0.1);
    const auto silence = [](const std::vector<std::vector<double>>& out) { return rms(out[0]) < 1e-9 && rms(out[1]) < 1e-9; };
    const auto pedal = [](int value) {
        return [value, sent = false](juce::MidiBuffer& midi, int) mutable {
            if (!std::exchange(sent, true))
                midi.addEvent(controller(80, value), 17);
        };
    };
    Host host;
    const auto before = host.play(0.5, note);
    CHECK_FALSE(host.rack.muted());
    const auto falling = host.play(0.1, note, pedal(64));
    CHECK(host.rack.muted());
    CHECK(silence(host.play(0.1, note)));
    const auto rising = host.play(0.1, note, pedal(63));
    CHECK_FALSE(host.rack.muted());
    for (size_t c = 0; c < 2; ++c) {
        const double own = largestStep(before[c]);
        CHECK(largestStep(falling[c]) <= 1.5 * own);
        CHECK(largestStep(rising[c]) <= 1.5 * own);
        CHECK(rms(std::vector<double>(rising[c].end() - 2400, rising[c].end())) > 0.01);
    }
    // A patch chosen on the panel ends it. One chosen by foot does not: the pedal is still down.
    host.play(0.1, note, pedal(127));
    REQUIRE(host.rack.muted());
    host.rack.loadPatch(3);
    CHECK_FALSE(host.rack.muted());
    host.play(0.1, note, pedal(127));
    REQUIRE(silence(host.play(0.1, note)));
    CHECK(silence(host.play(0.1, note, [sent = false](juce::MidiBuffer& midi, int) mutable {
        if (!std::exchange(sent, true))
            midi.addEvent(program(4), 17);
    })));
    host.rack.followMidi();
    CHECK(host.rack.slot() == 4);
    CHECK(silence(host.play(0.1, note)));
    host.play(0.1, note, pedal(0));
    CHECK_FALSE(silence(host.play(0.1, note)));
    // A pedal pressed after the change counts.
    host.send({program(5), controller(80, 127)});
    CHECK(host.rack.slot() == 5);
    CHECK(host.rack.muted());
    // It is the rack that is silent. A guitar that goes round it still sounds.
    host.play(0.1, note);
    host.bypassed = true;
    host.play(0.1, note);
    CHECK_FALSE(silence(host.play(0.1, note)));
    host.bypassed = false;
    host.play(0.1, note);
    CHECK(silence(host.play(0.1, note)));
    set(host.rack, "power", 0);
    host.play(0.1, note);
    CHECK_FALSE(silence(host.play(0.1, note)));
}

TEST_CASE("tells which controller moved last, once") {
    Host host;
    CHECK(host.rack.takeController() == -1);
    host.send({controller(11, 3), controller(64, 9)});
    CHECK(host.rack.takeController() == 64);
    CHECK(host.rack.takeController() == -1);
    host.send({controller(123, 0)});  // "all notes off", which no pedal sends
    CHECK(host.rack.takeController() == -1);
    host.rack.setMidi({2, false, 16, 80});
    host.send({controller(11, 3)});
    CHECK(host.rack.takeController() == -1);
}

TEST_CASE("the song remembers the MIDI settings") {
    Host host, reopened;
    CHECK(host.rack.midi() == RackProcessor::Midi{1, true, 16, 80});
    const auto older = save(host.rack);
    const RackProcessor::Midi own{5, false, 11, 64};
    host.rack.setMidi(own);
    host.rack.loadPatch(7);
    open(reopened.rack, save(host.rack));
    CHECK(reopened.rack.midi() == own);
    open(reopened.rack, older);
    CHECK(reopened.rack.midi() == RackProcessor::Midi{});
    for (const char* text : {"<RackEight/>", R"(<RackEight channel="17" omni="7" expression="120" mute_pedal="-1"/>)"}) {
        juce::MemoryBlock saved;
        juce::AudioProcessor::copyXmlToBinary(*juce::parseXML(text), saved);
        reopened.rack.setMidi(own);
        open(reopened.rack, saved);
        CHECK(reopened.rack.midi() == RackProcessor::Midi{});
    }
}
