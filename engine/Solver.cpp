#include "engine/Solver.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <functional>

namespace engine {

namespace {

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();
constexpr double kLeak = 1e-12;  // siemens to ground at rest, for nodes that only a capacitor would hold
constexpr double kFirstLeak = 1e-2;  // siemens from every node to ground, where the search for the resting state starts
constexpr int kMostLeakSteps = 100;
constexpr int kSettlePasses = 100;  // the first steps have a long way to go

constexpr int kMostSteps = 60;
constexpr double kSmallestStep = 1e-4;  // of a sample

// Used by prepare() only. Solves the size x size system in m, overwriting the "columns" columns to its right with the answers.
bool eliminateDense(double* m, size_t size, size_t columns) {
    const size_t stride = size + columns;
    for (size_t p = 0; p < size; ++p) {
        size_t best = p;
        for (size_t r = p + 1; r < size; ++r)
            if (std::abs(m[r * stride + p]) > std::abs(m[best * stride + p]))
                best = r;
        if (!(std::abs(m[best * stride + p]) > 0.0))
            return false;
        if (best != p)
            std::swap_ranges(m + p * stride, m + (p + 1) * stride, m + best * stride);
        const double inverse = 1.0 / m[p * stride + p];
        for (size_t r = p + 1; r < size; ++r) {
            const double f = m[r * stride + p] * inverse;
            if (f != 0.0)
                for (size_t c = p; c < stride; ++c)
                    m[r * stride + c] -= f * m[p * stride + c];
        }
    }
    for (size_t p = size; p-- > 0;)
        for (size_t c = size; c < stride; ++c) {
            double sum = m[p * stride + c];
            for (size_t k = p + 1; k < size; ++k)
                sum -= m[p * stride + k] * m[k * stride + c];
            m[p * stride + c] = sum / m[p * stride + p];
        }
    return true;
}

}  // namespace

Solver::Solver(Netlist netlist, std::span<const CircuitCode> own)
    : net(std::move(netlist)), inputNode(net.node("in")), outputNode(net.node("out")), codes(own) {
    keptIndex.assign(net.nodes.size(), -1);
    known.assign(net.nodes.size(), kUnknown);
    driven.assign(net.nodes.size(), 0);
    supplyIndex.assign(net.nodes.size(), -1);
    known[0] = 0.0;

    const auto keep = [this](int node) {
        if (node != 0 && node != inputNode && std::isnan(known[static_cast<size_t>(node)]) &&
            supplyIndex[static_cast<size_t>(node)] < 0 && keptIndex[static_cast<size_t>(node)] < 0) {
            keptIndex[static_cast<size_t>(node)] = static_cast<int>(kept.size());
            kept.push_back(node);
        }
    };

    for (const auto& e : net.elements)
        if (e.kind == 'V') {
            const auto node = static_cast<size_t>(e.nodes[0]);
            if (e.value.param < 0) {
                known[node] = e.value.number;
            } else {
                supplyIndex[node] = static_cast<int>(supplies.size());
                supplies.push_back({e.nodes[0], e.value.param});
            }
        }
    paramUses.assign(net.params.size(), 0);
    const auto uses = [this](const Value& value, int where) {
        if (value.param >= 0)
            paramUses[static_cast<size_t>(value.param)] |= where;
    };
    for (const auto& e : net.elements) {
        const bool changes = e.value.param >= 0;
        uses(e.value, e.kind == 'A' ? kInChip : e.kind == 'T' ? kInCell : e.kind == 'V' ? kInSupply : kInVariable);
        uses(e.most, kInChip);
        if (e.kind == 'C')
            parts.capacitors.push_back({e.nodes[0], e.nodes[1], e.value.param, e.value.number, 0.0});
        if (e.kind == 'E' && changes)
            throw std::invalid_argument(e.name + " cannot use a changing value");
        if (e.model >= 0) {
            const auto& model = net.models[static_cast<size_t>(e.model)];
            const bool fits = e.kind == 'J'   ? model.type == "njf"
                              : e.kind == 'Q' ? model.type == "pnp" || model.type == "npn"
                                              : model.type == "d";
            if (!fits)
                throw std::invalid_argument(e.name + " uses " + model.name + ", which is another kind of part");
        }
        if (e.kind == 'O') {
            driven[static_cast<size_t>(e.nodes[2])] = 1;
            keep(e.nodes[2]);
        }
        if ((changes && e.kind != 'V') || e.model >= 0 || e.kind == 'A' || e.kind == 'T')
            for (const int node : e.nodes)
                keep(node);
    }
}

int Solver::param(std::string_view name) const {
    for (size_t i = 0; i < net.params.size(); ++i)
        if (net.params[i].name == name)
            return static_cast<int>(i);
    throw std::out_of_range("no setting called " + std::string(name));
}

void Solver::setParam(int index, double value) noexcept {
    net.params[static_cast<size_t>(index)].value = value;
    const int uses = paramUses[static_cast<size_t>(index)];
    if (uses & kInChip)
        for (auto& c : parts.chips) {
            if (c.gainParam == index)
                c.gain = value;
            if (c.mostParam == index)
                c.most = value;
        }
    if (uses & kInCell)
        for (auto& c : parts.cells)
            if (c.param == index)
                c.gain = value;
    if ((uses & kInSupply) && !state.empty())
        for (const auto& s : supplies)
            if (s.param == index)
                state[static_cast<size_t>(statePosition(s.node))] = value;
    if ((uses & kInVariable) == 0)
        return;
    for (auto& c : parts.capacitors)
        if (c.param == index)
            c.farads = value;
    for (auto& v : parts.variables) {
        if (v.param != index)
            continue;
        const double conductance = v.isCapacitor ? 2.0 * value * rate : 1.0 / value;
        if (v.isCapacitor) {
            // Keep the voltage and the current it has now.
            const double volts =
                state[static_cast<size_t>(v.at.volts[0])] - state[static_cast<size_t>(v.at.volts[1])];
            state[kept.size() + v.capacitor] += (conductance - v.conductance) * volts;
            parts.capacitors[v.capacitor].conductance = conductance;
        }
        v.conductance = conductance;
    }
    if (!parts.variables.empty())  // empty until prepare()
        applyVariables();
}

Solver::Reduced Solver::reduce(bool capacitorsOpen) const {
    const size_t nodes = net.nodes.size(), k = kept.size(), caps = parts.capacitors.size(), columns = stateColumns() - k;

    // Number the unknowns: kept nodes, then the other nodes, then one current per op-amp.
    std::vector<int> number(nodes, -1);
    size_t total = k;
    for (size_t n = 0; n < nodes; ++n) {
        if (keptIndex[n] >= 0)
            number[n] = keptIndex[n];
        else if (static_cast<int>(n) != inputNode && std::isnan(known[n]) && supplyIndex[n] < 0)
            number[n] = static_cast<int>(total++);
    }
    const size_t firstCurrent = total;
    total += static_cast<size_t>(
        std::count_if(net.elements.begin(), net.elements.end(), [](auto& e) { return e.kind == 'E'; }));

    const size_t stride = total + columns;
    std::vector<double> m(total * stride, 0.0);
    // Adds "weight x voltage of node" to one equation, on the unknown side or the source side.
    const auto add = [&](size_t equation, int node, double weight) {
        const auto n = static_cast<size_t>(node);
        if (number[n] >= 0)
            m[equation * stride + static_cast<size_t>(number[n])] += weight;
        else if (node == inputNode)
            m[equation * stride + total + caps] -= weight;
        else if (supplyIndex[n] >= 0)
            m[equation * stride + total + caps + 2 + static_cast<size_t>(supplyIndex[n])] -= weight;
        else
            m[equation * stride + total + caps + 1] -= weight * known[n];
    };
    const auto conduct = [&](int a, int b, double g) {
        for (const auto& [from, to] : {std::pair{a, b}, std::pair{b, a}})
            if (const int equation = number[static_cast<size_t>(from)]; equation >= 0 && !driven[static_cast<size_t>(from)]) {
                add(static_cast<size_t>(equation), from, g);
                add(static_cast<size_t>(equation), to, -g);
            }
    };

    size_t current = firstCurrent;
    for (const auto& e : net.elements) {
        if (e.kind == 'R' && e.value.param < 0)
            conduct(e.nodes[0], e.nodes[1], 1.0 / e.value.number);
        if (e.kind == 'A')
            conduct(e.nodes[0], 0, 1.0 / GainChip::kInputOhms);
        if (e.kind == 'O') {
            const auto equation = static_cast<size_t>(number[static_cast<size_t>(e.nodes[2])]);
            add(equation, e.nodes[2], 1.0 / OpAmp::kGain);
            add(equation, e.nodes[1], 1.0);
            add(equation, e.nodes[0], -1.0);
        }
        if (e.kind == 'E') {
            if (const int out = number[static_cast<size_t>(e.nodes[0])]; out >= 0)
                m[static_cast<size_t>(out) * stride + current] += 1.0;
            add(current, e.nodes[0], 1.0);
            add(current, e.nodes[2], -e.value.number);
            add(current, e.nodes[3], e.value.number);
            ++current;
        }
    }
    if (capacitorsOpen) {
        for (size_t n = 1; n < nodes; ++n)
            if (number[n] >= 0)
                conduct(static_cast<int>(n), 0, kLeak);
    } else {
        for (size_t i = 0; i < caps; ++i) {
            const auto& c = parts.capacitors[i];
            if (c.param < 0)
                conduct(c.a, c.b, c.conductance);
            if (const int a = number[static_cast<size_t>(c.a)]; a >= 0 && !driven[static_cast<size_t>(c.a)])
                m[static_cast<size_t>(a) * stride + total + i] += 1.0;
            if (const int b = number[static_cast<size_t>(c.b)]; b >= 0 && !driven[static_cast<size_t>(c.b)])
                m[static_cast<size_t>(b) * stride + total + i] -= 1.0;
        }
    }

    // Work out the nodes that are not kept in terms of the kept nodes and the sources.
    const size_t removed = total - k, answers = k + columns;
    std::vector<double> block(removed * (removed + answers));
    for (size_t r = 0; r < removed; ++r) {
        const double* from = &m[(k + r) * stride];
        double* to = &block[r * (removed + answers)];
        std::copy(from + k, from + total, to);
        std::transform(from, from + k, to + removed, std::negate<>{});
        std::copy(from + total, from + stride, to + removed + k);
    }
    if (!eliminateDense(block.data(), removed, answers))
        throw std::invalid_argument("the circuit has a node that nothing holds");

    Reduced out;
    out.matrix.assign(k * k, 0.0);
    out.sources.assign(k * answers, 0.0);
    out.rows.assign(nodes * answers, 0.0);
    for (size_t i = 0; i < k; ++i) {
        const double* from = &m[i * stride];
        for (size_t j = 0; j < k; ++j)
            out.matrix[i * k + j] = from[j];
        for (size_t j = 0; j < columns; ++j)
            out.sources[i * answers + k + j] = from[total + j];
        for (size_t r = 0; r < removed; ++r) {
            const double link = from[k + r];
            if (link == 0.0)
                continue;
            const double* answer = &block[r * (removed + answers) + removed];
            for (size_t j = 0; j < k; ++j)
                out.matrix[i * k + j] += link * answer[j];
            for (size_t j = 0; j < columns; ++j)
                out.sources[i * answers + k + j] -= link * answer[k + j];
        }
    }
    for (size_t n = 0; n < nodes; ++n) {
        double* to = &out.rows[n * answers];
        if (keptIndex[n] >= 0) {
            to[keptIndex[n]] = 1.0;
        } else if (number[n] >= 0) {
            const double* answer = &block[(static_cast<size_t>(number[n]) - k) * (removed + answers) + removed];
            std::copy(answer, answer + answers, to);
        } else if (static_cast<int>(n) == inputNode) {
            to[k + caps] = 1.0;
        } else if (supplyIndex[n] >= 0) {
            to[k + caps + 2 + static_cast<size_t>(supplyIndex[n])] = 1.0;
        } else {
            to[k + caps + 1] = known[n];
        }
    }
    return out;
}

void Solver::SparseRows::add(const std::vector<double>& row) {
    for (size_t i = 0; i < row.size(); ++i)
        if (row[i] != 0.0) {
            column.push_back(static_cast<int>(i));
            weight.push_back(row[i]);
        }
    start.push_back(static_cast<int>(column.size()));
}

inline double Solver::SparseRows::sum(size_t row, const double* values) const noexcept {
    double total = 0.0;
    for (auto i = static_cast<size_t>(start[row]), end = static_cast<size_t>(start[row + 1]); i < end; ++i)
        total += weight[i] * values[column[i]];
    return total;
}

int Solver::statePosition(int node) const {
    const auto n = static_cast<size_t>(node);
    if (keptIndex[n] >= 0)
        return keptIndex[n];
    const auto input = kept.size() + parts.capacitors.size();
    if (supplyIndex[n] >= 0)
        return static_cast<int>(input + 2) + supplyIndex[n];
    return static_cast<int>(node == inputNode ? input : stateColumns() + n);
}

size_t Solver::stateColumns() const {
    return kept.size() + parts.capacitors.size() + 2 + supplies.size();
}

template <size_t Legs>
Place<static_cast<int>(Legs)> Solver::place(const int (&nodes)[Legs]) const {
    Place<static_cast<int>(Legs)> p{};
    const auto spareRow = static_cast<int>(kept.size()), spareEntry = static_cast<int>(entries.size());
    for (size_t i = 0; i < Legs; ++i) {
        const int row = driven[static_cast<size_t>(nodes[i])] ? -1 : keptIndex[static_cast<size_t>(nodes[i])];
        p.volts[i] = statePosition(nodes[i]);
        p.row[i] = row >= 0 ? row : spareRow;
        for (size_t j = 0; j < Legs; ++j) {
            const int column = keptIndex[static_cast<size_t>(nodes[j])];
            p.matrix[i][j] = row >= 0 && column >= 0
                                 ? slot[static_cast<size_t>(row) * kept.size() + static_cast<size_t>(column)]
                                 : spareEntry;
        }
    }
    return p;
}

// Decides which entries of the matrix exist and the order to eliminate them in.
void Solver::plan(const Reduced& runningParts, const Reduced& restingParts) {
    const size_t k = kept.size();
    std::vector<char> linear(k * k, 0), used(k * k, 0);
    const auto link = [&](std::vector<char>& in, int a, int b) {
        const int i = keptIndex[static_cast<size_t>(a)], j = keptIndex[static_cast<size_t>(b)];
        if (i >= 0 && j >= 0 && !driven[static_cast<size_t>(a)])
            in[static_cast<size_t>(i) * k + static_cast<size_t>(j)] = 1;
    };
    for (size_t i = 0; i < k * k; ++i)
        linear[i] = runningParts.matrix[i] != 0.0 || restingParts.matrix[i] != 0.0 || i % (k + 1) == 0;
    for (const auto& e : net.elements)
        for (const int a : e.nodes)
            for (const int b : e.nodes) {
                if (e.value.param >= 0 && (e.kind == 'R' || e.kind == 'C'))
                    link(linear, a, b);
                if (e.model >= 0 || e.kind == 'A' || e.kind == 'T')
                    link(used, a, b);
            }
    for (size_t i = 0; i < k * k; ++i)
        used[i] = used[i] || linear[i];

    // Eliminate the least connected node first, which fills in the fewest zeros.
    std::vector<size_t> order;
    std::vector<char> done(k, 0);
    while (order.size() < k) {
        size_t best = k, bestCost = 0;
        for (size_t p = 0; p < k; ++p) {
            if (done[p])
                continue;
            size_t rows = 0, columns = 0;
            for (size_t i = 0; i < k; ++i)
                if (!done[i] && i != p) {
                    rows += used[i * k + p] ? 1 : 0;
                    columns += used[p * k + i] ? 1 : 0;
                }
            if (best == k || rows * columns < bestCost) {
                best = p;
                bestCost = rows * columns;
            }
        }
        done[best] = 1;
        order.push_back(best);
        for (size_t r = 0; r < k; ++r)
            for (size_t c = 0; c < k; ++c)
                if (!done[r] && !done[c] && used[r * k + best] && used[best * k + c])
                    used[r * k + c] = 1;
    }

    slot.assign(k * k, -1);
    entries.clear();
    for (const auto* wanted : {&linear, &used}) {
        for (size_t i = 0; i < k * k; ++i)
            if ((*wanted)[i] && slot[i] < 0) {
                slot[i] = static_cast<int>(entries.size());
                entries.push_back({static_cast<int>(i / k), static_cast<int>(i % k)});
            }
        if (wanted == &linear)
            linearEntries = entries.size();
    }

    pivots.clear();
    steps.clear();
    pairs.clear();
    back.clear();
    std::fill(done.begin(), done.end(), 0);
    for (const size_t p : order) {
        done[p] = 1;
        Pivot pivot{static_cast<int>(p), slot[p * k + p], static_cast<int>(steps.size()), 0,
                    static_cast<int>(back.size()), 0};
        for (size_t c = 0; c < k; ++c)
            if (!done[c] && slot[p * k + c] >= 0)
                back.push_back({slot[p * k + c], static_cast<int>(c)});
        for (size_t r = 0; r < k; ++r) {
            if (done[r] || slot[r * k + p] < 0)
                continue;
            RowStep step{slot[r * k + p], static_cast<int>(r), static_cast<int>(pairs.size()), 0};
            for (size_t c = 0; c < k; ++c)
                if (!done[c] && slot[p * k + c] >= 0)
                    pairs.push_back({slot[r * k + c], slot[p * k + c]});
            step.lastPair = static_cast<int>(pairs.size());
            steps.push_back(step);
        }
        pivot.lastStep = static_cast<int>(steps.size());
        pivot.lastBack = static_cast<int>(back.size());
        pivots.push_back(pivot);
    }
}

void Solver::placeParts() {
    parts.jfets.clear();
    parts.bipolars.clear();
    parts.diodes.clear();
    parts.chips.clear();
    parts.cells.clear();
    parts.opAmps.clear();
    opAmpEntries.clear();
    parts.variables.clear();
    const auto valueOf = [this](const Value& v) {
        return v.param >= 0 ? net.params[static_cast<size_t>(v.param)].value : v.number;
    };
    size_t capacitor = 0;
    for (const auto& e : net.elements) {
        const auto& n = e.nodes;
        const int param = e.value.param;
        const double value = valueOf(e.value);
        const auto* model = e.model >= 0 ? &net.models[static_cast<size_t>(e.model)] : nullptr;
        switch (e.kind) {
            case 'J': parts.jfets.push_back({place({n[0], n[1], n[2]}), Jfet(*model), 0.0, 0.0}); break;
            case 'Q': parts.bipolars.push_back({place({n[0], n[1], n[2]}), Bipolar(*model), 0.0, 0.0}); break;
            case 'D': parts.diodes.push_back({place({n[0], n[1]}), Diode(*model), 0.0}); break;
            case 'A': parts.chips.push_back({place({n[0], n[1]}), param, e.most.param, value, valueOf(e.most), 0}); break;
            case 'T': parts.cells.push_back({place({n[0], n[1]}), param, value, 0.0}); break;
            case 'O': {
                const auto row = static_cast<size_t>(keptIndex[static_cast<size_t>(n[2])]);
                const auto first = static_cast<int>(opAmpEntries.size());
                for (size_t column = 0; column < kept.size(); ++column)
                    if (const int entry = slot[row * kept.size() + column]; entry >= 0)
                        opAmpEntries.push_back(entry);
                parts.opAmps.push_back({static_cast<int>(row), first, static_cast<int>(opAmpEntries.size()),
                                  slot[row * kept.size() + row], 0});
                break;
            }
            case 'R':
                if (param >= 0)
                    parts.variables.push_back({place({n[0], n[1]}), param, false, 1.0 / value, 0});
                break;
            case 'C':
                if (param >= 0)
                    parts.variables.push_back({place({n[0], n[1]}), param, true, 2.0 * value * rate, capacitor});
                ++capacitor;
                break;
            default: break;
        }
    }
}

// Marks the steps of elimination that come out the same at every pass: those that use no entry of the matrix that a
// curved part or a gain chip adds to, or that a step which does has changed.
void Solver::findEarlySteps() {
    std::vector<char> changes(entries.size() + 1, 0);
    const auto mark = [&changes](const auto& list) {
        for (const auto& part : list)
            for (const auto& row : part.at.matrix)
                for (const int entry : row)
                    changes[static_cast<size_t>(entry)] = 1;
    };
    mark(parts.jfets);
    mark(parts.bipolars);
    mark(parts.diodes);
    for (const auto& x : parts.chips)
        changes[static_cast<size_t>(x.at.matrix[1][0])] = 1;
    for (const auto& x : parts.cells)
        changes[static_cast<size_t>(x.at.matrix[1][0])] = 1;
    for (auto& p : pivots) {
        p.early = !changes[static_cast<size_t>(p.diagonal)];
        for (int s = p.firstStep; s < p.lastStep; ++s) {
            auto& step = steps[static_cast<size_t>(s)];
            step.early = p.early && !changes[static_cast<size_t>(step.factor)];
            for (int i = step.firstPair; i < step.lastPair; ++i) {
                auto& pair = pairs[static_cast<size_t>(i)];
                pair.early = step.early && !changes[static_cast<size_t>(pair.source)];
                if (!pair.early)
                    changes[static_cast<size_t>(pair.target)] = 1;
            }
        }
    }
}

void Solver::applyVariables() noexcept {
    for (const Mode mode : {kRunning, kResting}) {
        std::copy(fixed[mode].begin(), fixed[mode].end(), live[mode].begin());
        for (const auto& v : parts.variables) {
            if (v.isCapacitor && mode == kResting)
                continue;
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j)
                    live[mode][static_cast<size_t>(v.at.matrix[i][j])] += i == j ? v.conductance : -v.conductance;
        }
    }
    eliminateEarly();
}

