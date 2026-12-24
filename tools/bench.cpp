// Prints how much of one processor core the overdrive needs, playing live at 48 kHz in 128-sample blocks.
//   bench            print the figures
//   bench --max 8    also fail if any figure is above 8%
#include "unit/OverdriveUnit.h"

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
constexpr int kBlock = 128, kSeconds = 5, kRuns = 3;

// Six strings of an open E chord, struck hard twice a second, with overtones up to about 8 kHz. Peaks near 0.5 V,
// like a hot pickup. High notes and sharp attacks are what cost the most, so a plain low note would flatter us.
std::vector<float> strummedChord() {
    std::vector<float> out(static_cast<size_t>(kSeconds * kRate));
    for (const double string : {82.4, 123.5, 164.8, 207.7, 246.9, 329.6})
        for (int n = 1; n * string < 8000.0; ++n)
            for (size_t i = 0; i < out.size(); ++i) {
                const double t = static_cast<double>(i) / kRate, sinceStrum = std::fmod(t, 0.5);
                out[i] += static_cast<float>(0.12 / n * std::exp(-sinceStrum * (2.0 + 0.3 * n)) *
                                             std::sin(2.0 * std::numbers::pi * n * string * sinceStrum));
            }
    return out;
}

std::vector<float> sine(double hz, double peak) {
    std::vector<float> out(static_cast<size_t>(kSeconds * kRate));
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<float>(
            peak * std::sin(2.0 * std::numbers::pi * std::fmod(hz * static_cast<double>(i) / kRate, 1.0)));
    return out;
}

// Plays "lead" once untimed, then times "signal". Reports the fastest of a few runs, because other programs can only
// slow a run down.
double percentOfCore(const unit::OverdriveKnobs& knobs, const std::vector<float>& lead,
                     const std::vector<float>& signal) {
    double best = 1e9;
    for (int run = 0; run < kRuns; ++run) {
        unit::OverdriveUnit unit;
        unit.prepare(kRate, kBlock);
        unit.setKnobs(knobs);
        const auto play = [&unit](std::vector<float> sound) {
            const auto start = std::chrono::steady_clock::now();
            for (size_t i = 0; i + kBlock <= sound.size(); i += kBlock)
                unit.process(&sound[i], kBlock);
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        };
        play(std::vector<float>(lead.begin(), lead.begin() + static_cast<int>(kRate)));
        best = std::min(best, 100.0 * play(signal) / kSeconds);
    }
    return best;
}

}  // namespace

int main(int argc, char** argv) {
    const double most = argc == 3 && std::strcmp(argv[1], "--max") == 0 ? std::atof(argv[2]) : 1e9;
    const auto chord = strummedChord(), low = sine(110, 0.3), high = sine(3000, 0.3), silence = sine(0, 0);
    const struct { const char* name; unit::OverdriveKnobs knobs; const std::vector<float>& signal; } cases[] = {
        {"Turbo ON, hard strumming", {true, 50, 100, true}, chord},
        {"Turbo OFF, hard strumming", {true, 50, 100, false}, chord},
        {"Turbo ON, loud low note", {true, 50, 100, true}, low},
        {"Turbo OFF, loud low note", {true, 50, 100, false}, low},
        {"Turbo ON, loud 3 kHz (extreme)", {true, 50, 100, true}, high},
        {"Turbo OFF, loud 3 kHz (extreme)", {true, 50, 100, false}, high},
        {"Turbo ON, silence after playing", {true, 50, 100, true}, silence},
        {"Turbo OFF, silence after playing", {true, 50, 100, false}, silence},
        {"Effect off", {false, 50, 100, true}, chord},
    };
    double strumming = 0.0;
    bool good = true;
    for (const auto& c : cases) {
        const double percent = percentOfCore(c.knobs, chord, c.signal);
        std::printf("%-36s %5.1f%% of one core\n", c.name, percent);
        std::fflush(stdout);
        if (&c.signal == &chord)
            strumming = std::max(strumming, percent);
        good = good && percent <= most;
        if (&c.signal == &silence && percent > 1.2 * strumming) {
            std::puts("FAILED: silence costs more than playing");
            good = false;
        }
    }
    return good ? 0 : 1;
}
