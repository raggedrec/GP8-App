// Writes the code described in CircuitCode.h: every step that following a solver's lists would take, spelled out.
#pragma once

#include "engine/Solver.h"

#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

class CodeWriter {
public:
    explicit CodeWriter(std::ostream& to);
    // "solver" must have been prepared. A circuit with the same lists as an earlier one shares its code.
    void add(std::string_view name, const Solver& solver);
    void finish();

private:
    // The variables in the code are a letter and the number of a kept node, unless noted:
    // r what the sources push in, v voltage, f current out, x how far the voltage moves, i one over the pivot,
    // m an entry of the matrix that changes (by entry), l a step's factor (by step), h an op-amp's side (by op-amp).
    static std::string voltage(const Solver& s, int position);
    static std::string sum(const Solver& s, const Solver::SparseRows& rows, size_t row, const char* weights);
    static std::string currentOut(const Solver& s, int row);
    static std::string pass(const Solver& s, bool held);

    std::ostream& out;
    std::vector<std::pair<std::uint64_t, std::string>> written;
};

}  // namespace engine
