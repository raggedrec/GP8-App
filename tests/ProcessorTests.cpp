// The app and plugin as a host sees them.
#include "Signals.h"
#include "plugin/PluginProcessor.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>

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
    int inputs, outputs, position = 0;
    int socket = 0;         // the input that the guitar is on: left or right
    bool bypassed = false;  // by the host's own button

    explicit Host(int ins = 1, int outs = 2) : inputs(ins), outputs(outs) {
        REQUIRE(rack.setBusesLayout(layout(ins, outs)));
        rack.prepareToPlay(kRate, kBlock);
    }

    // Plays signal(sample number) into one input and returns every output channel.
    template <typename Signal>
    std::vector<std::vector<double>> play(double seconds, Signal&& signal) {
        std::vector<std::vector<double>> out(static_cast<size_t>(outputs));
        juce::AudioBuffer<float> audio(std::max(inputs, outputs), kBlock);
        juce::MidiBuffer midi;
        for (int block = 0; block < static_cast<int>(seconds * kRate) / kBlock; ++block) {
            audio.clear();
            for (int i = 0; i < kBlock; ++i)
                audio.setSample(socket, i, static_cast<float>(signal(position++)));
            bypassed ? rack.processBlockBypassed(audio, midi) : rack.processBlock(audio, midi);
            for (int c = 0; c < outputs; ++c)
                for (int i = 0; i < kBlock; ++i)
                    out[static_cast<size_t>(c)].push_back(audio.getSample(c, i));
        }
        return out;
    }
};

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
    {"eq_on", 1.0f}, {"eq_hi", -14.0f},   {"eq_mid", 25.0f},    {"eq_lo", 36.0f}, {"eq_level", 57.0f}};

unit::Knobs allMoved() {
    unit::Knobs k;
    k.filter = {true, 61, 42, 73, false};
    k.compressor = {true, 34, 85};
    k.overdrive = {true, 26, 37, true};
    k.distortion = {true, 68, 19};
    k.phaser = {true, 81, 92, 13};
    k.equalizer = {true, -14, 25, 36, 57};
    return k;
}

// The largest difference between the app and the unit itself while both play the same note. INPUT LEVEL is a gain before
// the unit, and MASTER VOLUME one after it.
double differenceFromUnit(Host& host, unit::Knobs knobs, double before = 1.0, double after = 1.0) {
    const auto note = sine(220, 0.05);
    knobs.socket = unit::Socket::send;
    unit::Rack alone;
    alone.prepare(kRate, kBlock);
    alone.setKnobs(knobs);
    host.rack.prepareToPlay(kRate, kBlock);
    host.position = 0;
    const auto found = host.play(0.5, note)[0];
    std::vector<float> wanted(found.size()), right(found.size());
    for (size_t i = 0; i < wanted.size(); ++i)
        wanted[i] = static_cast<float>(note(static_cast<int>(i)) * before * unit::kVoltsAtFullScale);
    for (size_t start = 0; start < wanted.size(); start += kBlock)
        alone.process(wanted.data() + start, right.data() + start, kBlock);
    double worst = 0.0;
    for (size_t i = 0; i < wanted.size(); ++i)
        worst = std::max(worst, std::abs(found[i] - wanted[i] * after / unit::kVoltsAtFullScale));
    return worst;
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
    CHECK(rack.checkBusesLayoutSupported(layout(2, 2)));
    CHECK_FALSE(rack.checkBusesLayoutSupported(layout(2, 1)));
    CHECK_FALSE(rack.checkBusesLayoutSupported(layout(6, 6)));
    CHECK_FALSE(rack.checkBusesLayoutSupported(layout(1, 6)));
}

TEST_CASE("with the effect off it is as loud as the guitar") {
    Host host;
    set(host.rack, "od_on", 0);
    host.play(0.5, sine(1000, 0.1));
    const auto out = host.play(0.48, sine(1000, 0.1));
    CHECK(toDb(amplitudeAt(out[0], kRate, 1000)) == Approx(-20.0).margin(0.2));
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
    // The input amp clips before a normal sound gets this loud. Narrow pulses still do, because the capacitors after it
    // move the middle of the wave away from 0 V.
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
    wanted.insert({{"power", 0.0f}, {"input_socket", 1.0f}, {"input_level", -7.5f}, {"master_volume", 41.0f}});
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
    for (const char* id : {"df_on", "cs_on", "ds_on", "ph_on", "eq_on"}) {
        INFO(id);
        CHECK(get(host.rack, id) == 0.0f);
    }
    unit::Knobs wanted;
    wanted.overdrive = {true, 83, 12, true};
    CHECK(differenceFromUnit(host, wanted, std::pow(10.0, -7.5 / 20.0), 41.0 / 70.0) < 1e-5);
}

TEST_CASE("a new song starts with only the overdrive on") {
    Host host;
    for (const auto& [id, value] : std::map<const char*, float>{
             {"df_on", 0.0f}, {"df_sens", 50.0f}, {"df_cutoff", 50.0f}, {"df_q", 50.0f}, {"df_up", 1.0f},
             {"cs_on", 0.0f}, {"cs_attack", 50.0f}, {"cs_sustain", 50.0f}, {"od_on", 1.0f}, {"ds_on", 0.0f},
             {"ds_tone", 50.0f}, {"ds_dist", 50.0f}, {"ph_on", 0.0f}, {"ph_rate", 50.0f}, {"ph_depth", 50.0f},
             {"ph_resonance", 50.0f}, {"eq_on", 0.0f}, {"eq_hi", 0.0f}, {"eq_mid", 0.0f}, {"eq_lo", 0.0f},
             {"eq_level", 100.0f}}) {
        INFO(id);
        CHECK(get(host.rack, id) == value);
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

TEST_CASE("MASTER VOLUME 70 is unity, and a full turn does not click") {
    Host host;
    set(host.rack, "od_on", 0);
    const auto note = sine(200, 0.1);
    const auto before = host.play(0.5, note)[0];
    set(host.rack, "master_volume", 35);
    const auto during = host.play(0.1, note)[0];
    host.play(0.1, note);
    const auto after = host.play(0.1, note)[0];
    CHECK(toDb(rms(after) / rms(std::vector<double>(before.end() - 4800, before.end()))) ==
          Approx(-6.02).margin(0.1));
    CHECK(largestStep(during) <= 1.5 * largestStep(std::vector<double>(before.end() - 4800, before.end())));
}
