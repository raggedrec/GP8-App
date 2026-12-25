#include "engine/CodeWriter.h"

#include <algorithm>
#include <ostream>
#include <sstream>

namespace engine {

namespace {

// "(a + b) + (c + d)": in pairs, so that the computer can work on several at once.
std::string inPairs(const std::vector<std::string>& terms, const std::string& sign, size_t from, size_t to) {
    if (to - from == 1)
        return terms[from];
    const size_t middle = from + (to - from + 1) / 2;
    return "(" + inPairs(terms, sign, from, middle) + " " + sign + " " + inPairs(terms, sign, middle, to) + ")";
}

std::string inPairs(const std::vector<std::string>& terms, const std::string& sign) {
    return inPairs(terms, sign, 0, terms.size());
}

std::string item(const std::string& list, size_t number) { return list + "[" + std::to_string(number) + "]"; }

template <class List>
const auto& at(const List& list, int number) {
    return list[static_cast<size_t>(number)];
}

}  // namespace

CodeWriter::CodeWriter(std::ostream& to) : out(to) {
    out << "// Written by tools/write_code.cpp during the build. Do not edit.\n"
           "#include \"engine/CircuitCode.h\"\n\n#include <cmath>\n\n"
           "namespace engine {\n\nnamespace {\n\n";
}

void CodeWriter::finish() {
    out << "constexpr CircuitCode kAll[] = {\n";
    for (const auto& [shape, name] : written)
        out << "    {" << shape << "u, " << name << "},\n";
    out << "};\n\n}  // namespace\n\nstd::span<const CircuitCode> allCircuitCode() noexcept { return kAll; }\n\n"
           "}  // namespace engine\n";
}

std::string CodeWriter::voltage(const Solver& s, int position) {
    return position < static_cast<int>(s.kept.size()) ? "v" + std::to_string(position)
                                                      : item("state", static_cast<size_t>(position));
}

std::string CodeWriter::sum(const Solver& s, const Solver::SparseRows& rows, size_t row, const char* weights) {
    std::string text;
    for (int i = rows.start[row]; i < rows.start[row + 1]; ++i)
        text += (text.empty() ? "" : " + ") + item(weights, static_cast<size_t>(i)) + " * " + voltage(s, at(rows.column, i));
    return text.empty() ? "0.0" : text;
}

std::string CodeWriter::currentOut(const Solver& s, int row) {
    std::string text = "-r" + std::to_string(row);
    for (size_t e = 0; e < s.linearEntries; ++e)
        if (s.entries[e].target == row)
            text += " + " + item("live", e) + " * v" + std::to_string(s.entries[e].source);
    return text;
}

// One pass, from the voltages in "v" to better ones. With "held" it allows for op-amps that are at a limit. Without,
// it can leave out the steps that are the same at every pass, because an op-amp's equation never changes.
std::string CodeWriter::pass(const Solver& s, bool held) {
    const std::string in = "            ";
    const int k = static_cast<int>(s.kept.size());
    std::vector<char> changes(s.entries.size() + 1, 0);
    const auto entry = [&](int e) {
        return at(changes, e) ? "m" + std::to_string(e) : item(held ? "live" : "early", static_cast<size_t>(e));
    };

    // Op-amps and parts. "followed": they pass what their lines said, at the voltages found.
    std::ostringstream parts;
    std::vector<std::string> followed, small;
    if (held)
        for (size_t i = 0; i < s.parts.opAmps.size(); ++i) {
            const auto& o = s.parts.opAmps[i];
            const auto h = "h" + std::to_string(i), row = std::to_string(o.row);
            parts << in << "if (" << h << " != 0 && f" << row << " * " << h << " > 0.0)\n"
                  << in << "    " << h << " = 0;  // its inputs call for less than the limit\n"
                  << in << "if (" << h << " != 0) {\n" << in << "   ";
            for (int e = o.firstEntry; e < o.lastEntry; ++e) {
                changes[static_cast<size_t>(at(s.opAmpEntries, e))] = 1;
                parts << " m" << at(s.opAmpEntries, e) << " = " << (at(s.opAmpEntries, e) == o.diagonal ? "1.0;" : "0.0;");
            }
            parts << "\n" << in << "    f" << row << " = v" << row << " - " << h << " * OpAmp::kMostVolts;\n" << in << "}\n";
            followed.push_back("(" + h + " == 0 || (" + currentOut(s, o.row) + ") * " + h + " <= 0.0)");
        }
    const auto changed = [&](int e, const std::string& by) {
        if (e == static_cast<int>(s.entries.size()))
            return;  // nothing reads the spare one
        changes[static_cast<size_t>(e)] = 1;
        parts << in << "m" << e << " += " << by << ";\n";
    };
    const auto addPart = [&]<int Legs>(const char* list, char letter, size_t number, const Place<Legs>& place, bool follower) {
        const std::string which = item(std::string("parts.") + list, number), line = letter + std::to_string(number);
        std::string volts;
        for (int leg = 0; leg < (follower ? 1 : Legs); ++leg)
            volts += ", " + voltage(s, place.volts[leg]);
        parts << in << "const auto " << line << " = lines(" << which << volts << (follower ? "" : ", exact") << ");\n";
        followed.push_back("followed(" + which + volts + ")");
        for (int leg = follower ? 1 : 0; leg < Legs; ++leg) {
            const auto i = static_cast<size_t>(leg);
            if (place.row[leg] < k)
                parts << in << "f" << place.row[leg] << " += " << (follower ? line + ".amps" : item(line + ".amps", i)) << ";\n";
            for (int other = 0; other < (follower ? 1 : Legs); ++other)
                changed(place.matrix[leg][other],
                        follower ? line + ".slope" : item(item(line + ".slopes", i), static_cast<size_t>(other)));
        }
    };
    const auto addParts = [&](const char* name, char letter, const auto& list, bool follower) {
        for (size_t i = 0; i < list.size(); ++i)
            addPart(name, letter, i, list[i].at, follower);
    };
    addParts("jfets", 'j', s.parts.jfets, false);
    addParts("bipolars", 'q', s.parts.bipolars, false);
    addParts("diodes", 'd', s.parts.diodes, false);
    addParts("chips", 'a', s.parts.chips, true);
    addParts("cells", 't', s.parts.cells, true);

    std::ostringstream solving;
    for (const auto& p : s.pivots) {
        const auto row = std::to_string(p.row);
        const bool pivotEarly = !held && p.early;
        solving << in << "const double i" << row << " = "
                << (pivotEarly ? item("inverse", static_cast<size_t>(p.row)) : "1.0 / " + entry(p.diagonal)) << ";\n";
        for (int i = p.firstStep; i < p.lastStep; ++i) {
            const auto& step = at(s.steps, i);
            const bool stepEarly = !held && step.early;
            solving << in << "const double l" << i << " = " << entry(step.factor) << (stepEarly ? "" : " * i" + row) << ";\n";
            for (int j = step.firstPair; j < step.lastPair; ++j) {
                const auto& pair = at(s.pairs, j);
                if (!held && pair.early)
                    continue;
                changes[static_cast<size_t>(pair.target)] = 1;
                solving << in << "m" << pair.target << " -= l" << i << " * " << entry(pair.source) << ";\n";
            }
            solving << in << "f" << step.row << " -= l" << i << " * f" << row << ";\n";
        }
    }
    for (auto p = s.pivots.rbegin(); p != s.pivots.rend(); ++p) {
        solving << in << "const double x" << p->row << " = (f" << p->row;
        for (int i = p->firstBack; i < p->lastBack; ++i)
            solving << " - " << entry(at(s.back, i).target) << " * x" << at(s.back, i).source;
        solving << ") * i" << p->row << ";\n";
    }

    std::ostringstream text;
    for (int i = 0; i < k; ++i)
        text << in << "double f" << i << " = " << currentOut(s, i) << ";\n";
    for (size_t e = 0; e < s.entries.size(); ++e)
        if (changes[e])
            text << in << "double m" << e << " = " << item(held ? "live" : "early", e) << ";\n";
    text << parts.str() << solving.str();

    std::vector<std::string> moves;
    for (int i = 0; i < k; ++i) {
        moves.push_back("x" + std::to_string(i));
        small.push_back("(std::abs(" + moves.back() + ") < kLastStep)");
    }
    text << in << "if (!std::isfinite(" << inPairs(moves, "+") << "))\n" << in << "    return false;\n";
    for (int i = 0; i < k; ++i)
        text << in << "v" << i << " -= x" << i << ";\n";

    if (!s.parts.opAmps.empty()) {
        std::vector<std::string> within;
        for (size_t i = 0; i < s.parts.opAmps.size(); ++i)
            within.push_back((held ? "((h" + std::to_string(i) + " != 0) | " : "(") +
                             ("(std::abs(v" + std::to_string(s.parts.opAmps[i].row) + ") <= OpAmp::kMostVolts))"));
        text << in << "if (!(" << inPairs(within, "&") << ")) {  // one has gone beyond its limit\n" << (held ? "" : in + "    held = true;\n");
        for (size_t i = 0; i < s.parts.opAmps.size(); ++i)
            text << in << "    limit(v" << s.parts.opAmps[i].row << ", h" << i << ");\n";
        text << in << "    continue;\n" << in << "}\n";
    }

    // The op-amps and the gain chips must have stayed as they were. The curved parts may instead have moved little.
    std::vector<std::string> curved;
    text << in << "solved = exact";
    for (const auto& check : followed)
        if (const bool isCurved = check.starts_with("followed(") && !check.starts_with("followed(parts.chips"); isCurved)
            curved.push_back(check);
        else
            text << " &&\n" << in << "         " << check;
    if (!curved.empty()) {
        text << " &&\n" << in << "         ((";
        for (size_t i = 0; i < curved.size(); ++i)
            text << (i > 0 ? " &&\n" + in + "           " : "") << curved[i];
        text << ") ||\n" << in << "          " << inPairs(small, "&") << ")";
    }
    text << ";\n";
    return text.str();
}

void CodeWriter::add(std::string_view name, const Solver& s) {
    const std::uint64_t shape = s.shape();
    if (std::any_of(written.begin(), written.end(), [shape](const auto& w) { return w.first == shape; }))
        return;
    written.emplace_back(shape, name);

    const size_t k = s.kept.size(), caps = s.parts.capacitors.size(), opAmps = s.parts.opAmps.size();
    const auto pointer = [this](const char* type, const char* variable, const char* member) {
        out << "    [[maybe_unused]] " << type << "* const " << variable << " = s." << member << ";\n";
    };
    out << "// circuits/" << name << ".cir\nbool " << name << "(Step& s) noexcept {\n";
    pointer("const double", "source", "sourceWeights");
    pointer("const double", "drop", "dropWeights");
    pointer("const double", "heard", "outputWeights");
    pointer("const double", "live", "live");
    pointer("const double", "early", "early");
    pointer("const double", "inverse", "inverse");
    pointer("double", "state", "state");
    out << "    [[maybe_unused]] Parts& parts = *s.parts;\n";

    if (k > 0) {
        out << "    // what the sources push into each node, and where the voltages are heading\n";
        for (size_t i = 0; i < k; ++i) {
            out << "    const double r" << i << " = " << sum(s, s.sources[Solver::kRunning], i, "source");
            for (size_t n = 0; n < s.parts.variables.size(); ++n) {  // the ends that go to a supply or the input
                const auto& place = s.parts.variables[n].at;
                for (const int end : {0, 1})
                    if (place.row[end] == static_cast<int>(i) && place.volts[1 - end] >= static_cast<int>(k))
                        out << " + " << item("parts.variables", n) << ".conductance * " << voltage(s, place.volts[1 - end]);
            }
            out << ";\n    double v" << i << " = 3.0 * (" << item("state", i) << " - " << item("s.before", i) << ") + "
                << item("s.before2", i) << ";\n";
        }
        for (size_t i = 0; i < opAmps; ++i)
            out << "    int h" << i << " = " << item("parts.opAmps", i) << ".side;\n";
        if (opAmps > 0)
            out << "    bool held = s.held;\n";
        out << "    bool solved = false;\n"
               "    for (int pass = 0; !solved; ++pass) {\n"
               "        if (pass == kMostPasses)\n            return false;\n"
               "        ++s.passes;\n        [[maybe_unused]] bool exact = true;\n";
        if (opAmps > 0)
            out << "        if (held) {\n" << pass(s, true) << "        } else {\n" << pass(s, false) << "        }\n";
        else
            out << "        {\n" << pass(s, false) << "        }\n";
        out << "    }\n";
        for (size_t i = 0; i < opAmps; ++i)
            out << "    " << item("parts.opAmps", i) << ".side = h" << i << ";\n";
    }

    // Every capacitor's next memory depends on all the others.
    out << "    s.out = " << sum(s, s.output, 0, "heard") << ";\n";
    for (size_t i = 0; i < caps; ++i)
        out << "    const double n" << i << " = 2.0 * " << item("parts.capacitors", i) << ".conductance * ("
            << sum(s, s.drops[Solver::kRunning], i, "drop") << ") - " << item("state", k + i) << ";\n";
    for (size_t i = 0; i < caps; ++i)
        out << "    " << item("s.lastMemory", i) << " = " << item("state", k + i) << ";\n    " << item("state", k + i)
            << " = n" << i << ";\n";
    for (size_t i = 0; i < k; ++i)
        out << "    " << item("s.before2", i) << " = " << item("s.before", i) << ";\n    " << item("s.before", i) << " = "
            << item("state", i) << ";\n    " << item("state", i) << " = v" << i << ";\n    " << item("s.right", i)
            << " = r" << i << ";\n";
    out << "    return true;\n}\n\n";
}

}  // namespace engine
