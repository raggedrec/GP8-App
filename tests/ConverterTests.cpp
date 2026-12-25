// The parts next to the two digital chips: steep filters, 12-bit converters and the noise reduction.
#include "Signals.h"
#include "unit/Converter.h"
#include "unit/Effect.h"
#include "unit/ExactFilter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>
#include <string_view>

using Catch::Approx;
using unit::SmoothFilter;
using unit::StepFilter;

namespace {
SmoothFilter inputFilter() { return SmoothFilter{{2.2e-9, 1.2e-9}, {3.3e-9, 220e-12}, {8.2e-9, 100e-12}}; }
StepFilter outputFilter() { return StepFilter({1e-6, 330e3}, {{1.8e-9, 1e-9}, {4.7e-9, 150e-12}}); }

// Gain for a sine of 1 V. "next" takes one sample and gives one. Whole cycles in 0.1 s, so hz must be a multiple of 10.
template <typename Next>
double gainOf(Next&& next, double rate, double hz) {
    std::vector<double> out;
    const auto settle = static_cast<int>(0.1 * rate);
    for (int i = 0; i < 2 * settle; ++i) {
        const double y = next(std::sin(2.0 * std::numbers::pi * std::fmod(hz * i / rate, 1.0)));
        if (i >= settle)
            out.push_back(y);
    }
    return toDb(amplitudeAt(out, rate, hz));
}

unit::Circuit toolCircuit(const char* name) {
    std::ifstream file(std::string(TOOLS_DIR) + "/" + name);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return unit::Circuit(text.str());
}
}  // namespace

// What ngspice finds for quiet notes in tools/converter_input.cir.
TEST_CASE("the converters' input filter is exact at 2x") {
    for (const double rate : {88200.0, 96000.0}) {
        auto filter = inputFilter();
        filter.prepare(rate);
        const auto gain = [&](double hz) { return gainOf([&](double volts) { return filter.next(volts); }, rate, hz); };
        CAPTURE(rate);
        CHECK(gain(1000) == Approx(-0.18).margin(0.05));
        CHECK(gain(10000) == Approx(1.57).margin(0.1));
        CHECK(gain(12000) == Approx(2.47).margin(0.1));
        CHECK(gain(15000) == Approx(4.96).margin(0.2));
        CHECK(gain(25000) == Approx(-18.8).margin(1.2));
    }
}

TEST_CASE("the exact input filter matches its transistors") {
    constexpr double rate = 96000.0, fast = 8 * rate;
    auto filter = inputFilter();
    filter.prepare(rate);
    auto transistors = toolCircuit("converter_input.cir");
    transistors.prepare(fast);
    for (const double hz : {40.0, 1000.0, 6000.0, 12000.0, 15000.0}) {
        CAPTURE(hz);
        const double exact = gainOf([&](double volts) { return filter.next(volts); }, rate, hz);
        const double real = gainOf([&](double volts) { return transistors.next(volts); }, fast, hz);
        CHECK(exact == Approx(real).margin(0.2));
    }
    CHECK(transistors.unsolved() == 0);
}

TEST_CASE("the exact output filters match their transistors") {
    constexpr double rate = 96000.0, fast = 8 * rate;
    for (const auto* name : {"delay_output.cir", "chorus_output.cir"}) {
        auto filter = outputFilter();
        filter.prepare(rate);
        auto transistors = toolCircuit(name);
        transistors.prepare(fast);
        for (const double hz : {40.0, 1000.0, 6000.0, 12000.0, 15000.0}) {
            CAPTURE(name, hz);
            // A new step at each sample stands still in between, which costs high notes a little.
            const double x = std::numbers::pi * hz / rate, stairs = toDb(std::sin(x) / x);
            const double exact = gainOf([&](double volts) { return filter.next(volts, 0.0); }, rate, hz) - stairs;
            const double real = gainOf([&](double volts) { return transistors.next(volts); }, fast, hz);
            CHECK(exact == Approx(real).margin(0.2));
        }
    }
}

// Again ngspice's own, for tools/delay_output.cir.
TEST_CASE("the output filter's response") {
    constexpr double rate = 96000.0;
    auto filter = outputFilter();
    filter.prepare(rate);
    const double levels[][2] = {{10000, 0.04}, {15000, -0.10}, {20000, -3.32}, {25000, -12.94}};
    for (const auto& [hz, want] : levels) {
        CAPTURE(hz);
        const double x = std::numbers::pi * hz / rate, stairs = toDb(std::sin(x) / x);
        CHECK(gainOf([&](double volts) { return filter.next(volts, 0.0); }, rate, hz) - stairs == Approx(want).margin(0.15));
    }
}

TEST_CASE("the output filter takes a step at its true moment") {
    constexpr int times = 64;
    for (const double when : {0.0, 0.3125, 0.90625}) {  // whole numbers of 64ths
        auto filter = outputFilter(), fast = outputFilter();
        filter.prepare(96000.0);
        fast.prepare(times * 96000.0);
        filter.reset(2.5);
        fast.reset(2.5);
        double worst = 0.0;
        for (int i = 0; i < 200; ++i) {
            const double found = i == 3 ? filter.next(3.5, when) : filter.next();
            double want = 0.0;
            for (int j = 0; j < times; ++j)
                want = i == 3 && j == static_cast<int>(when * times) ? fast.next(3.5, 0.0) : fast.next();
            worst = std::max(worst, std::abs(found - want));
        }
        CAPTURE(when);
        CHECK(worst < 1e-4);
    }
}

