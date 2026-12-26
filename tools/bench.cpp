// Prints how much of one processor core the rack needs, playing live at 48 kHz in 128-sample blocks: on average,
// and in the block that took the longest. Above 100% in any block, the sound breaks up.
//   bench            print the figures
//   bench --max 8    also fail if any average is above 8%
//   bench Turbo      only the rows with "Turbo" in their name
#include "tests/Signals.h"
#include "unit/Rack.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <vector>

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 128, kSeconds = 2, kRuns = 3;

std::vector<float> chord(double gain) {
    std::vector<float> out;
    for (const double v : strummedChord(kSeconds, kRate))
        out.push_back(static_cast<float>(gain * v));
    return out;
}

std::vector<float> sine(double hz, double peak) {
    std::vector<float> out(static_cast<size_t>(kSeconds * kRate));
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<float>(
            peak * std::sin(2.0 * std::numbers::pi * std::fmod(hz * static_cast<double>(i) / kRate, 1.0)));
    return out;
}

struct Load {
    double average = 0.0, worst = 0.0;  // percent of one core
    unsigned long long unsolved = 0;
};

// Plays "lead" once untimed, then times every block of "signal". Takes the fastest of a few runs for each block,
// because other programs can only slow a run down. With "other", it goes to and fro between two sounds, 4 changes a second.
Load measure(const unit::Knobs& knobs, const std::vector<float>& lead, const std::vector<float>& signal,
             const unit::Knobs* other) {
    constexpr size_t blocksPerChange = static_cast<size_t>(kRate / 4 / kBlock);
    using Clock = std::chrono::steady_clock;
    std::vector<double> seconds(signal.size() / kBlock, 1e9);
    Load load;
    for (int run = 0; run < kRuns; ++run) {
        unit::Rack rack;
        rack.prepare(kRate, kBlock);
        rack.setKnobs(knobs);
        auto warmUp = lead, sound = signal, right = signal;
        for (size_t i = 0; i + kBlock <= static_cast<size_t>(kRate / 2); i += kBlock)
            rack.process(&warmUp[i], &right[i], kBlock);
        for (size_t block = 0; block < seconds.size(); ++block) {
            const auto start = Clock::now();
            if (other != nullptr && block % blocksPerChange == 0)
                rack.setKnobs(block / blocksPerChange % 2 == 0 ? *other : knobs);
            rack.process(&sound[block * kBlock], &right[block * kBlock], kBlock);
            seconds[block] = std::min(seconds[block], std::chrono::duration<double>(Clock::now() - start).count());
        }
        load.unsolved = rack.unsolvedSamples();
    }
    for (const double s : seconds) {
        const double percent = 100.0 * s * kRate / kBlock;
        load.average += percent / static_cast<double>(seconds.size());
        load.worst = std::max(load.worst, percent);
    }
    return load;
}

// One effect with these knobs, and the others off.
template <typename Effect>
unit::Knobs only(Effect unit::Knobs::* effect, const Effect& knobs) {
    unit::Knobs k;
    k.overdrive.on = false;
    k.*effect = knobs;
    return k;
}
unit::Knobs overdrive(const unit::OverdriveKnobs& knobs) { return only(&unit::Knobs::overdrive, knobs); }

unit::Knobs firstSix(bool turbo) {
    return {{true, 50, 50, 50, true}, {true, 50, 100}, {true, 50, 100, turbo}, {true, 50, 100}, {true, 50, 100, 100},
            {true, 50, 50, 50, 70}};
}
unit::Knobs everything(bool turbo) {
    auto k = firstSix(turbo);
    k.delay = {true, 100, 300, 60};
    k.chorus = {true, 50, 100, 100, 50, 60};
    return k;
}

// Some of the rack's own sounds, whole, from the chart in its owner's manual.
const unit::Knobs kTuneUp{{}, {true, 100, 100}, {false}, {}, {}, {true, 20, 10, -3, 73}, {true, 74, 251, 57},
                          {true, 52, 40, 75, 100, 62}, 19},
    kPassingPhase{{}, {true, 100, 27}, {false}, {}, {true, 38, 52, 64}, {true, 20, 20, -4, 68}, {true, 49, 200, 51}, {}, 54},
    kLeadGuitar2{{}, {true, 87, 36}, {true, 53, 61, true}, {}, {}, {true, 21, 13, 20, 60}, {true, 52, 276, 53},
                 {true, 7, 38, 100, 78, 0}, 50},
    kChorusOvertone{{}, {true, 80, 54}, {true, 63, 32, true}, {}, {}, {true, 10, 8, 20, 65}, {true, 55, 272, 51},
                    {true, 33, 53, 100, 100, 60}, 21},
    kDigitalChorus{{}, {}, {false}, {}, {}, {}, {}, {true, 38, 58, 100, 35, 0}, 65};

}  // namespace