// Goes through the steps that are the same at every pass, so that code of its own can leave them out.
void Solver::eliminateEarly() noexcept {
    std::copy(live[kRunning].begin(), live[kRunning].end(), early.begin());
    double* m = early.data();
    for (const auto& p : pivots) {
        if (!p.early)
            continue;
        const double over = earlyInverse[static_cast<size_t>(p.row)] = 1.0 / m[p.diagonal];
        for (int s = p.firstStep; s < p.lastStep; ++s) {
            const auto& step = steps[static_cast<size_t>(s)];
            if (!step.early)
                continue;
            m[step.factor] *= over;
            for (int i = step.firstPair; i < step.lastPair; ++i)
                if (const auto& pair = pairs[static_cast<size_t>(i)]; pair.early)
                    m[pair.target] -= m[step.factor] * m[pair.source];
        }
    }
}

// A number that differs between circuits whose code would differ.
std::uint64_t Solver::shape() const noexcept {
    std::uint64_t hash = 14695981039346656037u;
    const auto mix = [&hash](auto... values) { ((hash = (hash ^ static_cast<std::uint64_t>(values)) * 1099511628211u), ...); };
    const auto mixRows = [&mix](const SparseRows& rows) {
        for (const int s : rows.start) mix(s);
        for (const int x : rows.column) mix(x);
    };
    mix(kept.size(), parts.capacitors.size(), entries.size(), linearEntries);
    mixRows(sources[kRunning]);
    mixRows(drops[kRunning]);
    mixRows(output);
    for (const auto& e : entries) mix(e.target, e.source);
    for (const auto& p : pivots) mix(p.row, p.diagonal, p.firstStep, p.lastStep, p.firstBack, p.lastBack, p.early);
    for (const auto& s : steps) mix(s.factor, s.row, s.firstPair, s.lastPair, s.early);
    for (const auto& p : pairs) mix(p.target, p.source, p.early);
    for (const auto& b : back) mix(b.target, b.source);
    const auto mixParts = [&mix](const auto& list) {
        mix(list.size());
        for (const auto& part : list) {
            for (const int x : part.at.volts) mix(x);
            for (const int x : part.at.row) mix(x);
            for (const auto& row : part.at.matrix)
                for (const int x : row) mix(x);
        }
    };
    mixParts(parts.jfets);
    mixParts(parts.bipolars);
    mixParts(parts.diodes);
    mixParts(parts.chips);
    mixParts(parts.cells);
    mixParts(parts.variables);
    for (const auto& x : parts.variables) mix(x.isCapacitor);
    for (const auto& o : parts.opAmps) mix(o.row, o.firstEntry, o.lastEntry, o.diagonal);
    for (const int entry : opAmpEntries) mix(entry);
    return hash;
}

