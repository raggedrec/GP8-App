// The digital delay: when its echoes come, how they fade, and what its knobs and switch do to them.
#include "UnitRig.h"
#include "unit/Delay.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <random>

using Catch::Approx;
using unit::Delay;
using unit::DelayKnobs;

namespace {
constexpr double kRate = 96000.0;

// The delay by itself, played from the return amp's output on.
struct Alone {
    Delay delay;
    unit::Circuit cut{circuits::kChorusMix};  // the chorus's mixer takes off the treble that the delay's input adds
    int position = 0;

    explicit Alone(const DelayKnobs& knobs) {
        delay.prepare(kRate, kRate / 32.0);
        delay.reset();
        delay.setKnobs(knobs, true);
        cut.prepare(kRate);
        cut.set(cut.param("wet"), 0.0);
    }
    // Returns the echo alone.
    template <typename Signal>
    std::vector<double> play(double seconds, Signal&& volts) {
        std::vector<double> echo;
        for (int left = static_cast<int>(std::lround(seconds * kRate)); left > 0; --left, ++position) {
            if (position % 32 == 0)
                delay.updateKnobs();
            delay.next(volts(position / kRate));
            echo.push_back(cut.next(delay.echoVolts()));
        }
        return echo;
    }
};

double silence(double) { return 0.0; }

// A note of "seconds" that starts and stops softly, in 2 ms.
auto burst(double seconds, double hz, double peak) {
    return [=](double t) {
        const double edge = std::min({1.0, t / 0.002, (seconds - t) / 0.002});
        return edge <= 0.0 ? 0.0 : edge * peak * std::sin(2.0 * std::numbers::pi * hz * t);
    };
}

std::vector<double> between(const std::vector<double>& wave, double from, double to) {
    return {wave.begin() + std::lround(from * kRate), wave.begin() + std::lround(to * kRate)};
}

double levelDb(const std::vector<double>& wave) { return toDb(rms(wave)); }

// What is in the wave besides a 1 kHz note, against that note.
double besidesNoteDb(const std::vector<double>& wave) {
    const double note = amplitudeAt(wave, kRate, 1000.0);
    return 10.0 * std::log10(std::max(std::pow(rms(wave), 2.0) - note * note / 2.0, 1e-20) / (note * note / 2.0));
}
}  // namespace

TEST_CASE("the echo comes after D.TIME") {
    const auto centre = [](int timeMs) {
        Alone alone({true, 100, timeMs, 0});
        // One smooth bump of 5 ms, centred at 2.5 ms, with 1 kHz in it.
        const auto echo = alone.play(0.03 + timeMs / 1000.0, [](double t) {
            const double away = t - 0.0025;
            return std::abs(away) < 0.0025 ? 0.5 * std::pow(std::cos(std::numbers::pi * away / 0.005), 2.0) *
                                                 std::cos(2.0 * std::numbers::pi * 1000.0 * away) : 0.0;
        });
        const auto loudest = std::max_element(echo.begin(), echo.end(), [](double a, double b) { return std::abs(a) < std::abs(b); });
        CHECK(std::abs(*loudest) > 0.2);
        return 1000.0 * static_cast<double>(loudest - echo.begin()) / kRate;
    };
    const double shortest = centre(0);
    CHECK(shortest == Approx(2.5 + 0.1).margin(0.1));
    for (const int timeMs : {1, 100, 300, 1000}) {
        CAPTURE(timeMs);
        CHECK(centre(timeMs) - shortest == Approx(timeMs).margin(0.1));
    }
}

// ngspice: 17.6, 9.7 and 3.6 dB for each time round.
TEST_CASE("each repeat fades as the circuit says") {
    const std::pair<double, double> wanted[] = {{50, 17.6}, {60, 9.7}, {100, 3.6}};
    for (const auto& [feedback, quieter] : wanted) {
        CAPTURE(feedback);
        Alone alone({true, 100, 500, feedback});
        const auto echo = alone.play(1.7, burst(0.1, 1000, 0.3));
        const double first = levelDb(between(echo, 0.55, 0.58)), second = levelDb(between(echo, 1.05, 1.08)),
                     third = levelDb(between(echo, 1.55, 1.58));
        CHECK(first - second == Approx(quieter).margin(1.0));
        CHECK(second - third == Approx(quieter).margin(1.0));
    }
}

