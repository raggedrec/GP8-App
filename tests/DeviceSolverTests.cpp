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

// Worked out by hand: 10K in and 100K back is a gain of 10, and the op-amp cannot go past 13.5 V.
TEST_CASE("an op-amp stops at its supply and comes back") {
    auto s = load("R1 in n 10k\nR2 n out 100k\nX1 0 n out opamp\n");
    CHECK(s.process(1.0) == Approx(-10.0).margin(0.002));
    CHECK(s.process(3.0) == Approx(-13.5));
    CHECK(s.nodeVoltage("n") == Approx(1.5).margin(0.001));  // no longer held at 0 V
    CHECK(s.process(1.0) == Approx(-10.0).margin(0.002));
    CHECK(s.process(-3.0) == Approx(13.5));
    CHECK(s.process(0.0) == Approx(0.0).margin(1e-6));
}

// Worked out by hand: the input amp has a gain of 5.545, so it clips above 2.43 V.
TEST_CASE("the input amp distorts by itself when the guitar is far too loud") {
    const auto peakFor = [](double volts) {
        auto s = load(circuits::kInputAmp);
        double most = 0.0;
        for (int i = 0; i < 19200; ++i) {
            const double y = s.process(volts * std::sin(2.0 * std::numbers::pi * 1000.0 * i / kRate));
            if (i > 9600)
                most = std::max(most, std::abs(y));
        }
        CHECK(s.stats().unsolved == 0);
        return most;
    };
    CHECK(peakFor(2.0) == Approx(11.1).margin(0.2));
    CHECK(peakFor(4.0) == Approx(13.5).margin(0.01));
}

// An op-amp whose output goes into the input of the next, both far past the supply, with a capacitor across the first.
TEST_CASE("op-amps in a row clip without upsetting the solver") {
    auto s = load("R1 in a 1k\nR2 a b 100k\nC2 a b 100p\nX1 0 a b opamp\nR3 b c 1k\nR4 c out 100k\nX2 0 c out opamp\n");
    double most = 0.0;
    for (int i = 0; i < 19200; ++i)
        most = std::max(most, std::abs(s.process(5.0 * std::sin(2.0 * std::numbers::pi * 3000.0 * i / kRate))));
    CHECK(most == Approx(13.5));
    CHECK(s.stats().unsolved == 0);
    s.reset();
    CHECK(s.process(0.0) == Approx(0.0).margin(1e-6));
}

// Worked out by hand: a gain of -2.5 sends 250 uA the other way for 100 uA in, and no more than "most" gets in.
TEST_CASE("gain chip that inverts, with a limit that can change") {
    auto s = load(".param g=1 top=200u\nR1 in a 9.95k\nX1 a out amp gain={g} most={top}\nR2 out 0 1k\n");
    s.setParam(s.param("g"), -2.5);
    CHECK(s.process(1.0) == Approx(-0.25).epsilon(1e-6));
    CHECK(s.process(-1.0) == Approx(0.25).epsilon(1e-6));
    CHECK(s.process(10.0) == Approx(-0.5).epsilon(1e-6));
    s.setParam(s.param("top"), 50e-6);
    CHECK(s.process(1.0) == Approx(-0.125).epsilon(1e-6));
}

// Worked out by hand from I = gm x 51.7 mV x tanh(V / 51.7 mV).
TEST_CASE("phaser cell") {
    auto s = load(".param gm=1m\nR1 in a 100k\nX1 a out ota gm={gm}\nR2 out 0 1k\n");
    for (const double volts : {0.01, 0.0517, 0.2, -0.2})
        CHECK(s.process(volts) == Approx(0.0517 * std::tanh(volts / 0.0517)).epsilon(1e-3));  // draws no current
    s.setParam(s.param("gm"), 3e-3);
    CHECK(s.process(0.0517) == Approx(3.0 * 0.0517 * std::tanh(1.0)).epsilon(1e-3));
    CHECK(s.process(0.0) == Approx(0.0).margin(1e-9));
    CHECK(s.stats().unsolved == 0);
}

