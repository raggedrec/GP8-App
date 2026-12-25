// Solves one circuit, one sample at a time.
//
// Each capacitor becomes a resistor plus a remembered current (the trapezoidal rule). Nodes that touch only fixed
// resistors, capacitors and op-amps are worked out ahead of time in prepare(), so each sample only solves for the
// "kept" nodes: those that touch a transistor, a diode, a gain chip or a part whose value can change.
//
// Most nodes are not connected to each other, so most of every matrix is zero. prepare() lists the entries that are
// not, and the steps that solving them takes. process() just follows the lists.
#pragma once

#include "engine/Devices.h"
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
    // Any voltage in the circuit is a weighted sum of the entries of "state": the kept nodes, each capacitor's
    // memory, the input, and 1.
    struct Reduced {
        std::vector<double> matrix;   // kept x kept, fixed parts only
        std::vector<double> sources;  // kept x state
        std::vector<double> rows;     // nodes x state
    };
    // Weighted sums with the zero weights left out.
    struct SparseRows {
        std::vector<int> start{0}, column;
        std::vector<double> weight;
        void add(const std::vector<double>& row);
        double sum(size_t row, const double* values) const noexcept;
    };
    struct Capacitor {
        int a, b, param;
        double farads, conductance;
    };

    // Where a part adds to the equations. matrix[i][j] is the entry for the current out of leg i and the voltage of
    // leg j. Legs that are not kept nodes point at spare entries that nothing reads.
    template <int Legs>
    struct Place {
        int volts[Legs];  // position in "state"
        int row[Legs];
        int matrix[Legs][Legs];
    };
    // The last voltages are those the part was worked out at on the last pass. See Junction in Devices.h.
    struct JfetPart { Place<3> at; Jfet device; double lastSource, lastDrain; };        // drain, gate, source
    struct PnpPart { Place<3> at; Pnp device; double lastEmitter, lastCollector; };     // collector, base, emitter
    struct DiodePart { Place<2> at; Diode device; double last; };                       // anode, cathode
    struct ChipPart { Place<2> at; int gainParam, mostParam; double gain, most; int overload; };  // in, out
    struct VariablePart { Place<2> at; int param; bool isCapacitor; double conductance; size_t capacitor; };

    // The steps of elimination for one kept node, with every entry that is always zero left out.
    struct Pair { int target, source; };
    struct RowStep { int factor, row, firstPair, lastPair; };
    struct Pivot { int row, diagonal, firstStep, lastStep, firstBack, lastBack; };

    Reduced reduce(bool capacitorsOpen) const;
    void plan(const Reduced& running, const Reduced& resting);
    int statePosition(int node) const;
    template <size_t Legs> Place<static_cast<int>(Legs)> place(const int (&nodes)[Legs]) const;
    void placeParts();
    void applyVariables() noexcept;

    enum Mode { kRunning, kResting };
    void sumSources(Mode mode) noexcept;  // fills "right"
    bool solveKept() noexcept;
    bool solveInSteps() noexcept;
    bool settle() noexcept;  // finds the resting state
    bool tryPasses(Mode mode, int mostPasses, double leak = 0.0) noexcept;
    bool addDevices() noexcept;  // false if any part had to be worked out away from its actual voltage
    void forgetPasses() noexcept;  // takes the voltages in "state" as the last ones every part was worked out at
    bool chipsStayed() const noexcept;
    bool eliminate() noexcept;  // leaves the moves in "residual"

    Netlist net;
    int inputNode, outputNode;
    double rate = 0.0;

    std::vector<int> kept;       // node numbers
    std::vector<int> keptIndex;  // node number to position in kept, or -1
    std::vector<double> known;   // supply voltage of each node, or NaN if it has to be solved
    std::vector<Capacitor> capacitors;

    std::vector<JfetPart> jfets;
    std::vector<PnpPart> pnps;
    std::vector<DiodePart> diodes;
    std::vector<ChipPart> chips;
    std::vector<VariablePart> variables;

    // The matrix is stored as a list of the entries that can be other than zero, plus one spare.
    std::vector<int> slot;                       // row x column to entry number
    std::vector<Pair> entries;                   // row and column of each entry
    size_t linearEntries = 0;                    // the first ones, which the resistors and capacitors use
    std::vector<double> fixed[2], live[2];       // by Mode: without and with the parts that can change
    std::vector<double> matrix;                  // with the devices too
    std::vector<Pivot> pivots;
    std::vector<RowStep> steps;
    std::vector<Pair> pairs, back;               // back: entry and row

    SparseRows sources[2], drops[2], output;     // by Mode
    std::vector<double> nodeRows;

    std::vector<double> state;                   // see Reduced. The supply voltages follow after the 1
    std::vector<double> lastMemory;              // the capacitor memory that the last solution used
    std::vector<double> before, restVolts;       // the kept nodes, one sample ago and settled
    std::vector<double> right, residual, inverse;  // right: the current that the sources push into each kept node
    std::vector<double> rightBefore, goal, reached;  // for solveInSteps() and settle()
    Stats counts;
};

}  // namespace engine