void Solver::prepare(double sampleRate) {
    rate = sampleRate;
    for (auto& c : parts.capacitors)
        c.conductance = 2.0 * c.farads * rate;
    const Reduced reduced[2] = {reduce(false), reduce(true)};
    const size_t k = kept.size(), caps = parts.capacitors.size(), columns = stateColumns();

    plan(reduced[kRunning], reduced[kResting]);
    placeParts();
    findEarlySteps();
    for (const Mode mode : {kRunning, kResting}) {
        const auto& from = reduced[mode];
        fixed[mode].assign(entries.size() + 1, 0.0);
        for (size_t i = 0; i < k * k; ++i)
            if (slot[i] >= 0)
                fixed[mode][static_cast<size_t>(slot[i])] = from.matrix[i];
        live[mode] = fixed[mode];

        const auto rowOf = [&](const std::vector<double>& table, size_t row) {
            const auto at = table.begin() + static_cast<std::ptrdiff_t>(row * columns);
            return std::vector<double>(at, at + static_cast<std::ptrdiff_t>(columns));
        };
        sources[mode] = drops[mode] = {};
        for (size_t i = 0; i < k; ++i)
            sources[mode].add(rowOf(from.sources, i));
        for (const auto& c : parts.capacitors) {
            auto row = rowOf(from.rows, static_cast<size_t>(c.a));
            const auto other = rowOf(from.rows, static_cast<size_t>(c.b));
            std::transform(row.begin(), row.end(), other.begin(), row.begin(), std::minus<>{});
            drops[mode].add(row);
        }
        if (mode == kRunning) {
            output = {};
            output.add(rowOf(from.rows, static_cast<size_t>(outputNode)));
        }
    }
    nodeRows = reduced[kRunning].rows;
    early.assign(live[kRunning].size(), 0.0);
    earlyInverse.assign(k, 0.0);
    const auto own = std::find_if(codes.begin(), codes.end(), [s = shape()](const CircuitCode& x) { return x.shape == s; });
    code = own != codes.end() ? &*own : nullptr;
    applyVariables();

    matrix = live[kRunning];
    state.assign(columns + net.nodes.size(), 0.0);
    state[k + caps + 1] = 1.0;
    for (const auto& s : supplies)
        state[static_cast<size_t>(statePosition(s.node))] = net.params[static_cast<size_t>(s.param)].value;
    for (size_t n = 0; n < net.nodes.size(); ++n)
        if (!std::isnan(known[n]))
            state[columns + n] = known[n];
    lastMemory.assign(caps, 0.0);
    before.assign(k, 0.0);
    before2.assign(k, 0.0);
    sidesBefore.assign(parts.opAmps.size(), 0);
    sidesReached.assign(parts.opAmps.size(), 0);
    for (auto* list : {&right, &rightBefore, &goal, &reached})
        list->assign(k, 0.0);
    residual.assign(k + 1, 0.0);
    inverse.assign(k, 0.0);

    if (!settle())
        throw std::runtime_error("the circuit has no resting state");
    restVolts.assign(state.begin(), state.begin() + static_cast<std::ptrdiff_t>(k));
    reset();
    counts = {};
}

