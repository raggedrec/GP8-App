// Solves one circuit, one sample at a time.
//
// Each capacitor becomes a resistor plus a remembered current (the trapezoidal rule). Nodes that touch only fixed
// resistors, capacitors and op-amps are worked out ahead of time in prepare(), so each sample only solves for the
// "kept" nodes: those that touch a transistor, a diode, a tone chip or a part whose value can change.
#pragma once

#include "engine/Netlist.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace engine {

class Solver {
public:
    explicit Solver(Netlist netlist);

    void prepare(double sampleRate);  // the only call that allocates. Ends with reset()
    void reset() noexcept;            // the settled state with 0 V at the input

    int param(std::string_view name) const;  // throws std::out_of_range
    void setParam(int index, double value) noexcept;

    double process(double inputVolts) noexcept;     // returns the voltage at "out"
    double nodeVoltage(std::string_view name) const;  // as of the last sample

    struct Stats {
        std::uint64_t samples = 0, passes = 0, unsolved = 0;
    };
    Stats stats() const noexcept { return counts; }

private:
    // Any voltage in the circuit is a weighted sum of: the kept nodes, each capacitor's memory, the input, and 1.
    struct Reduced {
        std::vector<double> matrix;   // kept x kept, fixed parts only
        std::vector<double> sources;  // kept x (caps + 2)
        std::vector<double> rows;     // nodes x (kept + caps + 2)
    };
    struct Capacitor {
        int a, b, param;
        double farads, conductance;
    };
    struct Resistor {  // only those whose value can change
        int a, b, param;
        double conductance;
    };

    Reduced reduce(bool capacitorsOpen) const;
    const double* row(const Reduced& r, int node) const { return r.rows.data() + static_cast<size_t>(node) * width(); }
    size_t width() const { return kept.size() + capacitors.size() + 2; }
    double voltage(const Reduced& r, int node, const std::vector<double>& memory) const noexcept;
    bool solveKept(const Reduced& r, bool capacitorsOpen, const std::vector<double>& memory) noexcept;

    Netlist net;
    int inputNode, outputNode;
    double rate = 0.0, input = 0.0;

    std::vector<int> kept;       // node numbers
    std::vector<int> keptIndex;  // node number to position in kept, or -1
    std::vector<double> known;   // supply voltage of each node, or NaN if it has to be solved
    std::vector<Capacitor> capacitors;
    std::vector<Resistor> variable;

    Reduced running, resting;
    std::vector<double> volts;                // kept nodes, last solution
    std::vector<double> memory, lastMemory;   // one per capacitor
    std::vector<double> work, right;
    Stats counts;
};

}  // namespace engine