TEST_CASE("the exact filters start settled") {
    auto in = inputFilter();
    in.prepare(96000.0);
    in.reset(1.0);
    const double steady = in.next(1.0);
    CHECK(steady == Approx(0.98).margin(0.01));  // the bases take a little
    auto out = outputFilter();
    out.prepare(96000.0);
    out.reset(2.5);
    for (int i = 0; i < 100; ++i) {
        CHECK(std::abs(in.next(1.0) - steady) < 1e-9);
        CHECK(std::abs(out.next()) < 1e-9);  // its first capacitor keeps the steady 2.5 V out
    }
}

TEST_CASE("12 bits over 5 volts") {
    CHECK(unit::toCode(0.0) == 0);
    CHECK((unit::toCode(2.5) == 2047 || unit::toCode(2.5) == 2048));
    CHECK(unit::toCode(5.0) == 4095);
    CHECK(unit::toCode(-1.0) == 0);
    CHECK(unit::toCode(9.0) == 4095);
    double worst = 0.0;
    for (int i = 0; i <= 5000; ++i)
        worst = std::max(worst, std::abs(unit::fromCode(unit::toCode(0.001 * i)) - 0.001 * i));
    CHECK(worst < 0.00062);
}

TEST_CASE("the chip's clock keeps its own time") {
    for (const double rate : {88200.0, 96000.0, 192000.0})
        for (const double chip : {31250.0, 50000.0}) {
            CAPTURE(rate, chip);
            unit::ChipClock clock;
            clock.prepare(rate, chip);
            std::vector<double> ticks;
            for (int i = 0; i < static_cast<int>(rate); ++i)
                if (const auto when = clock.tick()) {
                    REQUIRE(*when >= 0.0);
                    REQUIRE(*when <= 1.0);
                    ticks.push_back(i + *when);
                }
            CHECK(std::abs(static_cast<double>(ticks.size()) - chip) <= 1.0);
            double worst = 0.0;
            for (size_t i = 1; i < ticks.size(); ++i)
                worst = std::max(worst, std::abs(ticks[i] - ticks[i - 1] - rate / chip));
            CHECK(worst < 1e-9);
        }
}

namespace {
// Both sides of a converter, with nothing in between: no memory, no feedback.
struct Straight {
    unit::ConverterInput in;
    unit::ConverterOutput out;
    unit::ChipClock clock;
    std::vector<int> codes;

    Straight(std::string_view stretch, double chipHz) : out(stretch) {
        in.prepare(96000.0);
        out.prepare(96000.0);
        clock.prepare(96000.0, chipHz);
        out.reset(in.restingCode());
    }
    double next(double volts) {
        const auto when = clock.tick();
        if (const auto code = in.next(volts, 0.0, when))
            codes.push_back(*code);
        return when ? out.next(codes.empty() ? in.restingCode() : codes.back(), *when) : out.next();
    }
    std::vector<double> play(double seconds, double hz, double peak) {
        std::vector<double> wave;
        for (int i = 0; i < static_cast<int>(seconds * 96000.0); ++i)
            wave.push_back(next(peak * std::sin(2.0 * std::numbers::pi * std::fmod(hz * i / 96000.0, 1.0))));
        return wave;
    }
};
}  // namespace

// ngspice makes it 3.06 dB louder at 0.01 V and 3.18 dB at the others.
TEST_CASE("squeezed and stretched, a note comes back as it was") {
    for (const auto& [stretch, chipHz] : {std::pair{circuits::kDelayStretch, 31250.0}, std::pair{circuits::kChorusStretch, 50000.0}}) {
        std::vector<double> gains;
        for (const double peak : {0.01, 0.1, 1.0, 3.0}) {
            CAPTURE(chipHz, peak);
            Straight converters(stretch, chipHz);
            converters.play(0.5, 1000, peak);
            const auto wave = converters.play(0.2, 1000, peak);
            gains.push_back(toDb(amplitudeAt(wave, 96000.0, 1000) / peak));
            // What is neither the note nor one of its overtones.
            double all = std::pow(rms(wave), 2.0), whole = 0.0;
            for (int n = 1; n <= 40; ++n)
                whole += std::pow(amplitudeAt(wave, 96000.0, 1000.0 * n), 2.0) / 2.0;
            CHECK(10.0 * std::log10((all - whole) / whole) < -40.0);
            CHECK(converters.in.unsolved() + converters.out.unsolved() == 0);
        }
        CAPTURE(gains[0], gains[1], gains[2], gains[3]);
        for (const double gain : gains)
            CHECK(gain == Approx(3.15).margin(0.15));
    }
}

// Service notes page 9: 1 kHz at +6 dBm into RETURN, which makes 12.15 V here, clips the same at both ends.
TEST_CASE("Roland: the converters clip evenly") {
    Straight converters(circuits::kDelayStretch, 31250.0);
    converters.play(1.0, 1000, 12.15);
    converters.codes.clear();
    converters.play(0.5, 1000, 12.15);
    const auto count = [&](int code) { return static_cast<double>(std::count(converters.codes.begin(), converters.codes.end(), code)); };
    REQUIRE(count(0) > 100);
    CHECK(count(4095) / count(0) == Approx(1.0).margin(0.1));
}

TEST_CASE("the converters are silent without sound") {
    Straight converters(circuits::kDelayStretch, 31250.0);
    const auto wave = converters.play(0.2, 0, 0.0);
    CHECK(rms(wave) < 1e-6);
}

TEST_CASE("a chip faster than the rack still reads inside each sample") {
    unit::ChipClock clock;
    clock.prepare(48000.0, 50000.0);
    double least = 1.0, most = 0.0;
    for (int i = 0; i < 48000; ++i)
        if (const auto when = clock.tick()) {
            least = std::min(least, *when);
            most = std::max(most, *when);
        }
    CHECK(least >= 0.0);
    CHECK(most <= 1.0);
}