TEST_CASE("Roland: at E.LEVEL 100 the echo is as loud as the guitar") {
    Alone alone({true, 100, 100, 0});
    const auto echo = alone.play(0.5, sine(1000, 0.3));
    CHECK(levelDb(between(echo, 0.3, 0.4)) - toDb(0.3 / std::numbers::sqrt2) == Approx(0.0).margin(2.0));
}

// The owner's manual: 40 Hz to 12 kHz, +0 and -3 dB.
TEST_CASE("Roland: delay response") {
    const auto level = [](double hz) {
        Alone alone({true, 100, 100, 0});
        alone.play(0.4, sine(hz, 0.3));
        return toDb(amplitudeAt(alone.play(0.1, sine(hz, 0.3)), kRate, hz));
    };
    const double middle = level(1000);
    for (const double hz : {40.0, 100.0, 300.0, 3000.0, 6000.0, 10000.0, 12000.0}) {
        CAPTURE(hz);
        CHECK(level(hz) - middle < 1.0);
        CHECK(level(hz) - middle > -3.0);
    }
}

// As in the rack, which cuts the echo off while the chip changes over.
TEST_CASE("turning D.TIME silences the echo for a moment, and never slides") {
    const auto note = sine(1000, 0.3);
    Alone alone({true, 100, 300, 0});
    alone.play(1.0, note);
    const auto before = alone.play(0.1, note);
    alone.delay.setKnobs({true, 100, 310, 0}, false);
    auto during = alone.play(0.02, note);
    alone.delay.setKnobs({true, 100, 500, 0}, false);
    const auto turned = alone.play(0.2, note);
    during.insert(during.end(), turned.begin(), turned.end());

    const double loud = levelDb(before);
    CHECK(levelDb(between(turned, 0.0, 0.03)) < loud - 60.0);  // it was silent from the first turn on
    CHECK(levelDb(between(turned, 0.06, 0.2)) == Approx(loud).margin(0.5));
    CHECK(largestStep(during) <= 1.5 * largestStep(before));
    CHECK(besidesNoteDb(before) < -40.0);
    CHECK(besidesNoteDb(between(turned, 0.06, 0.2)) < -40.0);
}

TEST_CASE("switched off, the echo stops at once") {
    const auto note = sine(1000, 0.3);
    Alone alone({true, 100, 300, 50});
    alone.play(1.0, note);
    const double loud = levelDb(alone.play(0.1, note));
    alone.delay.setKnobs({false, 100, 300, 50}, false);
    const auto echo = alone.play(0.5, silence);
    CHECK(levelDb(between(echo, 0.011, 0.5)) < loud - 100.0);
    CHECK_FALSE(alone.delay.silent());  // the chip goes on recording
}

TEST_CASE("nothing old comes back out of the delay") {
    const auto note = sine(1000, 0.3);
    for (const bool powerOff : {false, true}) {
        CAPTURE(powerOff);
        Alone alone({true, 100, 1000, 100});
        alone.play(2.0, note);
        if (powerOff) {
            alone.delay.reset();
            alone.cut.sleep();
            alone.delay.setKnobs({true, 100, 1000, 100}, true);
        } else {
            alone.delay.setKnobs({false, 100, 1000, 100}, false);
            alone.play(2.0, silence);
            CHECK(alone.delay.silent());
            alone.delay.setKnobs({true, 100, 1000, 100}, false);
        }
        CHECK(levelDb(alone.play(2.2, silence)) < -90.0);
    }
}

TEST_CASE("the delay sleeps once its memory is silent") {
    Alone alone({true, 100, 1000, 100});
    alone.play(1.0, sine(1000, 0.3));
    alone.delay.setKnobs({false, 100, 1000, 100}, false);
    alone.play(1.0, silence);
    CHECK_FALSE(alone.delay.silent());
    alone.play(0.1, silence);
    CHECK(alone.delay.silent());
}

TEST_CASE("the direct sound passes the delay untouched") {
    for (const double hz : {40.0, 1000.0, 5000.0, 15000.0}) {
        CAPTURE(hz);
        Rig off(only(DelayKnobs{false, 100, 300, 100})), on(only(DelayKnobs{true, 0, 300, 0}));
        off.play(0.2, sine(hz, 0.1));
        on.play(0.2, sine(hz, 0.1));
        CHECK(toDb(rms(on.play(0.1, sine(hz, 0.1))) / rms(off.play(0.1, sine(hz, 0.1)))) == Approx(0.0).margin(0.05));
    }
}