int main(int argc, char** argv) {
    double most = 1e9;
    const char* wanted = "";
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--max") == 0 && i + 1 < argc)
            most = std::atof(argv[++i]);
        else
            wanted = argv[i];
    const auto strum = chord(1.0), flatOut = chord(15.8), low = sine(110, 0.3), high = sine(3000, 0.3),
               silence = sine(0, 0);
    const struct { const char* name; unit::Knobs knobs; const std::vector<float>& signal; const unit::Knobs* other = nullptr; } cases[] = {
        {"Turbo ON, hard strumming", overdrive({true, 50, 100, true}), strum},
        {"Turbo OFF, hard strumming", overdrive({true, 50, 100, false}), strum},
        {"Turbo ON, strumming, INPUT LEVEL +24", overdrive({true, 50, 100, true}), flatOut},
        {"Turbo OFF, strumming, INPUT LEVEL +24", overdrive({true, 50, 100, false}), flatOut},
        {"Turbo ON, loud low note", overdrive({true, 50, 100, true}), low},
        {"Turbo OFF, loud low note", overdrive({true, 50, 100, false}), low},
        {"Turbo ON, loud 3 kHz (extreme)", overdrive({true, 50, 100, true}), high},
        {"Turbo OFF, loud 3 kHz (extreme)", overdrive({true, 50, 100, false}), high},
        {"Turbo ON, silence after playing", overdrive({true, 50, 100, true}), silence},
        {"Turbo OFF, silence after playing", overdrive({true, 50, 100, false}), silence},
        {"DYNAMIC FILTER alone", only(&unit::Knobs::filter, {true, 50, 50, 50, true}), strum},
        {"COMPRESSOR alone", only(&unit::Knobs::compressor, {true, 50, 100}), strum},
        {"DISTORTION alone", only(&unit::Knobs::distortion, {true, 50, 100}), strum},
        {"PHASER alone", only(&unit::Knobs::phaser, {true, 50, 100, 100}), strum},
        {"EQUALIZER alone", only(&unit::Knobs::equalizer, {true, 50, 50, 50, 70}), strum},
        {"DIGITAL DELAY alone", only(&unit::Knobs::delay, {true, 100, 300, 60}), strum},
        {"DIGITAL CHORUS alone", only(&unit::Knobs::chorus, {true, 50, 100, 100, 50, 60}), strum},
        {"A-1-1 Tune Up? (clean)", kTuneUp, strum},
        {"A-1-4 Passing Phase (phased)", kPassingPhase, strum},
        {"A-1-5 Lead Guitar 2 (lead)", kLeadGuitar2, strum},
        {"A-3-5 Chorus Overtone (lead)", kChorusOvertone, strum},
        {"A-8-5 Digital Chorus", kDigitalChorus, strum},
        {"Changing patches four times a second", kTuneUp, strum, &kChorusOvertone},
        {"The first six on, Turbo OFF", firstSix(false), strum},
        {"All eight on, Turbo ON", everything(true), strum},
        {"All eight on, Turbo OFF", everything(false), strum},
        {"All eight on, INPUT LEVEL +24", everything(false), flatOut},
        {"All eight on, silence after playing", everything(false), silence},
        {"Every effect off", overdrive({false, 50, 100, true}), strum},
    };
    double strumming = 0.0;  // the dearest row above this one that is played
    bool good = true;
    std::puts("Percent of one core, hard strumming      average   worst block");
    for (const auto& c : cases) {
        if (std::strstr(c.name, wanted) == nullptr)
            continue;
        const auto load = measure(c.knobs, strum, c.signal, c.other);
        std::printf("%-38s %8.1f%% %12.1f%%\n", c.name, load.average, load.worst);
        std::fflush(stdout);
        if (&c.signal == &strum)
            strumming = std::max(strumming, load.average);
        good = good && load.average <= most;
        if (load.unsolved > 0) {
            std::printf("FAILED: %llu samples could not be solved\n", load.unsolved);
            good = false;
        }
        if (&c.signal == &silence && load.average > 2.0 * strumming) {
            std::puts("FAILED: silence costs more than playing");
            good = false;
        }
    }
    return good ? 0 : 1;
}