// Adds what each device passes at the present voltages, and how steeply that changes.
bool Solver::addDevices() noexcept {
    const double* v = state.data();
    double* m = matrix.data();
    double* f = residual.data();
    bool exact = true;
    const auto add = [m, f]<int Legs>(const Place<Legs>& at, const Lines<Legs>& line) {
        for (int i = 0; i < Legs; ++i) {
            f[at.row[i]] += line.amps[i];
            for (int j = 0; j < Legs; ++j)
                m[at.matrix[i][j]] += line.slopes[i][j];
        }
    };
    const auto follow = [m, f](const auto& at, const Follower& line) {
        f[at.row[1]] += line.amps;
        m[at.matrix[1][0]] += line.slope;
    };
    for (auto& j : parts.jfets)
        add(j.at, lines(j, v[j.at.volts[0]], v[j.at.volts[1]], v[j.at.volts[2]], exact));
    for (auto& q : parts.bipolars)
        add(q.at, lines(q, v[q.at.volts[0]], v[q.at.volts[1]], v[q.at.volts[2]], exact));
    for (auto& d : parts.diodes)
        add(d.at, lines(d, v[d.at.volts[0]], v[d.at.volts[1]], exact));
    for (auto& x : parts.chips)
        follow(x.at, lines(x, v[x.at.volts[0]]));
    for (auto& t : parts.cells)
        follow(t.at, lines(t, v[t.at.volts[0]]));
    return exact;
}