TEST_CASE("no click: DIGITAL DELAY") {
    const DelayKnobs usual{true, 59, 300, 42};
    const std::pair<DelayKnobs, DelayKnobs> moves[] = {
        {{false, 59, 300, 42}, usual}, {{true, 0, 300, 42}, {true, 100, 300, 42}}, {usual, {true, 59, 100, 42}},
        {{true, 59, 300, 0}, {true, 59, 300, 100}}};
    for (const auto& [a, b] : moves) {
        CAPTURE(b.on, b.level, b.timeMs, b.feedback);
        checkNoClick(only(a), only(b));
        checkNoClick(only(b), only(a));
    }
}

TEST_CASE("the delay is silent when nothing is played") {
    Rig rig(only(DelayKnobs{true, 100, 300, 100}));
    CHECK(toDb(rms(rig.play(1.0, silence))) < -90.0);
}

TEST_CASE("DIGITAL DELAY sounds the same at any sample rate") {
    const auto level = [](double rate, double hz) {  // of the first echo, after the note has stopped
        Rig rig(only(DelayKnobs{true, 100, 300, 50}), rate);
        rig.play(0.4, burst(0.29, hz, 0.05));
        return toDb(amplitudeAt(rig.play(0.1, burst(0.29, hz, 0.05)), rate, hz));
    };
    for (const double hz : {200.0, 1000.0, 5000.0}) {
        const double usual = level(48000.0, hz);
        for (const double rate : {8000.0, 11025.0, 16000.0, 24000.0, 32000.0, 44100.0, 88200.0, 96000.0, 192000.0}) {
            if (hz > rate / 4.0)
                continue;
            CAPTURE(hz, rate);
            CHECK(level(rate, hz) == Approx(usual).margin(0.5));
        }
    }
}

TEST_CASE("the echo comes after D.TIME at any sample rate") {
    for (const double rate : {8000.0, 11025.0, 16000.0, 22050.0, 24000.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        Rig rig(only(DelayKnobs{true, 100, 300, 0}), rate);
        const auto out = rig.play(0.35, [](double t) {  // one smooth bump of 5 ms
            return t < 0.005 ? 0.1 * std::pow(std::sin(std::numbers::pi * t / 0.005), 2.0) * std::cos(2000.0 * std::numbers::pi * (t - 0.0025))
                             : 0.0;
        });
        const auto loudest = [&](double from, double to) {
            const auto first = out.begin() + std::lround(from * rate), last = out.begin() + std::lround(to * rate);
            const auto top = std::max_element(first, last, [](double a, double b) { return std::abs(a) < std::abs(b); });
            CHECK(std::abs(*top) > 0.05);
            return 1000.0 * static_cast<double>(top - out.begin()) / rate;
        };
        CHECK(loudest(0.2, 0.35) - loudest(0.0, 0.1) == Approx(300.1).margin(0.1 + 500.0 / rate));
    }
}

TEST_CASE("DIGITAL DELAY is solved with every knob anywhere") {
    const auto chord = strummedChord(1.0, 48000.0);
    std::minstd_rand random(1);
    const auto anywhere = [&random](int most) { return static_cast<int>(random() % static_cast<unsigned>(most + 1)); };
    Rig rig(only(DelayKnobs{true, 100, 20, 100}));
    for (int i = 0; i < 200; ++i) {
        const double gain = std::array{0.1, 1.0, 4.0, 15.8}[static_cast<size_t>(i / 5 % 4)];
        rig.rack.setKnobs(only(DelayKnobs{random() % 4 != 0, static_cast<double>(anywhere(100)), anywhere(i % 2 ? 40 : 1000),
                                          static_cast<double>(anywhere(100))}));
        const auto out = rig.play(
            0.02, [&](double t) { return gain * chord[static_cast<size_t>(std::lround(t * 48000.0)) % chord.size()]; });
        REQUIRE(allFinite(out));
        REQUIRE(rig.rack.unsolvedSamples() == 0);
    }
}
