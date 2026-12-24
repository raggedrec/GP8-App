// Test signals and measurements shared by the tests.
#pragma once

#include "engine/Solver.h"

#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

inline double toDb(double ratio) { return 20.0 * std::log10(std::max(ratio, 1e-15)); }

// Peak height of one frequency in a recording that holds whole cycles of it.
inline double amplitudeAt(const std::vector<double>& x, double sampleRate, double hz) {
    std::complex<double> sum = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
        sum += x[i] * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / sampleRate);
    return 2.0 * std::abs(sum) / static_cast<double>(x.size());
}

// The first five harmonics, in dB relative to 1 V peak.
inline std::array<double, 5> harmonicsDb(const std::vector<double>& x, double sampleRate, double hz) {
    std::array<double, 5> out{};
    for (size_t n = 0; n < out.size(); ++n)
        out[n] = toDb(amplitudeAt(x, sampleRate, hz * static_cast<double>(n + 1)));
    return out;
}

// RMS with any constant offset removed.
inline double rms(const std::vector<double>& x) {
    double mean = 0.0, sum = 0.0;
    for (const double v : x) mean += v / static_cast<double>(x.size());
    for (const double v : x) sum += (v - mean) * (v - mean);
    return std::sqrt(sum / static_cast<double>(x.size()));
}

// The biggest jump between neighbouring samples. A click shows up as a jump the music does not have.
inline double largestStep(const std::vector<double>& x) {
    double largest = 0.0;
    for (size_t i = 1; i < x.size(); ++i)
        largest = std::max(largest, std::abs(x[i] - x[i - 1]));
    return largest;
}

// Six strings of an open E chord, struck hard twice a second, with overtones up to about 8 kHz. Peaks near 0.5 V,
// like a hot pickup. High notes and sharp attacks are what cost the most, so a plain low note would flatter us.
inline std::vector<double> strummedChord(double seconds, double sampleRate) {
    std::vector<double> out(static_cast<size_t>(seconds * sampleRate));
    for (const double string : {82.4, 123.5, 164.8, 207.7, 246.9, 329.6})
        for (int n = 1; n * string < 8000.0; ++n)
            for (size_t i = 0; i < out.size(); ++i) {
                const double t = static_cast<double>(i) / sampleRate, sinceStrum = std::fmod(t, 0.5);
                out[i] += 0.12 / n * std::exp(-sinceStrum * (2.0 + 0.3 * n)) *
                          std::sin(2.0 * std::numbers::pi * n * string * sinceStrum);
            }
    return out;
}

// Gain of a circuit for a sine, after 0.3 s to settle. Measures 0.1 s, so hz must be a multiple of 10.
inline double gainDb(engine::Solver& solver, double sampleRate, double hz, double peak) {
    solver.reset();
    const auto settle = static_cast<size_t>(0.3 * sampleRate), measure = static_cast<size_t>(0.1 * sampleRate);
    std::vector<double> out;
    out.reserve(measure);
    for (size_t i = 0; i < settle + measure; ++i) {
        const double y = solver.process(
            peak * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sampleRate));
        if (i >= settle)
            out.push_back(y);
    }
    return toDb(amplitudeAt(out, sampleRate, hz) / peak);
}
