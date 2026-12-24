#include "engine/Solver.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace engine {

namespace {

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();
constexpr double kLeak = 1e-12;  // siemens to ground at rest, for nodes that only a capacitor would hold

constexpr double kMostMove = 0.3;     // volts any node may move in one pass
constexpr double kCloseEnough = 1e-5;  // volts. The next pass would change far less than this
constexpr int kMostPasses = 60;

// Solves the size x size system in m, overwriting the "columns" columns to its right with the answers.
bool eliminate(double* m, size_t size, size_t columns) noexcept {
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

Solver::Solver(Netlist netlist) : net(std::move(netlist)), inputNode(net.node("in")), outputNode(net.node("out")) {
    keptIndex.assign(net.nodes.size(), -1);
    known.assign(net.nodes.size(), kUnknown);
    known[0] = 0.0;

    const auto keep = [this](int node) {
        if (node != 0 && node != inputNode && std::isnan(known[static_cast<size_t>(node)]) &&
            keptIndex[static_cast<size_t>(node)] < 0) {
            keptIndex[static_cast<size_t>(node)] = static_cast<int>(kept.size());
            kept.push_back(node);
        }
    };

    for (const auto& e : net.elements)
        if (e.kind == 'V')
            known[static_cast<size_t>(e.nodes[0])] = e.value.number;
    for (const auto& e : net.elements) {
        const bool changes = e.value.param >= 0;
        if (e.kind == 'C')
            capacitors.push_back({e.nodes[0], e.nodes[1], e.value.param, e.value.number, 0.0});
        if (e.kind == 'R' && changes)
            variable.push_back({e.nodes[0], e.nodes[1], e.value.param, 1.0 / e.value.number});
        if ((e.kind == 'V' || e.kind == 'E') && changes)
            throw std::invalid_argument(e.name + " cannot use a changing value");
        if (changes || e.model >= 0 || e.kind == 'X')
            for (const int node : e.nodes)
                keep(node);
    }

    for (const auto& e : net.elements) {
        const auto leg = [&](size_t i) { return Leg{keptIndex[static_cast<size_t>(e.nodes[i])], e.nodes[i]}; };
        if (e.kind == 'X') {
            chips.push_back({leg(0), leg(1), e.value.param, ToneChip::gain(e.value.number)});
            continue;
        }
        if (e.model < 0)
            continue;
        const auto& model = net.models[static_cast<size_t>(e.model)];
        const auto expect = [&](const char* type) {
            if (model.type != type)
                throw std::invalid_argument(e.name + " uses " + model.name + ", which is another kind of part");
        };
        if (e.kind == 'J') {
            expect("njf");
            jfets.push_back({leg(0), leg(1), leg(2), Jfet(model)});
        } else if (e.kind == 'Q') {
            expect("pnp");
            pnps.push_back({leg(0), leg(1), leg(2), Pnp(model)});
        } else {
            expect("d");
            diodes.push_back({leg(0), leg(1), Diode(model)});
        }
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
    for (auto& r : variable)
        if (r.param == index)
            r.conductance = 1.0 / value;
    for (auto& c : chips)
        if (c.param == index)
            c.gain = ToneChip::gain(value);
    for (size_t i = 0; i < capacitors.size(); ++i)
        if (auto& c = capacitors[i]; c.param == index) {
            c.farads = value;
            if (rate > 0.0) {
                // Keep the voltage and current it has now.
                const double conductance = 2.0 * value * rate;
                const double held = voltage(running, c.a, lastMemory) - voltage(running, c.b, lastMemory);
                memory[i] += (conductance - c.conductance) * held;
                c.conductance = conductance;
            }
        }
}

Solver::Reduced Solver::reduce(bool capacitorsOpen) const {
    const size_t nodes = net.nodes.size(), k = kept.size(), caps = capacitors.size(), columns = caps + 2;

    // Number the unknowns: kept nodes, then the other nodes, then one current per op-amp.
    std::vector<int> number(nodes, -1);
    size_t total = k;
    for (size_t n = 0; n < nodes; ++n) {
        if (keptIndex[n] >= 0)
            number[n] = keptIndex[n];
        else if (static_cast<int>(n) != inputNode && std::isnan(known[n]))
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
        else
            m[equation * stride + total + caps + 1] -= weight * known[n];
    };
    const auto conduct = [&](int a, int b, double g) {
        for (const auto& [from, to] : {std::pair{a, b}, std::pair{b, a}})
            if (const int equation = number[static_cast<size_t>(from)]; equation >= 0) {
                add(static_cast<size_t>(equation), from, g);
                add(static_cast<size_t>(equation), to, -g);
            }
    };

    size_t current = firstCurrent;
    for (const auto& e : net.elements) {
        if (e.kind == 'R' && e.value.param < 0)
            conduct(e.nodes[0], e.nodes[1], 1.0 / e.value.number);
        if (e.kind == 'X')
            conduct(e.nodes[0], 0, 1.0 / ToneChip::kInputOhms);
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
            const auto& c = capacitors[i];
            if (c.param < 0)
                conduct(c.a, c.b, c.conductance);
            if (const int a = number[static_cast<size_t>(c.a)]; a >= 0)
                m[static_cast<size_t>(a) * stride + total + i] += 1.0;
            if (const int b = number[static_cast<size_t>(c.b)]; b >= 0)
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
    if (!eliminate(block.data(), removed, answers))
        throw std::invalid_argument("the circuit has a node that nothing holds");

    Reduced out;
    out.matrix.assign(k * k, 0.0);
    out.sources.assign(k * columns, 0.0);
    out.rows.assign(nodes * answers, 0.0);
    for (size_t i = 0; i < k; ++i) {
        const double* from = &m[i * stride];
        for (size_t j = 0; j < k; ++j)
            out.matrix[i * k + j] = from[j];
        for (size_t j = 0; j < columns; ++j)
            out.sources[i * columns + j] = from[total + j];
        for (size_t r = 0; r < removed; ++r) {
            const double link = from[k + r];
            if (link == 0.0)
                continue;
            const double* answer = &block[r * (removed + answers) + removed];
            for (size_t j = 0; j < k; ++j)
                out.matrix[i * k + j] += link * answer[j];
            for (size_t j = 0; j < columns; ++j)
                out.sources[i * columns + j] -= link * answer[k + j];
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
        } else {
            to[k + caps + 1] = known[n];
        }
    }
    return out;
}

void Solver::prepare(double sampleRate) {
    rate = sampleRate;
    for (auto& c : capacitors)
        c.conductance = 2.0 * c.farads * rate;
    running = reduce(false);
    resting = reduce(true);
    volts.assign(kept.size(), 0.0);
    previous = volts;
    linear.assign(kept.size() * (kept.size() + 1), 0.0);
    work = linear;
    memory.assign(capacitors.size(), 0.0);
    lastMemory.assign(capacitors.size(), 0.0);
    counts = {};
    input = 0.0;

    // Find the resting state from nothing: tie every node to ground, then let go in steps.
    for (double leak = 1e-2; leak > kLeak; leak *= 0.1) {
        loadLinear(resting, true, leak, memory);
        solveKept(1000);
    }
    loadLinear(resting, true, 0.0, memory);
    if (!solveKept(1000))
        throw std::runtime_error("the circuit has no resting state");
    restVolts = volts;
    reset();
    counts = {};
}

double Solver::voltage(const Reduced& r, int node, const std::vector<double>& with) const noexcept {
    const double* w = row(r, node);
    double sum = std::inner_product(volts.begin(), volts.end(), w, 0.0);
    w += volts.size();
    sum = std::inner_product(with.begin(), with.end(), w, sum);
    w += with.size();
    return sum + w[0] * input + w[1];
}

double Solver::voltage(Leg leg) const noexcept {
    if (leg.keptIndex >= 0)
        return volts[static_cast<size_t>(leg.keptIndex)];
    return leg.node == inputNode ? input : known[static_cast<size_t>(leg.node)];
}

class Solver::Equations {
public:
    Equations(std::vector<double>& equations, size_t keptCount) noexcept
        : m(equations.data()), stride(keptCount + 1), last(keptCount) {}

    // A current that leaves node "from" and enters node "to", is "amps" now, and grows by g per volt between them.
    void flow(Leg from, double fromVolts, Leg to, double toVolts, double amps, double g) noexcept {
        source(from, to, amps);
        slope(from, to, from, fromVolts, g);
        slope(from, to, to, toVolts, -g);
    }
    void source(Leg from, Leg to, double amps) noexcept {
        if (from.keptIndex >= 0) at(from, last) -= amps;
        if (to.keptIndex >= 0) at(to, last) += amps;
    }
    // How that current changes with the voltage of any node.
    void slope(Leg from, Leg to, Leg by, double byVolts, double g) noexcept {
        if (by.keptIndex < 0)
            return;
        const auto column = static_cast<size_t>(by.keptIndex);
        if (from.keptIndex >= 0) {
            at(from, column) += g;
            at(from, last) += g * byVolts;
        }
        if (to.keptIndex >= 0) {
            at(to, column) -= g;
            at(to, last) -= g * byVolts;
        }
    }

private:
    double& at(Leg row, size_t column) noexcept { return m[static_cast<size_t>(row.keptIndex) * stride + column]; }
    double* m;
    size_t stride, last;
};

// Everything that stays the same between passes.
void Solver::loadLinear(const Reduced& r, bool capacitorsOpen, double leak, const std::vector<double>& with) noexcept {
    const size_t k = kept.size(), columns = with.size() + 2;
    for (size_t i = 0; i < k; ++i) {
        const double* s = &r.sources[i * columns];
        double* line = &linear[i * (k + 1)];
        std::copy_n(&r.matrix[i * k], k, line);
        line[i] += leak;
        line[k] = std::inner_product(with.begin(), with.end(), s, s[with.size()] * input + s[with.size() + 1]);
    }
    const auto conduct = [&](int a, int b, double g) {
        for (const auto& [from, to] : {std::pair{a, b}, std::pair{b, a}}) {
            const int i = keptIndex[static_cast<size_t>(from)], j = keptIndex[static_cast<size_t>(to)];
            if (i < 0)
                continue;
            double* line = &linear[static_cast<size_t>(i) * (k + 1)];
            line[i] += g;
            if (j >= 0)
                line[j] -= g;
            else
                line[k] += g * (to == inputNode ? input : known[static_cast<size_t>(to)]);
        }
    };
    for (const auto& v : variable)
        conduct(v.a, v.b, v.conductance);
    if (!capacitorsOpen)
        for (const auto& c : capacitors)
            if (c.param >= 0)
                conduct(c.a, c.b, c.conductance);
}

void Solver::addDevices(Equations& equations) const noexcept {
    for (const auto& j : jfets) {
        const double g = voltage(j.gate), d = voltage(j.drain), s = voltage(j.source);
        // The channel works the same both ways round, so call the lower end the source.
        const bool swapped = d < s;
        const auto &top = swapped ? j.source : j.drain, &bottom = swapped ? j.drain : j.source;
        const double high = std::max(d, s), low = std::min(d, s);
        const auto channel = j.device.channel(g - low, high - low);
        equations.source(top, bottom, channel.amps);
        equations.slope(top, bottom, j.gate, g, channel.perGateVolt);
        equations.slope(top, bottom, top, high, channel.perDrainVolt);
        equations.slope(top, bottom, bottom, low, -channel.perGateVolt - channel.perDrainVolt);
        const auto toSource = j.device.gate(g - s), toDrain = j.device.gate(g - d);
        equations.flow(j.gate, g, j.source, s, toSource.value, toSource.slope);
        equations.flow(j.gate, g, j.drain, d, toDrain.value, toDrain.slope);
    }
    for (const auto& q : pnps) {
        const double c = voltage(q.collector), b = voltage(q.base), e = voltage(q.emitter);
        const auto forward = q.device.junction(e - b), reverse = q.device.junction(c - b);
        // Emitter to collector, then the two base currents.
        equations.source(q.emitter, q.collector, forward.value - reverse.value);
        equations.slope(q.emitter, q.collector, q.emitter, e, forward.slope);
        equations.slope(q.emitter, q.collector, q.base, b, reverse.slope - forward.slope);
        equations.slope(q.emitter, q.collector, q.collector, c, -reverse.slope);
        equations.flow(q.emitter, e, q.base, b, forward.value / q.device.forwardGain,
                       forward.slope / q.device.forwardGain);
        equations.flow(q.collector, c, q.base, b, reverse.value / q.device.reverseGain,
                       reverse.slope / q.device.reverseGain);
    }
    for (const auto& d : diodes) {
        const double a = voltage(d.anode), k = voltage(d.cathode);
        const auto i = d.device.current(a - k);
        equations.flow(d.anode, a, d.cathode, k, i.value, i.slope);
    }
    for (const auto& x : chips) {
        const double in = voltage(x.in);
        const auto i = ToneChip::current(in);
        const Leg ground{-1, 0};
        equations.source(ground, x.out, i.value * x.gain);
        equations.slope(ground, x.out, x.in, in, i.slope * x.gain);
    }
}

// Newton's method: treat every device as a straight line at the present guess, solve, and repeat.
bool Solver::solveKept(int mostPasses) noexcept {
    const size_t k = kept.size();
    if (k == 0)
        return true;
    std::copy(volts.begin(), volts.end(), previous.begin());
    for (int pass = 0; pass < mostPasses; ++pass) {
        ++counts.passes;
        std::copy(linear.begin(), linear.end(), work.begin());
        Equations equations(work, k);
        addDevices(equations);
        if (!eliminate(work.data(), k, 1))
            break;
        double largest = 0.0;
        for (size_t i = 0; i < k; ++i) {
            const double move = work[i * (k + 1) + k] - volts[i];
            if (!(std::abs(move) <= largest))  // written this way round so that NaN never counts as solved
                largest = std::abs(move);
            volts[i] += std::clamp(move, -kMostMove, kMostMove);
        }
        if (largest < kCloseEnough)
            return true;
    }
    std::copy(previous.begin(), previous.end(), volts.begin());
    ++counts.unsolved;
    return false;
}

void Solver::reset() noexcept {
    input = 0.0;
    std::fill(memory.begin(), memory.end(), 0.0);
    volts = restVolts;
    loadLinear(resting, true, 0.0, memory);
    solveKept(1000);  // the settings may have changed since prepare()
    for (size_t i = 0; i < capacitors.size(); ++i)
        lastMemory[i] = capacitors[i].conductance *
                        (voltage(resting, capacitors[i].a, memory) - voltage(resting, capacitors[i].b, memory));
    memory = lastMemory;
}

double Solver::process(double inputVolts) noexcept {
    input = inputVolts;
    ++counts.samples;
    loadLinear(running, false, 0.0, memory);
    solveKept(kMostPasses);
    const double out = voltage(running, outputNode, memory);
    // Work out every capacitor's next memory before replacing any, because each depends on all the others.
    for (size_t i = 0; i < capacitors.size(); ++i) {
        const auto& c = capacitors[i];
        lastMemory[i] =
            2.0 * c.conductance * (voltage(running, c.a, memory) - voltage(running, c.b, memory)) - memory[i];
    }
    std::swap(memory, lastMemory);
    return out;
}

double Solver::nodeVoltage(std::string_view name) const { return voltage(running, net.node(name), lastMemory); }

}  // namespace engine
