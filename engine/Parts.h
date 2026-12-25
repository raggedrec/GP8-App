// The parts of a circuit that are not plain resistors: what each passes at given voltages, and the straight line that
// stands in for a curved one during a pass. Solver goes through them in loops. The code of its own that a circuit can
// have (see CircuitCode.h) calls the same functions, one part after another.
#pragma once

#include "engine/Devices.h"

#include <cmath>
#include <cstddef>
#include <vector>

namespace engine {

inline constexpr int kMostPasses = 25;  // before a sample is split into smaller steps. Most need one or two
// All in volts:
inline constexpr double kLastStep = 3e-4;  // a pass that moves less is the last. Each squares the error, so what is left
                                           // is a few microvolts
inline constexpr double kTrueVolts = 1e-4;  // how far from its actual voltage a part may be worked out on the last pass
inline constexpr double kMissedVolts = 1.75e-6;  // how far a curved part may be from its line at the end

// Where a part adds to the equations. matrix[i][j] is the entry for the current out of leg i and the voltage of leg j.
// Legs that are not kept nodes point at spare entries that nothing reads.
template <int Legs>
struct Place {
    int volts[Legs];  // position in "state"
    int row[Legs];
    int matrix[Legs][Legs];
};

// The last voltages are those the part was worked out at on the last pass. See Junction in Devices.h.
struct JfetPart { Place<3> at; Jfet device; double lastSource, lastDrain; };            // drain, gate, source
struct BipolarPart { Place<3> at; Bipolar device; double lastEmitter, lastCollector; }; // collector, base, emitter
struct DiodePart { Place<2> at; Diode device; double last; };                           // anode, cathode
struct ChipPart { Place<2> at; int gainParam, mostParam; double gain, most; int overload; };  // in, out
struct CellPart { Place<2> at; int param; double gain, last; };                                // in, out
struct OpAmpPart { int row, firstEntry, lastEntry, diagonal; int side; };                      // side: 1 or -1 at a limit
struct VariablePart { Place<2> at; int param; bool isCapacitor; double conductance; size_t capacitor; };

struct Capacitor {
    int a, b, param;
    double farads, conductance;
};

struct Parts {
    std::vector<JfetPart> jfets;
    std::vector<BipolarPart> bipolars;
    std::vector<DiodePart> diodes;
    std::vector<ChipPart> chips;
    std::vector<CellPart> cells;
    std::vector<OpAmpPart> opAmps;
    std::vector<VariablePart> variables;  // resistors and capacitors whose value can change
    std::vector<Capacitor> capacitors;    // all of them
};

// The current out of each leg, and what one volt more on each leg adds to it.
template <int Legs>
struct Lines {
    double amps[Legs];
    double slopes[Legs][Legs];
};

// Of a part whose only current is the one out of its second leg, which follows the voltage of its first.
struct Follower {
    double amps, slope;
};

// Every function below clears "exact" if it had to work the part out away from its actual voltage.
template <class Curved>
void workOutAt(const Curved& curved, double volts, double& last, bool& exact) noexcept {
    last = curved.limit(volts, last);
    exact = exact && std::abs(last - volts) < kTrueVolts;
}

inline Lines<3> lines(JfetPart& j, double drainVolts, double gate, double sourceVolts, bool& exact) noexcept {
    const double toSource = gate - sourceVolts, toDrain = gate - drainVolts;
    workOutAt(j.device, toSource, j.lastSource, exact);
    workOutAt(j.device, toDrain, j.lastDrain, exact);
    const auto channel = j.device.channel(j.lastSource, j.lastDrain);
    const auto source = j.device.gate.line(toSource, j.lastSource);
    const auto drain = j.device.gate.line(toDrain, j.lastDrain);
    const double amps = channel.amps + channel.perSourceSide * (toSource - j.lastSource) +
                        channel.perDrainSide * (toDrain - j.lastDrain);
    return {{amps - drain.value, drain.value + source.value, -(amps + source.value)},
            {{drain.slope - channel.perDrainSide, channel.perSourceSide + channel.perDrainSide - drain.slope, -channel.perSourceSide},
             {-drain.slope, drain.slope + source.slope, -source.slope},
             {channel.perDrainSide, -(channel.perSourceSide + channel.perDrainSide + source.slope), channel.perSourceSide + source.slope}}};
}

inline Lines<3> lines(BipolarPart& q, double collectorVolts, double base, double emitterVolts, bool& exact) noexcept {
    const double sign = q.device.sign;
    const double emitterBase = sign * (emitterVolts - base), collectorBase = sign * (collectorVolts - base);
    workOutAt(q.device.junction, emitterBase, q.lastEmitter, exact);
    workOutAt(q.device.junction, collectorBase, q.lastCollector, exact);
    const auto forward = q.device.junction.line(emitterBase, q.lastEmitter);
    const auto reverse = q.device.junction.line(collectorBase, q.lastCollector);
    // Each junction feeds the base a little and the far end a lot.
    const double forwardBase = 1.0 / q.device.forwardGain, reverseBase = 1.0 / q.device.reverseGain;
    const double collector = sign * (reverse.value * (1.0 + reverseBase) - forward.value);
    const double emitter = sign * (forward.value * (1.0 + forwardBase) - reverse.value);
    const double cc = reverse.slope * (1.0 + reverseBase), ce = -forward.slope;
    const double ee = forward.slope * (1.0 + forwardBase), ec = -reverse.slope;
    return {{collector, -(collector + emitter), emitter},
            {{cc, -(cc + ce), ce}, {-(cc + ec), cc + ce + ee + ec, -(ce + ee)}, {ec, -(ee + ec), ee}}};
}

inline Lines<2> lines(DiodePart& d, double anode, double cathode, bool& exact) noexcept {
    const double volts = anode - cathode;
    workOutAt(d.device.junction, volts, d.last, exact);
    const auto i = d.device.junction.line(volts, d.last);
    return {{i.value, -i.value}, {{i.slope, -i.slope}, {-i.slope, i.slope}}};
}

inline Follower lines(ChipPart& x, double in) noexcept {
    x.overload = GainChip::overload(in, x.most);
    if (x.overload != 0)
        return {-x.gain * x.overload * x.most, 0.0};
    return {-x.gain * in / GainChip::kInputOhms, -x.gain / GainChip::kInputOhms};
}

inline Follower lines(CellPart& c, double in) noexcept {
    c.last = in;
    const auto passed = PhaserCell::pass(in);
    return {-c.gain * passed.value, -c.gain * passed.slope};
}

// Stops an op-amp's output at its supply.
inline void limit(double& volts, int& side) noexcept {
    if (side != 0 || std::abs(volts) <= OpAmp::kMostVolts)
        return;
    side = volts > 0.0 ? 1 : -1;
    volts = side * OpAmp::kMostVolts;
}

// These two answer 1 or 0, as numbers, so that many answers can be combined without a decision for each.
inline int within(double volts, int side = 0) noexcept { return side != 0 || std::abs(volts) <= OpAmp::kMostVolts; }
inline int little(double move) noexcept { return std::abs(move) < kLastStep; }

// True if a part, at the voltages found, passes what its line said: the answer needs no further pass.
// The line misses a curve that bends over "scale" volts by about move x move / (2 x scale).
inline bool closeTo(double volts, double last, double scale) noexcept {
    const double move = volts - last;
    return move * move < 2.0 * scale * kMissedVolts;
}
inline bool closeTo(const Junction& j, double volts, double last) noexcept {
    return closeTo(volts, last, j.slopeVolts) || (j.shut(volts) && j.shut(last));
}
inline bool followed(const JfetPart& j, double drain, double gate, double source) noexcept {
    return closeTo(gate - source, j.lastSource, kThermalVolts) && closeTo(gate - drain, j.lastDrain, kThermalVolts);
}
inline bool followed(const BipolarPart& q, double collector, double base, double emitter) noexcept {
    return closeTo(q.device.junction, q.device.sign * (emitter - base), q.lastEmitter) &&
           closeTo(q.device.junction, q.device.sign * (collector - base), q.lastCollector);
}
inline bool followed(const DiodePart& d, double anode, double cathode) noexcept {
    return closeTo(d.device.junction, anode - cathode, d.last);
}
inline bool followed(const ChipPart& x, double in) noexcept { return GainChip::overload(in, x.most) == x.overload; }
inline bool followed(const CellPart& c, double in) noexcept { return closeTo(in, c.last, PhaserCell::kReach); }

}  // namespace engine
