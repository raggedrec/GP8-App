#include "unit/ExactFilter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace unit {
namespace {
constexpr double kOhms = 10e3;
constexpr double kEmitterOhms = 18.1;  // what a transistor puts out at its 1.43 mA: 25.85 mV / 1.43 mA
constexpr double kBeta = 300.0;        // the base takes one 301st of the emitter's current. As in circuits/models.lib
constexpr int kStates = FilterEquations::kStates, kInput = FilterEquations::kInput;

constexpr size_t at(int i) { return static_cast<size_t>(i); }

// The equations, and up to four more rows for an input that is a curve: its height, slope, bend and change of bend.
constexpr int kSize = kStates + 4;
using Matrix = std::array<std::array<double, kSize>, kSize>;

Matrix times(const Matrix& a, const Matrix& b) noexcept {
    Matrix out{};
    for (size_t i = 0; i < kSize; ++i)
        for (size_t k = 0; k < kSize; ++k)
            for (size_t j = 0; j < kSize; ++j)
                out[i][j] += a[i][k] * b[k][j];
    return out;
}

// e to the power of a matrix: a row of terms for a small part of it, then squared until it is whole.
Matrix exponential(Matrix m) noexcept {
    double largest = 0.0;
    for (const auto& row : m) {
        double sum = 0.0;
        for (const double x : row)
            sum += std::abs(x);
        largest = std::max(largest, sum);
    }
    int halvings = 0;
    for (; largest > 0.1; largest /= 2.0)
        ++halvings;
    Matrix out{}, term{};
    for (size_t i = 0; i < kSize; ++i) {
        out[i][i] = term[i][i] = 1.0;
        for (auto& x : m[i])
            x = std::ldexp(x, -halvings);
    }
    for (int n = 1; n <= 12; ++n) {
        term = times(term, m);
        for (size_t i = 0; i < kSize; ++i)
            for (size_t j = 0; j < kSize; ++j) {
                term[i][j] /= n;
                out[i][j] += term[i][j];
            }
    }
    for (int i = 0; i < halvings; ++i)
        out = times(out, out);
    return out;
}

// Where the states and the input's curve lead in "seconds". The curve is counted in units of that time.
Matrix after(const FilterEquations& equations, double seconds) noexcept {
    Matrix m{};
    for (size_t i = 0; i < kStates; ++i) {
        for (size_t j = 0; j <= kInput; ++j)
            m[i][j] = seconds * equations.slope[i][j];
    }
    for (size_t i = kStates; i + 1 < kSize; ++i)
        m[i][i + 1] = 1.0;
    return exponential(m);
}

std::array<FilterEquations::States, kStates> keepOf(const Matrix& m) noexcept {
    std::array<FilterEquations::States, kStates> keep{};
    for (size_t i = 0; i < kStates; ++i)
        for (size_t j = 0; j < kStates; ++j)
            keep[j][i] = m[i][j];
    return keep;
}

FilterEquations::States step(const std::array<FilterEquations::States, kStates>& keep, const FilterEquations::States& x) noexcept {
    FilterEquations::States out{};
    for (size_t j = 0; j < kStates; ++j)
        for (size_t i = 0; i < kStates; ++i)
            out[i] += keep[j][i] * x[j];
    return out;
}
}  // namespace

// Each stage has two states: the voltage across its emitter capacitor, and the one on its base. "a" is the point between
// its two resistors, one "across" above the emitter. The emitter is a little below the base, by what its current makes in
// kEmitterOhms. As that current depends on the emitters itself, it is worked out in rounds. Each is 500 times closer.
FilterEquations::FilterEquations(Coupling coupling, std::initializer_list<FollowerStage> stages) {
    const auto mix = [](std::initializer_list<std::pair<double, Row>> parts) {
        Row sum{};
        for (const auto& [much, row] : parts)
            for (size_t i = 0; i < row.size(); ++i)
                sum[i] += much * row[i];
        return sum;
    };
    const auto just = [](int i) {
        Row row{};
        row[at(i)] = 1.0;
        return row;
    };
    const bool coupled = coupling.farads > 0.0;
    const int count = static_cast<int>(stages.size());
    const auto across = [&](int stage) { return just((coupled ? 1 : 0) + 2 * stage); };
    const auto base = [&](int stage) { return just((coupled ? 2 : 1) + 2 * stage); };

    // With a coupling capacitor, state 0 is the voltage across it.
    const Row input = coupled ? mix({{1.0, just(kInput)}, {-1.0, just(0)}}) : just(kInput);
    std::array<Row, 3> emitter{}, middle{}, intoCapacitor{}, current{};
    for (int stage = 0; stage < count; ++stage)
        emitter[at(stage)] = base(stage);
    for (int round = 0; round < 8; ++round) {
        for (int stage = 0; stage < count; ++stage)
            middle[at(stage)] = mix({{1.0, across(stage)}, {1.0, emitter[at(stage)]}});
        for (int stage = 0; stage < count; ++stage) {
            const size_t s = at(stage);
            intoCapacitor[s] = mix({{1.0 / kOhms, stage == 0 ? input : emitter[s - 1]}, {-2.0 / kOhms, middle[s]},
                                    {1.0 / kOhms, base(stage)}});
            current[s] = mix({{1.0 / kOhms, emitter[s]}, {-1.0, intoCapacitor[s]}});
            if (stage + 1 < count)
                current[s] = mix({{1.0, current[s]}, {1.0 / kOhms, emitter[s]}, {-1.0 / kOhms, middle[s + 1]}});
        }
        for (int stage = 0; stage < count; ++stage)
            emitter[at(stage)] = mix({{1.0, base(stage)}, {-kEmitterOhms, current[at(stage)]}});
    }

    if (coupled)
        slope[0] = mix({{1.0 / (coupling.ohms * coupling.farads), input}, {1.0 / (kOhms * coupling.farads), input},
                        {-1.0 / (kOhms * coupling.farads), middle[0]}});
    int state = coupled ? 1 : 0;
    for (int stage = 0; stage < count; ++stage) {
        const size_t s = at(stage);
        const auto& parts = stages.begin()[stage];
        slope[at(state++)] = mix({{1.0 / parts.emitterFarads, intoCapacitor[s]}});
        slope[at(state++)] = mix({{1.0 / (kOhms * parts.baseFarads), middle[s]}, {-1.0 / (kOhms * parts.baseFarads), base(stage)},
                                  {-1.0 / ((kBeta + 1.0) * parts.baseFarads), current[s]}});
    }
    out = emitter[at(count - 1)];
}

