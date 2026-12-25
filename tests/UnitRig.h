// Plays signals through the rack the way a host would.
#pragma once

#include "Signals.h"
#include "unit/Rack.h"

struct Rig {
    unit::Rack rack;
    double rate;
    int block, position = 0;

    explicit Rig(const unit::Knobs& knobs, double sampleRate = 48000.0, int blockSize = 128)
        : rate(sampleRate), block(blockSize) {
        rack.prepare(sampleRate, blockSize);
        rack.setKnobs(knobs);
    }

    // Plays volts(seconds) and returns what comes out of SEND.
    template <typename Signal>
    std::vector<double> play(double seconds, Signal&& volts) {
        std::vector<double> out;
        std::vector<float> chunk;
        for (int left = static_cast<int>(std::lround(seconds * rate)); left > 0;) {
            chunk.resize(static_cast<size_t>(std::min(left, block)));
            for (auto& x : chunk)
                x = static_cast<float>(volts(position++ / rate));
            rack.process(chunk.data(), static_cast<int>(chunk.size()));
            out.insert(out.end(), chunk.begin(), chunk.end());
            left -= static_cast<int>(chunk.size());
        }
        return out;
    }
};

// One effect's knobs, with every other effect off.
inline unit::Knobs only(const unit::OverdriveKnobs& overdrive) {
    unit::Knobs k;
    k.overdrive = overdrive;
    return k;
}
inline unit::Knobs allOff() { return only(unit::OverdriveKnobs{false}); }

inline auto sine(double hz, double peak) {
    return [=](double t) { return peak * std::sin(2.0 * std::numbers::pi * std::fmod(hz * t, 1.0)); };
}

inline constexpr double kTestPeak = 1.0954e-3;  // a sine at -60 dBm
inline double dbm(const std::vector<double>& volts) { return toDb(rms(volts) / 0.7746); }
