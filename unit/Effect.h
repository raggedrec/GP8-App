// What the effects have in common: circuits that sleep, switches that fade, and the wiring around each effect.
//
// Every effect is a class with these functions. The rack calls them directly.
//   void prepare(double rate, double knobUpdatesPerSecond);  the only one that allocates
//   void reset() noexcept;                                   the state it settles in with no sound
//   void setKnobs(const XKnobs& knobs, bool jump) noexcept;  glides there, or jumps
//   void updateKnobs() noexcept;                             one step of the glide
//   double next(double volts) noexcept;
//   std::uint64_t unsolved() const noexcept;                 how often the calculation has had to give up
//   void listen(double volts) noexcept;                      only the filter: runs instead of next() while it is off
#pragma once

#include "CircuitText.h"
#include "engine/Solver.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace unit {

// A switch that takes kSwitchSeconds to go from 0 to 1.
class Fader {
public:
    void prepare(double rate);
    void set(bool on, bool jump) noexcept;
    void move() noexcept {
        position = target > position ? std::min(target, position + step) : std::max(target, position - step);
    }
    double weight() const noexcept { return position * position * (3.0 - 2.0 * position); }
    bool settled() const noexcept { return position == target; }
    bool atZero() const noexcept { return position <= 0.0 && target <= 0.0; }
    bool atOne() const noexcept { return position >= 1.0 && target >= 1.0; }

private:
    double position = 0.0, target = 0.0, step = 1.0;
};

// A value worked out now and then, with a straight line in between.
struct Line {
    double now = 0.0, goal = 0.0, step = 0.0;
    void jump(double value) noexcept { now = goal = value, step = 0.0; }
    void head(double value, double samples) noexcept {
        now = goal;
        goal = value;
        step = (goal - now) / samples;
    }
    double next() noexcept { return now += step; }
};

// One circuit file. It can sleep while nobody hears it, and starts from its settled state when it is needed again.
class Circuit {
public:
    explicit Circuit(std::string_view text);

    void prepare(double rate) { solver.prepare(rate); }
    int param(std::string_view name) const { return solver.param(name); }
    int node(std::string_view name) const { return solver.node(name); }
    void set(int param, double value) noexcept { solver.setParam(param, value); }
    void sleep() noexcept { awake = false; }
    // "restingVolts" is what the input sits at when nothing is played. It counts only when the circuit wakes up.
    double next(double volts, double restingVolts = 0.0) noexcept;
    double resting() const noexcept { return rest; }  // what "out" sat at when the circuit woke up
    double nodeVoltage(int node) const noexcept { return solver.nodeVoltage(node); }  // as of the last sample
    std::uint64_t unsolved() const noexcept { return solver.stats().unsolved; }

private:
    engine::Solver solver;
    int out;
    double rest = 0.0;
    bool awake = false;
};

// The rack has no true bypass. With an effect off, the sound still passes a switch and two capacitors. That wiring runs
// all the time, as the capacitors hold a charge. The effect itself only runs while it can be heard.
class Switched {
public:
    explicit Switched(std::string_view wiringText = circuits::kBypass);

    // A circuit that follows how loud you play needs a moment to hear it. In the rack it listens all the time. Here it
    // sleeps while it is off, so when it is switched on it first runs unheard for "listenSeconds".
    void prepare(double rate, double listenSeconds = 0.0);
    void reset() noexcept;
    void setOn(bool on, bool jump) noexcept { fader.set(on, jump); }
    std::uint64_t unsolved() const noexcept { return wiring.unsolved(); }

    template <typename Effect>
    double next(double volts, Effect& effect) noexcept {
        const double bypassed = wiring.next(volts);
        constexpr bool listens = requires { effect.listen(volts); };
        if (fader.atZero()) {
            awake = false;
            if constexpr (listens)
                effect.listen(volts);
            return bypassed;
        }
        if (!awake) {
            if constexpr (!listens)
                effect.reset();
            awake = true;
            unheard = fader.atOne() ? 0 : listenSamples;
        }
        const double effected = effect.next(volts);
        if (unheard > 0) {
            --unheard;
            return bypassed;
        }
        fader.move();
        return bypassed + fader.weight() * (effected - bypassed);
    }

private:
    Circuit wiring;
    Fader fader;
    int listenSamples = 0, unheard = 0;
    bool awake = false;
};

}  // namespace unit
