// Every expected value here comes from ngspice, unless a comment says otherwise.
#include "CircuitText.h"
#include "Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using engine::parseNetlist;
using engine::Solver;

namespace {
constexpr double kRate = 192000.0;

Solver load(std::string_view circuit) {
    Solver s(parseNetlist(circuit, circuits::kModels));
    s.prepare(kRate);
    return s;
}
}  // namespace

TEST_CASE("resting voltages, Turbo ON") {
    const auto s = load(circuits::kOverdriveTurboOn);
    CHECK(s.nodeVoltage("o1") == Approx(2.610).margin(0.005));
    CHECK(s.nodeVoltage("o2") == Approx(2.610).margin(0.005));
    CHECK(s.nodeVoltage("d28") == Approx(4.940).margin(0.005));
    CHECK(s.nodeVoltage("s1") == Approx(3.045).margin(0.005));
}

TEST_CASE("resting voltages, Turbo OFF") {
    const auto s = load(circuits::kOverdriveTurboOff);
    CHECK(s.nodeVoltage("o3") == Approx(-0.024).margin(0.005));
    CHECK(s.nodeVoltage("d29") == Approx(14.305).margin(0.01));
    CHECK(s.nodeVoltage("s3") == Approx(0.440).margin(0.005));
}

// Not from ngspice. A music program can start the circuit with DRIVE anywhere, and move DRIVE while it sleeps.
TEST_CASE("finds its resting state at every DRIVE setting") {
    for (const auto& [circuit, node] : {std::pair{circuits::kOverdriveTurboOn, "o1"}, std::pair{circuits::kOverdriveTurboOff, "o3"}}) {
        Solver moved(parseNetlist(circuit, circuits::kModels));
        moved.prepare(kRate);
        const int drive = moved.param("drive_ohms");
        double last = 0.0;
        for (int i = 0; i <= 350; ++i) {
            const double ohms = std::pow(10.0, 3.5 + 0.01 * i);
            CAPTURE(node, ohms);
            Solver s(parseNetlist(circuit, circuits::kModels));
            s.setParam(drive, ohms);
            REQUIRE_NOTHROW(s.prepare(kRate));
            const double rest = s.nodeVoltage(node);
            if (i > 0)
                CHECK(rest == Approx(last).margin(0.05));  // no sudden jump to a different state
            last = rest;
            // The same from the far end of DRIVE, without preparing again.
            moved.setParam(drive, i % 2 == 0 ? 3162.0 : 1e7);
            moved.reset();
            moved.setParam(drive, ohms);
            moved.reset();
            CHECK(moved.nodeVoltage(node) == Approx(rest).margin(0.001));
        }
        CHECK(moved.stats().unsolved == 0);
    }
}

TEST_CASE("quiet gain, Turbo ON") {
    auto s = load(circuits::kOverdriveTurboOn);
    CHECK(gainDb(s, kRate, 100, 1e-4) == Approx(19.49).margin(0.2));
    CHECK(gainDb(s, kRate, 1000, 1e-4) == Approx(41.48).margin(0.2));
    CHECK(gainDb(s, kRate, 5000, 1e-4) == Approx(28.79).margin(0.2));
}

TEST_CASE("quiet gain, Turbo OFF") {
    auto s = load(circuits::kOverdriveTurboOff);
    CHECK(gainDb(s, kRate, 100, 1e-4) == Approx(24.22).margin(0.2));
    CHECK(gainDb(s, kRate, 1000, 1e-4) == Approx(36.45).margin(0.2));
    CHECK(gainDb(s, kRate, 5000, 1e-4) == Approx(23.98).margin(0.2));
}

TEST_CASE("tone chip, middle and full") {
    auto s = load(circuits::kOverdriveTone);
    CHECK(gainDb(s, kRate, 100, 1e-3) == Approx(-0.12).margin(0.1));
    CHECK(gainDb(s, kRate, 1000, 1e-3) == Approx(-1.35).margin(0.1));
    CHECK(gainDb(s, kRate, 5000, 1e-3) == Approx(-2.84).margin(0.1));

    s.setParam(s.param("treble"), 0.782);
    s.setParam(s.param("sum"), 0.940);
    CHECK(gainDb(s, kRate, 100, 1e-3) == Approx(0.03).margin(0.1));
    CHECK(gainDb(s, kRate, 1000, 1e-3) == Approx(4.58).margin(0.1));
    CHECK(gainDb(s, kRate, 5000, 1e-3) == Approx(6.73).margin(0.1));
}

