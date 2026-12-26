// Plays signals through the rack the way a host would.
#pragma once

#include "Signals.h"
#include "unit/Rack.h"

#include <catch2/catch_test_macros.hpp>

struct Rig {
    unit::Rack rack;
    double rate;
    int block, position = 0;
    std::vector<double> right;  // what the last play() gave on the right

    explicit Rig(const unit::Knobs& knobs, double sampleRate = 48000.0, int blockSize = 128)
        : rate(sampleRate), block(blockSize) {
        rack.prepare(sampleRate, blockSize);
        rack.setKnobs(knobs);
    }

    // Plays volts(seconds) and returns what comes out of the socket that the knobs choose, on the left.
    template <typename Signal>
    std::vector<double> play(double seconds, Signal&& volts) {
        std::vector<double> out;
        std::vector<float> chunk, other;
        right.clear();
        for (int left = static_cast<int>(std::lround(seconds * rate)); left > 0;) {
            chunk.resize(static_cast<size_t>(std::min(left, block)));
            other.resize(chunk.size());
            for (auto& x : chunk)
                x = static_cast<float>(volts(position++ / rate));
            rack.process(chunk.data(), other.data(), static_cast<int>(chunk.size()));
            out.insert(out.end(), chunk.begin(), chunk.end());
            right.insert(right.end(), other.begin(), other.end());
            left -= static_cast<int>(chunk.size());
        }
        return out;
    }
};

// One effect's knobs, with every other effect off. Heard at SEND, unless a test asks for another socket.
inline unit::Knobs allOff(unit::Socket socket = unit::Socket::send) {
    unit::Knobs k;
    k.overdrive.on = false;
    k.socket = socket;
    return k;
}
inline unit::Knobs only(const unit::OverdriveKnobs& overdrive) {
    auto k = allOff();
    k.overdrive = overdrive;
    return k;
}
inline unit::Knobs only(const unit::FilterKnobs& filter) {
    auto k = allOff();
    k.filter = filter;
    return k;
}
inline unit::Knobs only(const unit::CompressorKnobs& compressor) {
    auto k = allOff();
    k.compressor = compressor;
    return k;
}
inline unit::Knobs only(const unit::DistortionKnobs& distortion) {
    auto k = allOff();
    k.distortion = distortion;
    return k;
}
inline unit::Knobs only(const unit::PhaserKnobs& phaser) {
    auto k = allOff();
    k.phaser = phaser;
    return k;
}
inline unit::Knobs only(const unit::EqualizerKnobs& equalizer) {
    auto k = allOff();
    k.equalizer = equalizer;
    return k;
}

// The delay and the chorus come after SEND, so they are heard at OUTPUT.
inline unit::Knobs only(const unit::DelayKnobs& delay) {
    auto k = allOff(unit::Socket::output);
    k.delay = delay;
    return k;
}
inline unit::Knobs only(const unit::ChorusKnobs& chorus) {
    auto k = allOff(unit::Socket::output);
    k.chorus = chorus;
    return k;
}

inline auto sine(double hz, double peak) {
    return [=](double t) { return peak * std::sin(2.0 * std::numbers::pi * std::fmod(hz * t, 1.0)); };
}

inline constexpr double kTestPeak = 1.0954e-3;  // a sine at -60 dBm
inline double dbm(const std::vector<double>& volts) { return toDb(rms(volts) / 0.7746); }

// The same knobs with every effect switched off.
inline unit::Knobs switchedOff(unit::Knobs k) {
    k.filter.on = k.compressor.on = k.overdrive.on = k.distortion.on = k.phaser.on = k.equalizer.on = k.delay.on = k.chorus.on = false;
    return k;
}

inline bool allFinite(const std::vector<double>& x) {
    return std::all_of(x.begin(), x.end(), [](double v) { return std::isfinite(v); });
}

// Moves the knobs in the middle of a note. A click would be a bigger step between two samples than the note has.
inline void checkNoClick(const unit::Knobs& from, const unit::Knobs& to) {
    const auto note = sine(200, 0.1);
    Rig rig(from);
    rig.play(0.5, note);
    auto before = rig.play(0.1, note);
    rig.rack.setKnobs(to);
    auto during = rig.play(0.1, note);
    during.insert(during.begin(), before.back());
    rig.play(0.5, note);
    const auto after = rig.play(0.1, note);
    CHECK(largestStep(during) <= 1.5 * std::max(largestStep(before), largestStep(after)));
}

// Everything that is not a multiple of the note played, in decibels against the note.
inline double falseTonesDb(const unit::Knobs& knobs) {
    Rig rig(knobs);
    const auto note = sine(3517, 0.15);
    rig.play(0.5, note);
    constexpr int order = 16, size = 1 << order;
    const auto wave = rig.play(size / rig.rate + 0.001, note);

    std::vector<float> data(2 * size, 0.0f);
    for (int i = 0; i < size; ++i)
        data[static_cast<size_t>(i)] = static_cast<float>(
            wave[static_cast<size_t>(i)] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / size)));
    juce::dsp::FFT(order).performFrequencyOnlyForwardTransform(data.data());

    double note1 = 0.0, others = 0.0;
    for (int i = 0; i < size / 2; ++i) {
        const double hz = i * rig.rate / size, energy = std::pow(data[static_cast<size_t>(i)], 2.0);
        const double fromHarmonic = std::abs(hz - 3517.0 * std::round(hz / 3517.0));
        if (std::abs(hz - 3517.0) < 6.0)
            note1 += energy;
        else if (fromHarmonic >= 6.0 && hz >= 30.0 && hz <= 20000.0)
            others += energy;
    }
    return 10.0 * std::log10(others / note1);
}