void Solver::forgetPasses() noexcept {
    const double* v = state.data();
    for (auto& j : parts.jfets) {
        j.lastSource = v[j.at.volts[1]] - v[j.at.volts[2]];
        j.lastDrain = v[j.at.volts[1]] - v[j.at.volts[0]];
    }
    for (auto& q : parts.bipolars) {
        q.lastEmitter = q.device.sign * (v[q.at.volts[2]] - v[q.at.volts[1]]);
        q.lastCollector = q.device.sign * (v[q.at.volts[0]] - v[q.at.volts[1]]);
    }
    for (auto& d : parts.diodes)
        d.last = v[d.at.volts[0]] - v[d.at.volts[1]];
}

bool Solver::curvesFollowed() const noexcept {
    const double* v = state.data();
    const auto three = [v](const auto& p) { return followed(p, v[p.at.volts[0]], v[p.at.volts[1]], v[p.at.volts[2]]); };
    return std::all_of(parts.cells.begin(), parts.cells.end(), [v](auto& p) { return followed(p, v[p.at.volts[0]]); }) &&
           std::all_of(parts.diodes.begin(), parts.diodes.end(),
                       [v](auto& p) { return followed(p, v[p.at.volts[0]], v[p.at.volts[1]]); }) &&
           std::all_of(parts.bipolars.begin(), parts.bipolars.end(), three) &&
           std::all_of(parts.jfets.begin(), parts.jfets.end(), three);
}

