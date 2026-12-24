// How much current each kind of part passes, and how steeply that changes. The equations match ngspice's simplest
// ("level 1") models, so both solve the same thing.
#pragma once

#include "engine/Netlist.h"

#include <algorithm>
#include <cmath>

namespace engine {

inline constexpr double kThermalVolts = 0.02585;

struct Curve {
    double value, slope;
};

// exp(volts / scale), continued as a straight line above 34 so that a wild guess cannot overflow.
inline Curve softExp(double volts, double scale) noexcept {
    constexpr double limit = 34.0;
    const double x = volts / scale;
    const double e = std::exp(std::min(x, limit));
    return {x > limit ? e * (1.0 + x - limit) : e, e / scale};
}

struct Diode {
    double saturation, slopeVolts;                     // forward
    double breakVolts, breakAmps, breakSlopeVolts;     // reverse breakdown
    double breakAtZero;                                // removes the tiny current the breakdown term has at 0 V

    explicit Diode(const Model& m)
        : saturation(m.values.at("is")), slopeVolts(m.values.at("n") * kThermalVolts), breakVolts(m.values.at("bv")),
          breakAmps(m.values.at("ibv")), breakSlopeVolts(m.values.at("nbv") * kThermalVolts),
          breakAtZero(std::exp(-breakVolts / breakSlopeVolts)) {}

    // Current from anode to cathode.
    Curve current(double volts) const noexcept {
        const auto on = softExp(volts, slopeVolts);
        const auto broken = softExp(-volts - breakVolts, breakSlopeVolts);
        return {saturation * (on.value - 1.0) - breakAmps * (broken.value - breakAtZero),
                saturation * on.slope + breakAmps * broken.slope};
    }
};

struct Jfet {
    double cutoff, beta, lambda, saturation;

    explicit Jfet(const Model& m)
        : cutoff(m.values.at("vto")), beta(m.values.at("beta")), lambda(m.values.at("lambda")),
          saturation(m.values.at("is")) {}

    struct Channel {
        double amps, perGateVolt, perDrainVolt;
    };

    // Current from drain to source, for a drain that is above the source.
    Channel channel(double gateSource, double drainSource) const noexcept {
        const double over = gateSource - cutoff;
        if (over <= 0.0)
            return {0.0, 0.0, 0.0};
        const double stretch = 1.0 + lambda * drainSource;
        if (drainSource >= over)
            return {beta * over * over * stretch, 2.0 * beta * over * stretch, beta * over * over * lambda};
        const double shape = drainSource * (2.0 * over - drainSource);
        return {beta * shape * stretch, 2.0 * beta * drainSource * stretch,
                beta * (2.0 * (over - drainSource) * stretch + shape * lambda)};
    }

    // Current from the gate into the source or the drain. It flows on hard playing.
    Curve gate(double volts) const noexcept {
        const auto e = softExp(volts, kThermalVolts);
        return {saturation * (e.value - 1.0), saturation * e.slope};
    }
};

struct Pnp {
    double saturation, forwardGain, reverseGain;

    explicit Pnp(const Model& m)
        : saturation(m.values.at("is")), forwardGain(m.values.at("bf")), reverseGain(m.values.at("br")) {}

    Curve junction(double volts) const noexcept {
        const auto e = softExp(volts, kThermalVolts);
        return {saturation * (e.value - 1.0), saturation * e.slope};
    }
};

// One half of an M5241L. Mitsubishi's datasheet gives the gain curve and the overload point.
struct ToneChip {
    static constexpr double kInputOhms = 50.0;
    static constexpr double kMostAmps = 315e-6;

    static double gain(double controlVolts) noexcept { return 1.0 / (1.0 + std::exp(-controlVolts / kThermalVolts)); }

    static Curve current(double inputVolts) noexcept {  // before the gain
        const double amps = inputVolts / kInputOhms;
        if (std::abs(amps) >= kMostAmps)
            return {std::copysign(kMostAmps, amps), 0.0};
        return {amps, 1.0 / kInputOhms};
    }
};

}  // namespace engine