// Worked out by hand: half the input current comes out, and no more than 315 uA gets in.
TEST_CASE("tone chip overloads") {
    auto s = load("R1 in a 1k\nX1 a out amp gain=0.5 most=315u\nR2 out 0 1k\n");
    CHECK(s.process(0.1) == Approx(0.5 * 0.1 / 1.05).epsilon(1e-6));
    CHECK(s.process(1.0) == Approx(0.5 * 0.315).epsilon(1e-6));
    CHECK(s.process(-1.0) == Approx(-0.5 * 0.315).epsilon(1e-6));
}

// The voltages are from NEC's curve for the RD4.7ES, data sheet D13935EJ6V0DS00, figure 1.
TEST_CASE("zener curve") {
    struct Point { const char* resistor; double volts; };
    // Each resistor drops 3 V at 10 uA, 100 uA and 1 mA.
    for (const auto& p : {Point{"300k", 2.59}, Point{"30k", 3.44}, Point{"3k", 4.29}}) {
        auto s = load(std::string("R1 in out ") + p.resistor + "\nD1 0 out RD47F\nD2 out 0 RD47R\n");
        CHECK(s.process(p.volts + 3.0) == Approx(p.volts).margin(0.03));
    }
    // Forward, it is an ordinary diode: 1 mA at about 0.65 V.
    auto s = load("R1 in out 3k\nD1 out 0 RD47F\nD2 0 out RD47R\n");
    CHECK(s.process(3.65) == Approx(0.655).margin(0.01));
    CHECK(std::abs(s.process(0.0)) < 1e-9);  // and it makes no current by itself
}

// INPUT LEVEL can send either circuit more than 30 V. The output transistor of the Turbo OFF circuit then swings from
// one supply to the other within a sample.
TEST_CASE("never gives up on hard playing") {
    for (const auto circuit : {circuits::kOverdriveTurboOn, circuits::kOverdriveTurboOff})
        for (const double hz : {110.0, 1000.0, 5000.0})
            for (const double peak : {10.0, 24.0, 55.0}) {
                CAPTURE(circuit == circuits::kOverdriveTurboOn, hz, peak);
                auto s = load(circuit);
                double largest = 0.0;
                bool finite = true;
                for (int i = 0; i < static_cast<int>(kRate) / 4; ++i) {
                    const double y = s.process(peak * std::sin(2.0 * std::numbers::pi * hz * i / kRate));
                    finite = finite && std::isfinite(y);
                    largest = std::max(largest, std::abs(y));
                }
                CHECK(finite);
                CHECK(largest < 20.0);
                CHECK(largest > 0.1);
                CHECK(s.stats().unsolved == 0);
                // Giving up costs 60 tries. A sample may need many, but a run of them must stay affordable.
                CHECK(static_cast<double>(s.stats().passes) / static_cast<double>(s.stats().samples) < 15.0);
            }
}

// The expected values come from the same circuit solved in steps eight times finer.
TEST_CASE("very loud notes are as loud as they should be") {
    const auto level = [](double rate, double hz, double peak) {
        Solver s(parseNetlist(circuits::kOverdriveTurboOff, circuits::kModels));
        s.prepare(rate);
        std::vector<double> out;
        for (int i = 0; i < static_cast<int>(rate * 0.06); ++i) {
            const double y = s.process(peak * std::sin(2.0 * std::numbers::pi * hz * i / rate));
            if (i >= static_cast<int>(rate * 0.03))
                out.push_back(y);
        }
        return toDb(rms(out));
    };
    for (const auto& [hz, peak] : {std::pair{1000.0, 30.0}, std::pair{2000.0, 24.0}, std::pair{5000.0, 12.0}}) {
        CAPTURE(hz, peak);
        CHECK(level(kRate, hz, peak) == Approx(level(8.0 * kRate, hz, peak)).margin(0.3));
    }
}

// Not from ngspice. An invalid sample must be reported, never counted as a solution.
TEST_CASE("an invalid sample counts as unsolved and reset recovers") {
    auto s = load(circuits::kOverdriveTurboOn);
    s.process(std::nan(""));
    CHECK(s.stats().unsolved == 1);
    s.reset();
    CHECK(gainDb(s, kRate, 1000, 1e-4) == Approx(41.48).margin(0.2));
    CHECK(s.stats().unsolved == 1);
}

// Not from ngspice. One bad voltage used to be hidden by a good one further down the list.
TEST_CASE("an invalid voltage is reported wherever it is in the circuit") {
    auto s = load("VP p 0 5\nR1 in a 1k\nD1 a 0 RD47F\nR2 p out 1k\nD2 out 0 RD47F\n");
    s.process(0.1);
    s.process(std::nan(""));
    CHECK(s.stats().unsolved == 1);
    s.reset();
    s.process(0.1);
    CHECK(s.nodeVoltage("a") == Approx(0.1).margin(0.001));
    CHECK(s.stats().unsolved == 1);
}
