// How much current each kind of part passes, and how steeply that changes. The equations match ngspice's simplest
// ("level 1") models, so both solve the same thing.
#pragma once

#include "engine/Netlist.h"

#include <algorithm>
#include <cmath>
#include <numbers>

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

// Every part below remembers the voltages it was worked out at on the last pass, and moves away from them only as far
// as a straight line drawn there can be trusted. Beyond that point the line is followed instead of the curve, and the
// next pass carries on from its end. Circuit simulators have done this since SPICE. Without it a hard-driven circuit
// can jump back and forth between two wrong answers for ever.
struct Junction {
    double saturation, slopeVolts;
    double knee = slopeVolts * std::log(slopeVolts / (saturation * std::numbers::sqrt2));  // where it bends hardest

    // The voltage to work the junction out at, for a guess of "volts".
    double limit(double volts, double last) const noexcept {
        if (volts <= knee || std::abs(volts - last) <= 2.0 * slopeVolts)
            return volts;
        if (last <= 0.0)
            return knee;
        const double grow = 1.0 + (volts - last) / slopeVolts;
        return grow > 0.0 ? last + slopeVolts * std::log(grow) : knee;
    }

    // The straight line that touches the curve at "at", read at "volts".
    Curve line(double volts, double at) const noexcept {
        const auto i = junction(at, saturation, slopeVolts);
        return {i.value + i.slope * (volts - at), i.slope};
    }
};

struct Diode {
    Junction junction;

    // Current flows from anode to cathode.
    explicit Diode(const Model& m) : junction{m.values.at("is"), m.values.at("n") * kThermalVolts} {}
};

struct Jfet {
    double cutoff, beta, lambda;
    Junction gate;  // into the source and into the drain. It conducts on hard playing

    explicit Jfet(const Model& m)
        : cutoff(m.values.at("vto")), beta(m.values.at("beta")), lambda(m.values.at("lambda")),
          gate{m.values.at("is"), kThermalVolts} {}

    // Like Junction::limit, for the voltage from the gate to either end. The channel has a corner at cutoff.
    double limit(double volts, double last) const noexcept {
        const double next = gate.limit(volts, last);
        if (last < cutoff)
            return std::min(next, cutoff + 0.5);
        if (next < last)
            return std::max(next, cutoff - 0.5);
        return std::min(next, cutoff + std::max(4.0, 2.0 * (last - cutoff)));
    }

    struct Channel {
        double amps, perSourceSide, perDrainSide;  // the slopes are per volt from the gate to that end
    };

    // Current from drain to source. The channel works the same both ways round.
    Channel channel(double gateSource, double gateDrain) const noexcept {
        if (gateDrain <= gateSource)
            return forwards(gateSource, gateSource - gateDrain);
        const auto c = forwards(gateDrain, gateDrain - gateSource);
        return {-c.amps, -c.perDrainSide, -c.perSourceSide};
    }

private:
    Channel forwards(double gateSource, double drainSource) const noexcept {
        const double over = gateSource - cutoff;
        if (over <= 0.0)
            return {0.0, 0.0, 0.0};
        const double stretch = 1.0 + lambda * drainSource;
        double amps, perGateVolt, perDrainVolt;
        if (drainSource >= over) {
            amps = beta * over * over * stretch;
            perGateVolt = 2.0 * beta * over * stretch;
            perDrainVolt = beta * over * over * lambda;
        } else {
            const double shape = drainSource * (2.0 * over - drainSource);
            amps = beta * shape * stretch;
            perGateVolt = 2.0 * beta * drainSource * stretch;
            perDrainVolt = beta * (2.0 * (over - drainSource) * stretch + shape * lambda);
        }
        return {amps, perGateVolt + perDrainVolt, -perDrainVolt};
    }
};

struct Pnp {
    double forwardGain, reverseGain;
    Junction junction;  // either one, from the emitter or the collector to the base

    explicit Pnp(const Model& m)
        : forwardGain(m.values.at("bf")), reverseGain(m.values.at("br")), junction{m.values.at("is"), kThermalVolts} {}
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