// Worked out by hand: 1 mA at V(be) = 25.85 mV x ln(1e-3 / 1e-14), and 1/300 of it into the base.
TEST_CASE("NPN transistor") {
    auto s = load("VC c 0 5\nR1 in b 100k\nQ1 c b e C2458\nR2 e 0 1\nR3 b out 1\n");
    const double base = 0.02585 * std::log(1e-3 / 1e-14);
    s.process(base + 1e-3 / 300.0 * 100e3 + 1.0033e-3);
    CHECK(s.nodeVoltage("e") == Approx(1.0033e-3).epsilon(0.005));  // 1 ohm, so volts are amps
    CHECK(s.nodeVoltage("b") == Approx(base + 1.0033e-3).epsilon(0.005));
    s.process(-2.0);
    CHECK(s.nodeVoltage("e") == Approx(0.0).margin(1e-6));  // off
}

TEST_CASE("a supply can change while running") {
    auto s = load(".param volts=5\nV1 top 0 {volts}\nR1 top out 1k\nR2 out 0 1k\nR3 out in 1meg\n");
    CHECK(s.process(0.0) == Approx(2.4988).margin(1e-3));
    s.setParam(s.param("volts"), 3.0);
    CHECK(s.process(0.0) == Approx(1.4993).margin(1e-3));
    CHECK(s.nodeVoltage("top") == Approx(3.0));
    s.reset();
    CHECK(s.process(0.0) == Approx(1.4993).margin(1e-3));
    // The same where a diode is connected straight to it, and with a capacitor that has to settle.
    auto d = load(".param volts=5\nV1 top 0 {volts}\nD1 top a RD47F\nR1 a 0 1k\nR2 a out 1k\nC1 out 0 1u\nR3 out in 1meg\n");
    const double high = d.nodeVoltage("out");
    d.setParam(d.param("volts"), 3.0);
    d.reset();
    CHECK(high - d.process(0.0) == Approx(2.0).margin(0.03));
    CHECK(d.stats().unsolved == 0);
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

// Not from ngspice. Every pass costs time, and one is enough as long as the voltages move smoothly.
TEST_CASE("a smooth note takes hardly more than one pass per sample") {
    const auto passes = [](std::string_view circuit, double rate, double peak) {
        Solver s(parseNetlist(circuit, circuits::kModels));
        s.prepare(rate);
        for (int i = 0; i < static_cast<int>(rate / 10); ++i)
            s.process(peak * std::sin(2.0 * std::numbers::pi * 880.0 * i / rate));
        CHECK(s.stats().unsolved == 0);
        return static_cast<double>(s.stats().passes) / static_cast<double>(s.stats().samples);
    };
    CHECK(passes(circuits::kPhaser, 192000, 3.0) < 1.1);
    CHECK(passes(circuits::kCompressor, 96000, 3.0) < 1.1);
    CHECK(passes(circuits::kOverdriveTurboOn, 192000, 0.3) < 1.6);  // this one is clipping hard
    // An op-amp that stays at its limit costs nothing extra either.
    CHECK(passes("R1 in a 1k\nR2 a out 10k\nX1 0 a out opamp\n", 192000, 5.0) < 1.1);
    CHECK(passes(circuits::kDistortion, 192000, 1.0) < 1.3);
}

// Not from ngspice. In a circuit without capacitors, going over the same sample again only makes the answer better.
TEST_CASE("the first answer is as good as one that is worked on for longer") {
    for (const std::string_view circuit : {
             "R1 in out 10k\nD1 out 0 RD47F\nD2 0 out RD47F\n",
             "VP p 0 15\nR1 in g 100k\nR2 g 0 1meg\nJ1 out g s K184\nR3 p out 10k\nR4 s 0 1k\n",
             "VP p 0 15\nR1 in b 47k\nR2 p b 100k\nQ1 0 b out A1335\nR3 p out 10k\n",
             "R1 in a 1k\nX1 a out ota gm=0.001\nR2 out 0 10k\n",
             "R1 in a 10k\nX1 a out amp gain=1 most=100u\nR2 out 0 10k\n",
             "R1 in a 1k\nR2 a out 10k\nX1 0 a out opamp\n"}) {
        CAPTURE(circuit);
        auto once = load(circuit), often = load(circuit);
        double worst = 0.0;
        for (int i = 0; i < 4000; ++i) {
            // A note that grows from nothing to 12 V, and gets faster until it jumps a third of the way each sample.
            const double volts = 0.003 * i * std::sin(0.00025 * i * i);
            const double quick = once.process(volts);
            for (int again = 0; again < 11; ++again)
                often.process(volts);
            worst = std::max(worst, std::abs(quick - often.process(volts)));
        }
        CHECK(worst < 20e-6);
        CHECK(once.stats().unsolved == 0);
    }
}
