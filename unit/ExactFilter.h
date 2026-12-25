// The steep filters next to the digital chips: transistor followers in a row, with two poles each.
//
// They hardly bend the sound, so they are solved ahead of time as if they did not bend it at all. That is exact at any
// sample rate, where solving them step by step at 96 kHz would be up to 2 dB wrong in the top octave. Their circuits,
// with the transistors, are in tools/converter_input.cir, delay_output.cir and chorus_output.cir. A test compares them.
#pragma once

#include <array>
#include <initializer_list>
#include <vector>

namespace unit {

// Every resistor is 10K. The first capacitor goes back to the emitter, the second from the base to ground.
struct FollowerStage {
    double emitterFarads, baseFarads;
};

// A capacitor in front of the first stage, with a resistor to ground after it.
struct Coupling {
    double farads = 0.0, ohms = 0.0;
};

// The voltages on the capacitors, "states" here, and how they move.
struct FilterEquations {
    static constexpr int kStates = 6, kInput = kStates;
    using States = std::array<double, kStates>;
    using Row = std::array<double, kStates + 1>;  // how much of each state, and at kInput how much of the input

    std::array<Row, kStates> slope{};  // how fast each state changes
    Row out{};

    FilterEquations(Coupling coupling, std::initializer_list<FollowerStage> stages);
    double outOf(const States& states, double volts) const noexcept;
};

// For sound: what lies between two samples is taken as a smooth curve through the four around it. For that it has to
// wait for the next sample, so the answer comes one sample late.
class SmoothFilter {
public:
    SmoothFilter(std::initializer_list<FollowerStage> stages);
    void prepare(double rate) noexcept;
    void reset(double volts) noexcept;  // as if it had always been at "volts"
    double next(double volts) noexcept;

private:
    using States = FilterEquations::States;
    FilterEquations equations;
    std::array<States, FilterEquations::kStates> keep{};  // keep[column]: what is left of each state a sample later
    std::array<States, 4> add{};                          // what each of the four samples adds
    std::array<double, 4> samples{};
    States states{}, settled{};  // "settled": where 1 V leads in the end
};

// For a converter's stairs: the voltage stands still, and may jump once in each sample.
class StepFilter {
public:
    StepFilter(Coupling coupling, std::initializer_list<FollowerStage> stages);
    void prepare(double rate);  // allocates
    void reset(double volts) noexcept;
    double next() noexcept;                           // nothing jumps in this sample
    double next(double volts, double when) noexcept;  // jumps to "volts" at "when", from 0, its start, to 1, its end

private:
    using States = FilterEquations::States;
    static constexpr int kMoments = 256;
    double advance(double jump, double left) noexcept;

    FilterEquations equations;
    std::array<States, FilterEquations::kStates> keep{};
    std::vector<States> after;  // where 1 V leads in 0/256, 1/256 ... of a sample
    double held = 0.0;
    States states{}, settled{};
};

}  // namespace unit