double FilterEquations::outOf(const States& states, double volts) const noexcept {
    double sum = out[kInput] * volts;
    for (size_t i = 0; i < kStates; ++i)
        sum += out[i] * states[i];
    return sum;
}

namespace {
// The states at which nothing changes any more with 1 V at the input. States that are not used stay at 0.
FilterEquations::States settledAt1V(const FilterEquations& equations) noexcept {
    auto rows = equations.slope;
    for (auto& row : rows)
        row[kInput] = -row[kInput];
    for (size_t i = 0; i < kStates; ++i) {
        size_t largest = i;
        for (size_t k = i; k < kStates; ++k)
            if (std::abs(rows[k][i]) > std::abs(rows[largest][i]))
                largest = k;
        std::swap(rows[i], rows[largest]);
        for (size_t k = 0; k < kStates; ++k)
            if (k != i && rows[i][i] != 0.0) {
                const double share = rows[k][i] / rows[i][i];
                for (size_t j = 0; j <= kInput; ++j)
                    rows[k][j] -= share * rows[i][j];
            }
    }
    FilterEquations::States out{};
    for (size_t i = 0; i < kStates; ++i)
        out[i] = rows[i][i] == 0.0 ? 0.0 : rows[i][kInput] / rows[i][i];
    return out;
}
FilterEquations::States times(double volts, FilterEquations::States states) noexcept {
    for (auto& x : states)
        x *= volts;
    return states;
}
}  // namespace

SmoothFilter::SmoothFilter(std::initializer_list<FollowerStage> stages) : equations({}, stages) {}

void SmoothFilter::prepare(double rate) noexcept {
    const auto m = after(equations, 1.0 / rate);
    keep = keepOf(m);
    // Height, slope, bend and change of bend at the second of four samples, from the curve through all four.
    constexpr double curve[4][4] = {{0.0, 1.0, 0.0, 0.0}, {-1.0 / 3.0, -0.5, 1.0, -1.0 / 6.0}, {1.0, -2.0, 1.0, 0.0}, {-1.0, 3.0, -3.0, 1.0}};
    add = {};
    for (size_t sample = 0; sample < 4; ++sample)
        for (size_t i = 0; i < kStates; ++i)
            for (size_t part = 0; part < 4; ++part)
                add[sample][i] += m[i][kStates + part] * curve[part][sample];
    settled = settledAt1V(equations);
    reset(0.0);
}

void SmoothFilter::reset(double volts) noexcept {
    states = times(volts, settled);
    samples.fill(volts);
}

double SmoothFilter::next(double volts) noexcept {
    samples = {samples[1], samples[2], samples[3], volts};
    auto moved = step(keep, states);
    for (size_t sample = 0; sample < 4; ++sample)
        for (size_t i = 0; i < kStates; ++i)
            moved[i] += add[sample][i] * samples[sample];
    states = moved;
    return equations.outOf(states, samples[2]);
}

StepFilter::StepFilter(Coupling coupling, std::initializer_list<FollowerStage> stages) : equations(coupling, stages) {}

void StepFilter::prepare(double rate) {
    after.resize(kMoments + 2);  // one to spare, so that the very end needs no special care
    for (size_t moment = 0; moment < after.size(); ++moment) {
        const auto m = unit::after(equations, static_cast<double>(moment) / kMoments / rate);
        for (size_t i = 0; i < kStates; ++i)
            after[moment][i] = m[i][kStates];
        if (moment == kMoments)
            keep = keepOf(m);
    }
    settled = settledAt1V(equations);
    reset(0.0);
}

void StepFilter::reset(double volts) noexcept {
    held = volts;
    states = times(volts, settled);
}

double StepFilter::next() noexcept { return advance(0.0, 0.0); }

double StepFilter::next(double volts, double when) noexcept {
    const double jump = volts - held;
    const double out = advance(jump, 1.0 - when);
    held = volts;
    return out;
}

// "jump" is on top of what stood there, for the part of the sample that is "left".
double StepFilter::advance(double jump, double left) noexcept {
    const double place = std::clamp(left, 0.0, 1.0) * kMoments;
    const auto before = static_cast<size_t>(place);
    const double beyond = place - static_cast<double>(before);
    auto moved = step(keep, states);
    for (size_t i = 0; i < kStates; ++i)
        moved[i] += held * after[kMoments][i] + jump * (after[before][i] + beyond * (after[before + 1][i] - after[before][i]));
    states = moved;
    return equations.outOf(states, held + jump);
}

}  // namespace unit
