// The code that the build writes for each circuit must do what following the solver's lists does.
#include "CircuitText.h"
#include "engine/CircuitCode.h"
#include "engine/Solver.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

using engine::parseNetlist;
using engine::Solver;

TEST_CASE("every circuit has code of its own at every sample rate") {
    for (const auto& circuit : circuits::kAll) {
        Solver s(parseNetlist(circuit.text, circuits::kModels), engine::allCircuitCode());
        for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0})
            for (const int times : {1, 2, 4}) {
                CAPTURE(circuit.name, rate, times);
                s.prepare(rate * times);
                CHECK(s.hasOwnCode());
            }
    }
}

TEST_CASE("a circuit that has no code of its own still works") {
    Solver s(parseNetlist("R1 in out 1k\nR2 out 0 3k\nC1 out 0 1n\nD1 0 out RD47F\nD2 0 out RD47F\nD3 0 out RD47F\n", circuits::kModels), engine::allCircuitCode());
    s.prepare(48000.0);
    CHECK_FALSE(s.hasOwnCode());
    double out = 0.0;
    for (int i = 0; i < 1000; ++i)
        out = s.process(1.0);
    CHECK(std::abs(out - 0.75) < 1e-9);
}

TEST_CASE("code of its own gives the same voltages as the lists") {
    // "swing": how many times higher and lower every setting goes. 64 is far beyond the rack, to reach every chip's limit.
    struct Playing { double peak, swing; };
    for (const auto& circuit : circuits::kAll)
        for (const auto& [peak, swing] : {Playing{0.05, 2.0}, Playing{2.0, 2.0}, Playing{40.0, 2.0}, Playing{40.0, 64.0}}) {
            CAPTURE(circuit.name, peak, swing);
            const auto netlist = parseNetlist(circuit.text, circuits::kModels);
            Solver lists(netlist), code(netlist, engine::allCircuitCode());
            lists.prepare(96000.0);
            code.prepare(96000.0);
            double worst = 0.0, squares = 0.0;
            int compared = 0;
            const auto compare = [&](double a, double b) {
                worst = std::max(worst, std::abs(a - b));
                squares += (a - b) * (a - b);
                ++compared;
            };
            for (int i = 0; i < 12000; ++i) {
                if (i % 32 == 0)
                    for (size_t p = 0; p < netlist.params.size(); ++p) {
                        const double phase = 0.0009 * i * (1.0 + 0.3 * static_cast<double>(p));
                        const double value = netlist.params[p].value * std::pow(swing, std::sin(phase));
                        lists.setParam(static_cast<int>(p), value);
                        code.setParam(static_cast<int>(p), value);
                    }
                // Two notes that swell and fade.
                const double volts = peak * std::sin(0.0005 * i) * (0.7 * std::sin(0.0072 * i) + 0.3 * std::sin(0.0911 * i));
                compare(code.process(volts), lists.process(volts));
                if (i % 5 == 0)
                    for (int node = 0; node < static_cast<int>(netlist.nodes.size()); ++node)
                        compare(code.nodeVoltage(node), lists.nodeVoltage(node));
            }
            // A processor may round the two differently, and then one sample here or there takes a pass more or less.
            CHECK(worst < 2e-5);
            CHECK(std::sqrt(squares / compared) < 1e-7);
            CHECK(code.stats().unsolved == lists.stats().unsolved);
            if (swing <= 2.0)
                CHECK(code.stats().unsolved == 0);
            // A step that is wrong but close would only show as more passes.
            CHECK(static_cast<double>(code.stats().passes) <= 1.001 * static_cast<double>(lists.stats().passes));
        }
}

// The solver starts every sample from the ones before, so one that goes wrong must not spoil what follows.
TEST_CASE("code of its own recovers from an invalid sample") {
    for (const auto& circuit : circuits::kAll) {
        CAPTURE(circuit.name);
        Solver s(parseNetlist(circuit.text, circuits::kModels), engine::allCircuitCode());
        s.prepare(96000.0);
        s.process(0.1);
        s.process(std::nan(""));
        s.reset();
        CHECK(std::isfinite(s.process(0.1)));
    }
}