bool Solver::opAmpsFree() const noexcept {
    return std::all_of(parts.opAmps.begin(), parts.opAmps.end(), [](const OpAmpPart& o) { return o.side == 0; });
}

bool Solver::opAmpsStayed(Mode mode) const noexcept {
    return std::all_of(parts.opAmps.begin(), parts.opAmps.end(), [this, mode](const OpAmpPart& o) {
        if (o.side == 0)
            return true;
        double equation = -right[static_cast<size_t>(o.row)];
        for (int i = o.firstEntry; i < o.lastEntry; ++i) {
            const auto entry = static_cast<size_t>(opAmpEntries[static_cast<size_t>(i)]);
            equation += live[mode][entry] * state[static_cast<size_t>(entries[entry].source)];
        }
        return equation * o.side <= 0.0;  // its inputs still call for more than the limit
    });
}

bool Solver::chipsStayed() const noexcept {
    return std::all_of(parts.chips.begin(), parts.chips.end(), [this](const ChipPart& x) {
        return GainChip::overload(state[static_cast<size_t>(x.at.volts[0])], x.most) == x.overload;
    });
}

void Solver::holdOpAmps() noexcept {
    for (auto& o : parts.opAmps) {
        if (o.side == 0)
            continue;
        double& equation = residual[static_cast<size_t>(o.row)];
        if (equation * o.side > 0.0) {  // its inputs call for less than the limit
            o.side = 0;
            continue;
        }
        for (int i = o.firstEntry; i < o.lastEntry; ++i)
            matrix[static_cast<size_t>(opAmpEntries[static_cast<size_t>(i)])] = 0.0;
        matrix[static_cast<size_t>(o.diagonal)] = 1.0;
        equation = state[static_cast<size_t>(o.row)] - o.side * OpAmp::kMostVolts;
    }
}

