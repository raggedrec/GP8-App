#include "CircuitText.h"
#include "Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using engine::parseNetlist;
using engine::Solver;

namespace {
constexpr double kRate = 192000.0;
}

// Expected values worked out by hand from the impedances. Catches updating one capacitor before reading the other.
TEST_CASE("two capacitors that affect each other") {
    Solver s(parseNetlist("C1 in a 0.022u\nR1 a 0 100k\nR2 a out 10k\nC2 out 0 0.0068u\n", ""));
    s.prepare(kRate);
    CHECK(gainDb(s, kRate, 100, 1.0) == Approx(-3.54).margin(0.03));
    CHECK(gainDb(s, kRate, 1000, 1.0) == Approx(-2.84).margin(0.03));
    CHECK(gainDb(s, kRate, 5000, 1.0) == Approx(-7.99).margin(0.05));
}

// Expected values from ngspice.
TEST_CASE("input amp and SEND divider cancel out") {
    Solver amp(parseNetlist(circuits::kInputAmp, circuits::kModels));
    Solver send(parseNetlist(circuits::kSend, circuits::kModels));
    amp.prepare(kRate);
    send.prepare(kRate);
    CHECK(gainDb(amp, kRate, 100, 0.1) == Approx(14.77).margin(0.05));
    CHECK(gainDb(send, kRate, 100, 0.1) == Approx(-14.95).margin(0.05));
    const double ampGain = gainDb(amp, kRate, 1000, 0.1), sendGain = gainDb(send, kRate, 1000, 0.1);
    CHECK(ampGain == Approx(14.79).margin(0.05));
    CHECK(sendGain == Approx(-14.88).margin(0.05));
    CHECK(ampGain + sendGain == Approx(-0.09).margin(0.05));
}

TEST_CASE("supplies set the resting voltage and reset returns to it") {
    Solver s(parseNetlist("VP p 0 15\nR1 p out 10k\nR2 out 0 5k\nC1 in out 1u\n", ""));
    s.prepare(kRate);
    CHECK(s.nodeVoltage("out") == Approx(5.0));
    CHECK(s.process(0.0) == Approx(5.0));
    CHECK(s.process(1.0) == Approx(6.0).margin(0.01));  // the capacitor passes the step
    CHECK(s.nodeVoltage("p") == Approx(15.0));
    s.reset();
    CHECK(s.process(0.0) == Approx(5.0));
}

TEST_CASE("a setting changes a part while running") {
    Solver s(parseNetlist(".param low=1k\nR1 in out 1k\nR2 out 0 {low}\n", ""));
    s.prepare(kRate);
    CHECK(s.process(1.0) == Approx(0.5).margin(1e-6));
    s.setParam(s.param("low"), 3000.0);
    CHECK(s.process(1.0) == Approx(0.75).margin(1e-6));
    CHECK_THROWS_AS(s.param("high"), std::out_of_range);
}

TEST_CASE("refuses a circuit without an input or output") {
    CHECK_THROWS_AS(Solver(parseNetlist("R1 in a 1k\nR2 a 0 1k\n", "")), std::out_of_range);
}
