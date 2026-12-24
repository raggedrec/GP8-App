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

// Current through a junction, and its slope. Backwards, an ordinary junction passes less than a picoamp, so that is
// skipped. A zener's soft breakdown is described by a junction that passes far more, and is kept.
inline Curve junction(double volts, double saturation, double slopeVolts) noexcept {
    constexpr double picoamp = 1e-12;
    if (volts <= 0.0 && saturation < picoamp)
        return {0.0, 0.0};
    const auto e = softExp(volts, slopeVolts);
    return {saturation * (e.value - 1.0), saturation * e.slope};
}

struct Diode {
    double saturation, slopeVolts;

    explicit Diode(const Model& m) : saturation(m.values.at("is")), slopeVolts(m.values.at("n") * kThermalVolts) {}

    // Current from anode to cathode.
    Curve current(double volts) const noexcept { return junction(volts, saturation, slopeVolts); }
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
    Curve gate(double volts) const noexcept { return junction(volts, saturation, kThermalVolts); }
};

struct Pnp {
    double saturation, forwardGain, reverseGain;

    explicit Pnp(const Model& m)
        : saturation(m.values.at("is")), forwardGain(m.values.at("bf")), reverseGain(m.values.at("br")) {}

    // Either junction, from the emitter or the collector to the base.
    Curve intoBase(double volts) const noexcept { return junction(volts, saturation, kThermalVolts); }
};

// One half of an M5241L. Mitsubishi's datasheet gives the gain curve and the overload point.
struct ToneChip {
    static constexpr double kInputOhms = 50.0;
    static constexpr double kMostAmps = 315e-6;

    static double gain(double controlVolts) noexcept { return 1.0 / (1.0 + std::exp(-controlVolts / kThermalVolts)); }

    // -1 or 1 when the input is too strong to pass, 0 otherwise.
    static int overload(double inputVolts) noexcept {
        constexpr double most = kMostAmps * kInputOhms;
        return inputVolts >= most ? 1 : inputVolts <= -most ? -1 : 0;
    }
};

}  // namespace engine