bool Solver::limitOpAmps() noexcept {
    bool stayed = true;
    for (auto& o : parts.opAmps) {
        double& volts = state[static_cast<size_t>(o.row)];
        if (o.side != 0 || std::abs(volts) <= OpAmp::kMostVolts)
            continue;
        o.side = volts > 0.0 ? 1 : -1;
        volts = o.side * OpAmp::kMostVolts;
        stayed = false;
    }
    return stayed;
}

void Solver::saveSides(std::vector<int>& to) const noexcept {
    for (size_t i = 0; i < parts.opAmps.size(); ++i)
        to[i] = parts.opAmps[i].side;
}

void Solver::restoreSides(const std::vector<int>& from) noexcept {
    for (size_t i = 0; i < parts.opAmps.size(); ++i)
        parts.opAmps[i].side = from[i];
}

bool Solver::eliminate() noexcept {
    double* m = matrix.data();
    double* f = residual.data();
    for (const auto& p : pivots) {
        const double diagonal = m[p.diagonal];
        if (diagonal == 0.0)
            return false;
        const double over = inverse[static_cast<size_t>(p.row)] = 1.0 / diagonal;
        for (int s = p.firstStep; s < p.lastStep; ++s) {
            const auto& step = steps[static_cast<size_t>(s)];
            const double factor = m[step.factor] * over;
            for (int i = step.firstPair; i < step.lastPair; ++i)
                m[pairs[static_cast<size_t>(i)].target] -= factor * m[pairs[static_cast<size_t>(i)].source];
            f[step.row] -= factor * f[p.row];
        }
    }
    for (auto p = pivots.rbegin(); p != pivots.rend(); ++p) {
        double sum = f[p->row];
        for (int i = p->firstBack; i < p->lastBack; ++i)
            sum -= m[back[static_cast<size_t>(i)].target] * f[back[static_cast<size_t>(i)].source];
        f[p->row] = sum * inverse[static_cast<size_t>(p->row)];
    }
    return true;
}

void Solver::sumSources(Mode mode) noexcept {
    const size_t k = kept.size();
    const double* v = state.data();
    for (size_t i = 0; i < k; ++i)
        right[i] = sources[mode].sum(i, v);
    for (const auto& part : parts.variables) {  // the ends that go to a supply or the input
        if (part.isCapacitor && mode == kResting)
            continue;
        for (const int end : {0, 1})
            if (part.at.volts[1 - end] >= static_cast<int>(k) && part.at.row[end] != static_cast<int>(k))
                right[static_cast<size_t>(part.at.row[end])] += part.conductance * v[part.at.volts[1 - end]];
    }
}

// "state" holds the guess on entry and the answer on exit. If there is none, it goes back to the voltages in "before".
bool Solver::solveKept(bool tryPassesFirst) noexcept {
    if (kept.empty())
        return true;
    sumSources(kRunning);
    if ((tryPassesFirst && tryPasses(kRunning, kMostPasses)) || solveInSteps()) {
        std::copy(right.begin(), right.end(), rightBefore.begin());
        return true;
    }
    std::copy(before.begin(), before.end(), state.begin());
    restoreSides(sidesBefore);
    forgetPasses();
    ++counts.unsolved;
    return false;
}

// When the circuit snaps from one state to another, the last voltages are too far from the next ones to find them in
// one go. So walk there: move the sources a part of the way, solve, and carry on from that solution.
bool Solver::solveInSteps() noexcept {
    const auto k = static_cast<std::ptrdiff_t>(kept.size());
    std::copy(right.begin(), right.end(), goal.begin());
    std::copy(before.begin(), before.end(), reached.begin());
    std::copy(sidesBefore.begin(), sidesBefore.end(), sidesReached.begin());
    double done = 0.0, step = 0.25;
    for (int tries = 0; tries < kMostSteps && step >= kSmallestStep; ++tries) {
        const double to = std::min(1.0, done + step);
        for (size_t i = 0; i < right.size(); ++i)
            right[i] = rightBefore[i] + to * (goal[i] - rightBefore[i]);
        std::copy(reached.begin(), reached.end(), state.begin());
        restoreSides(sidesReached);
        forgetPasses();
        if (!tryPasses(kRunning, kMostPasses)) {
            step *= 0.25;
            continue;
        }
        if (to >= 1.0)
            return true;
        std::copy(state.begin(), state.begin() + k, reached.begin());
        saveSides(sidesReached);
        done = to;
        step *= 2.0;
    }
    return false;
}

