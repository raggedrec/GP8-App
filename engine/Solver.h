// Solves one circuit, one sample at a time.
//
// Each capacitor becomes a resistor plus a remembered current (the trapezoidal rule). Nodes that touch only fixed
// resistors, capacitors and op-amps are worked out ahead of time in prepare(), so each sample only solves for the
// "kept" nodes: those that touch a transistor, a diode, a gain chip or a part whose value can change, and the output of
// every op-amp.
//
// An op-amp delivers whatever current its output needs, so the currents there say nothing. The equation of that node is
// the op-amp's own instead: V(out) / gain + V(minus) - V(plus) = 0. At its supply limit it becomes V(out) = limit.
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
    void reset(double restingInput = 0.0) noexcept;  // the settled state with this voltage at the input

    int param(std::string_view name) const;  // throws std::out_of_range
    void setParam(int index, double value) noexcept;

    double process(double inputVolts) noexcept;     // returns the voltage at "out"
    int node(std::string_view name) const { return net.node(name); }
    double nodeVoltage(int node) const noexcept;  // as of the last sample
    double nodeVoltage(std::string_view name) const { return nodeVoltage(node(name)); }

    struct Stats {
        std::uint64_t samples = 0, passes = 0, unsolved = 0;
    };
    Stats stats() const noexcept { return counts; }

private:
    // Any voltage in the circuit is a weighted sum of the entries of "state": the kept nodes, each capacitor's
    // memory, the input, 1, and the supplies that can change.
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
    struct BipolarPart { Place<3> at; Bipolar device; double lastEmitter, lastCollector; }; // collector, base, emitter
    struct DiodePart { Place<2> at; Diode device; double last; };                       // anode, cathode
    struct OpAmpPart { int row, firstEntry, lastEntry, diagonal; int side; };           // side: 1 or -1 at a limit
    struct ChipPart { Place<2> at; int gainParam, mostParam; double gain, most; int overload; };  // in, out
    struct CellPart { Place<2> at; int param; double gain; };                                      // in, out
    struct Supply { int node, param; };                                                            // one that changes
    struct VariablePart { Place<2> at; int param; bool isCapacitor; double conductance; size_t capacitor; };

    // The steps of elimination for one kept node, with every entry that is always zero left out.
    struct Pair { int target, source; };
    struct RowStep { int factor, row, firstPair, lastPair; };
    struct Pivot { int row, diagonal, firstStep, lastStep, firstBack, lastBack; };

    Reduced reduce(bool capacitorsOpen) const;
    void plan(const Reduced& running, const Reduced& resting);
    int statePosition(int node) const;
    size_t stateColumns() const;  // the entries of "state" that a weighted sum may use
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
    bool diodesShut() const noexcept;  // true if no diode passes anything, now or on the last pass
    bool opAmpsFree() const noexcept;  // true if none is at a limit
    void holdOpAmps() noexcept;   // swaps the equations of the op-amps that are at a limit
    bool limitOpAmps() noexcept;  // false if one has just reached a limit
    void saveSides(std::vector<int>& to) const noexcept;
    void restoreSides(const std::vector<int>& from) noexcept;
    bool eliminate() noexcept;  // leaves the moves in "residual"

    Netlist net;
    int inputNode, outputNode;
    double rate = 0.0;

    std::vector<int> kept;       // node numbers
    std::vector<int> keptIndex;  // node number to position in kept, or -1
    std::vector<char> driven;    // by node number: is it the output of an op-amp?
    std::vector<double> known;   // voltage of each node on a fixed supply, NaN for the others
    std::vector<Supply> supplies;
    std::vector<int> supplyIndex;  // node number to position in supplies, or -1
    std::vector<Capacitor> capacitors;

    std::vector<JfetPart> jfets;
    std::vector<BipolarPart> bipolars;
    std::vector<DiodePart> diodes;
    std::vector<ChipPart> chips;
    std::vector<OpAmpPart> opAmps;
    std::vector<int> opAmpEntries;               // the entries in the row of each op-amp
    std::vector<CellPart> cells;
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

    std::vector<double> state;                   // see Reduced. The fixed supply voltages follow
    std::vector<double> lastMemory;              // the capacitor memory that the last solution used
    std::vector<double> before, restVolts;       // the kept nodes, one sample ago and settled
    std::vector<double> right, residual, inverse;  // right: the current that the sources push into each kept node
    std::vector<double> rightBefore, goal, reached;  // for solveInSteps() and settle()
    std::vector<int> sidesBefore, sidesReached;  // the same, for op-amps
    Stats counts;
};

}  // namespace engine