// Tries from the voltages in "state" first. If that fails it starts from nothing: every node is tied to ground through
// a resistor, which is then let go in steps, as small as they need to be.
bool Solver::settle() noexcept {
    const auto k = static_cast<std::ptrdiff_t>(kept.size());
    sumSources(kResting);
    forgetPasses();
    if (kept.empty() || tryPasses(kResting, kSettlePasses))
        return true;
    std::fill(reached.begin(), reached.end(), 0.0);
    std::fill(sidesReached.begin(), sidesReached.end(), 0);
    double leak = kFirstLeak, step = 0.1;
    for (int tries = 0; tries < kMostLeakSteps; ++tries) {
        std::copy(reached.begin(), reached.end(), state.begin());
        restoreSides(sidesReached);
        forgetPasses();
        if (tryPasses(kResting, kSettlePasses, leak)) {
            if (leak <= 0.0)
                return true;
            std::copy(state.begin(), state.begin() + k, reached.begin());
            saveSides(sidesReached);
            leak = leak > kLeak ? leak * step : 0.0;
        } else {
            leak = std::max(leak, kLeak) / step;  // back to the last one that worked, then a smaller step
            step = std::sqrt(step);
            leak *= step;
        }
    }
    return false;
}

// Newton's method: treat every device as a straight line at the present guess, solve, and repeat.
bool Solver::tryPasses(Mode mode, int mostPasses, double leak) noexcept {
    const size_t k = kept.size();
    double* v = state.data();
    for (int pass = 0; pass < mostPasses; ++pass) {
        ++counts.passes;
        std::copy(live[mode].begin(), live[mode].end(), matrix.begin());
        for (size_t i = 0; i < k; ++i)
            residual[i] = leak * v[i] - right[i];
        for (size_t e = 0; e < linearEntries; ++e)
            residual[static_cast<size_t>(entries[e].target)] += matrix[e] * v[entries[e].source];
        if (leak > 0.0)
            for (const auto& p : pivots)
                matrix[static_cast<size_t>(p.diagonal)] += leak;
        holdOpAmps();
        const bool exact = addDevices();
        if (!eliminate())
            return false;
        double largest = 0.0;
        for (size_t i = 0; i < k; ++i) {
            if (!std::isfinite(residual[i]))
                return false;
            largest = std::max(largest, std::abs(residual[i]));
            v[i] -= residual[i];
        }
        if (!limitOpAmps())
            continue;
        // Only the curved parts make an answer wrong. All else is exact after one pass, unless a gain chip or an op-amp
        // went into or out of overload.
        if (!exact || !chipsStayed())
            continue;
        if (leak > 0.0 ? largest < kLastStep : opAmpsStayed(mode) && (largest < kLastStep || curvesFollowed()))
            return true;
    }
    return false;
}

void Solver::reset(double restingInput) noexcept {
    const size_t k = kept.size(), caps = parts.capacitors.size();
    std::copy(restVolts.begin(), restVolts.end(), state.begin());
    std::copy(restVolts.begin(), restVolts.end(), before.begin());
    std::fill(sidesBefore.begin(), sidesBefore.end(), 0);
    restoreSides(sidesBefore);
    std::fill_n(state.begin() + static_cast<std::ptrdiff_t>(k), caps, 0.0);  // capacitor memory
    state[k + caps] = restingInput;
    if (!settle()) {  // the settings may have changed since prepare()
        std::copy(restVolts.begin(), restVolts.end(), state.begin());
        restoreSides(sidesBefore);
        ++counts.unsolved;
    }
    std::copy_n(state.begin(), k, before.begin());
    std::copy_n(state.begin(), k, before2.begin());
    saveSides(sidesBefore);
    for (size_t i = 0; i < caps; ++i)
        lastMemory[i] = parts.capacitors[i].conductance * drops[kResting].sum(i, state.data());
    std::copy(lastMemory.begin(), lastMemory.end(), state.begin() + static_cast<std::ptrdiff_t>(k));
    sumSources(kRunning);
    std::copy(right.begin(), right.end(), rightBefore.begin());
}

double Solver::process(double inputVolts) noexcept {
    const size_t k = kept.size(), caps = parts.capacitors.size();
    double* v = state.data();
    v[k + caps] = inputVolts;
    ++counts.samples;
    if (code != nullptr) {
        Step step{sources[kRunning].weight.data(), drops[kRunning].weight.data(), output.weight.data(),
                  live[kRunning].data(), early.data(), earlyInverse.data(),
                  v, lastMemory.data(), before.data(), before2.data(), rightBefore.data(), &parts, !opAmpsFree()};
        const bool solved = code->step(step);
        counts.passes += step.passes;
        if (solved)
            return step.out;
    }
    // Start from where the voltages are heading.
    for (size_t i = 0; i < k; ++i) {
        const double now = v[i];
        v[i] = 3.0 * (now - before[i]) + before2[i];
        before2[i] = before[i];
        before[i] = now;
    }
    saveSides(sidesBefore);
    solveKept(code == nullptr);
    const double out = output.sum(0, v);
    // Work out every capacitor's next memory before replacing any, because each depends on all the others.
    for (size_t i = 0; i < caps; ++i)
        lastMemory[i] = 2.0 * parts.capacitors[i].conductance * drops[kRunning].sum(i, v) - v[k + i];
    std::swap_ranges(lastMemory.begin(), lastMemory.end(), v + k);
    return out;
}

double Solver::nodeVoltage(int node) const noexcept {
    if (const int i = keptIndex[static_cast<size_t>(node)]; i >= 0)
        return state[static_cast<size_t>(i)];
    const size_t k = kept.size(), caps = parts.capacitors.size(), columns = stateColumns();
    const double* row = &nodeRows[static_cast<size_t>(node) * columns];
    double sum = 0.0;
    for (size_t i = 0; i < columns; ++i)
        sum += row[i] * (i >= k && i < k + caps ? lastMemory[i - k] : state[i]);
    return sum;
}

}  // namespace engine
