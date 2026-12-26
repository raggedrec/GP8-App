// The digital chorus: how its two sides move, how loud and even it is, and what its knobs and switch do.
#include "UnitRig.h"
#include "unit/Chorus.h"
#include "unit/UnitSettings.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <complex>
#include <random>

using Catch::Approx;
using unit::Chorus;
using unit::ChorusKnobs;
using unit::DelayKnobs;

namespace {
constexpr double kRate = 96000.0;

// One way through the chip, as loud as it goes, standing still.
ChorusKnobs still(double level = 100, double feedback = 0) { return {true, 0, 0, level, 50, feedback}; }

// The chorus by itself, played from the return amp's output on. The delay's input amp adds treble before it, and its own
// mixers take that off again. What was in the chip is mixed alone here, without the direct sound.
struct Alone {
    unit::Circuit boost{circuits::kDelayBoost}, left{circuits::kChorusMix}, right{circuits::kChorusMix};
    Chorus chorus;
    int leftWet, rightWet, position = 0;

    struct Sides {
        std::vector<double> left, right;
    };

    explicit Alone(const ChorusKnobs& knobs, double trimOhms = unit::kChorusFeedbackTrimOhms)
        : chorus(trimOhms), leftWet(left.param("wet")), rightWet(right.param("wet")) {
        for (auto* circuit : {&boost, &left, &right})
            circuit->prepare(kRate);
        chorus.prepare(kRate, kRate / 32.0);
        chorus.reset();
        chorus.restartSweep();
        chorus.setKnobs(knobs, true);
    }
    template <typename Signal>
    Sides play(double seconds, Signal&& volts) {
        Sides out;
        for (int samples = static_cast<int>(std::lround(seconds * kRate)); samples > 0; --samples, ++position) {
            if (position % 32 == 0)
                chorus.updateKnobs();
            chorus.next(boost.next(volts(position / kRate)));
            const auto wet = chorus.wetVolts();
            left.set(leftWet, wet.left);
            right.set(rightWet, wet.right);
            out.left.push_back(left.next(0.0));
            out.right.push_back(right.next(0.0));
        }
        return out;
    }
};

double silence(double) { return 0.0; }
double levelDb(const std::vector<double>& wave) { return toDb(rms(wave)); }

// How much later than a 1 kHz note the wave is, in milliseconds, once for every millisecond of it. Where it starts
// counting is arbitrary.
std::vector<double> lateness(const std::vector<double>& wave) {
    constexpr size_t cycle = 96;
    std::vector<double> out;
    double before = 0.0, turns = 0.0;
    for (size_t start = 0; start + cycle <= wave.size(); start += cycle) {
        std::complex<double> sum;
        for (size_t i = 0; i < cycle; ++i)
            sum += wave[start + i] * std::polar(1.0, -2.0 * std::numbers::pi * static_cast<double>(i) / cycle);
        const double angle = std::arg(sum) / (2.0 * std::numbers::pi);
        if (start > 0)
            turns += std::round(before - angle);
        before = angle;
        out.push_back(-(angle + turns));
    }
    return out;
}

// The milliseconds at which a slow triangle turns round, up or down.
std::vector<double> turnsOf(const std::vector<double>& triangle, size_t apart) {
    std::vector<double> out;
    for (size_t i = apart; i + apart < triangle.size(); ++i) {
        const auto [low, high] = std::minmax_element(triangle.begin() + static_cast<long>(i - apart),
                                                     triangle.begin() + static_cast<long>(i + apart) + 1);
        const bool turns = triangle[i] == *low || triangle[i] == *high;
        if (turns && (out.empty() || static_cast<double>(i) - out.back() > static_cast<double>(apart)))
            out.push_back(static_cast<double>(i));
    }
    return out;
}
}  // namespace

// The owner's manual: 40 Hz to 15 kHz, +0 and -3 dB.
TEST_CASE("Roland: chorus response") {
    const auto level = [](double hz) {
        Alone alone(still());
        alone.play(0.3, sine(hz, 0.3));
        return toDb(amplitudeAt(alone.play(0.1, sine(hz, 0.3)).left, kRate, hz));
    };
    const double middle = level(1000);
    for (const double hz : {40.0, 100.0, 300.0, 3000.0, 6000.0, 10000.0, 15000.0}) {
        CAPTURE(hz);
        CHECK(level(hz) - middle < 1.0);
        CHECK(level(hz) - middle > -3.0);
    }
}

TEST_CASE("Roland: at E.LEVEL 70 the chorus is as loud as the guitar") {
    Alone alone(still(70));
    alone.play(0.3, sine(1000, 0.3));
    const auto wet = alone.play(0.1, sine(1000, 0.3));
    CHECK(levelDb(wet.left) - toDb(0.3 / std::numbers::sqrt2) == Approx(0.0).margin(2.0));
    CHECK(levelDb(wet.right) - toDb(0.3 / std::numbers::sqrt2) == Approx(0.0).margin(2.0));
}

// Service notes page 9: at F.BACK 100, trimmer VR10 is turned up until it howls, and then back until it just does not.
TEST_CASE("Roland: F.BACK 100 is just at the edge") {
    const auto chord = strummedChord(0.5, kRate);
    const auto levels = [&chord](double trimOhms) {
        Alone alone({true, 100, 0, 100, 50, 100}, trimOhms);
        alone.play(0.5, [&](double t) { return chord[std::min(static_cast<size_t>(std::lround(t * kRate)), chord.size() - 1)]; });
        alone.play(0.1, silence);
        const double soon = levelDb(alone.play(0.1, silence).left);
        alone.play(0.8, silence);
        const double second = levelDb(alone.play(0.1, silence).left);
        alone.play(3.9, silence);
        return std::array{soon, second, levelDb(alone.play(0.1, silence).left)};
    };
    const auto set = levels(unit::kChorusFeedbackTrimOhms);
    CAPTURE(set[0], set[1], set[2]);
    CHECK(set[1] > set[0] - 30.0);  // it rings on for a second
    CHECK(set[2] < set[1] - 20.0);  // and dies away
    const auto beyond = levels(8.5e3);
    CAPTURE(beyond[0], beyond[1], beyond[2]);
    CHECK(beyond[2] > beyond[1] - 3.0);  // it howls
}

TEST_CASE("the two sides of the chorus move against each other") {
    Alone alone({true, 60, 100, 100, 50, 0});
    alone.play(0.3, sine(1000, 0.3));
    const auto wet = alone.play(2.0, sine(1000, 0.3));
    const auto left = lateness(wet.left), right = lateness(wet.right);
    const auto [least, most] = std::minmax_element(left.begin(), left.end());
    CHECK(*most - *least == Approx(5.0).margin(0.1));  // DEPTH 100
    double apart = 0.0;
    for (size_t i = 0; i < left.size(); ++i)
        apart = std::max(apart, std::abs(left[i] + right[i] - left[0] - right[0]));
    CHECK(apart < 0.02);
}

TEST_CASE("RATE runs from 0.1 to 14 Hz") {
    for (const auto& [rate, hz] : {std::pair{0.0, 0.1}, std::pair{38.0, 0.654}, std::pair{78.0, 4.72}, std::pair{100.0, 14.0}}) {
        CAPTURE(rate);
        CHECK(unit::chorusHz(rate) == Approx(hz).epsilon(0.01));
        Alone alone({true, rate, 100, 100, 0, 0});
        alone.play(0.1, sine(1000, 0.3));
        const auto wet = alone.play(std::clamp(5.0 / hz, 1.0, 13.0), sine(1000, 0.3));
        const auto turns = turnsOf(lateness(wet.left), static_cast<size_t>(200.0 / hz));
        REQUIRE(turns.size() >= 2);
        const double half = (turns.back() - turns.front()) / static_cast<double>(turns.size() - 1);
        CHECK(500.0 / half == Approx(hz).epsilon(0.01));
    }
}

TEST_CASE("PRE DELAY runs from 0.5 to 35 ms") {
    const auto arrives = [](double preDelay) {
        Alone alone({true, 0, 0, 100, preDelay, 0});
        const auto wet = alone.play(0.06, [](double t) {  // one smooth bump, 0.5 ms long, centred at 0.25 ms
            return t < 0.0005 ? 0.5 * std::pow(std::sin(std::numbers::pi * t / 0.0005), 2.0) : 0.0;
        });
        const auto loudest = std::max_element(wet.left.begin(), wet.left.end(), [](double a, double b) { return std::abs(a) < std::abs(b); });
        return 1000.0 * static_cast<double>(loudest - wet.left.begin()) / kRate;
    };
    const double shortest = arrives(0);
    CHECK(shortest == Approx(0.25 + 0.5 + 0.08).margin(0.06));  // the filters take 0.08 ms
    CHECK(arrives(50) - shortest == Approx(17.25).margin(0.03));
    CHECK(arrives(100) - shortest == Approx(34.5).margin(0.03));
}

// The chip reads 50,000 times a second, so tones above 25 kHz could come back as others.
TEST_CASE("false tones in the chorus stay down") {
    Alone alone(still());
    alone.play(0.3, sine(4870, 1.0));
    const auto wave = alone.play(0.2, sine(4870, 1.0)).left;
    const double note = amplitudeAt(wave, kRate, 4870);
    double worst = 0.0;
    for (double hz = 20.0; hz <= 15000.0; hz += 10.0)
        if (std::abs(hz / 4870.0 - std::round(hz / 4870.0)) * 4870.0 > 25.0 || hz < 2000.0)
            worst = std::max(worst, amplitudeAt(wave, kRate, hz));
    CHECK(toDb(worst / note) < -50.0);
}

TEST_CASE("both F.BACK at 100 never run away") {
    const auto chord = strummedChord(1.0, 48000.0);
    const auto playing = [&](double t) { return 15.8 * chord[static_cast<size_t>(std::lround(t * 48000.0)) % chord.size()]; };
    auto knobs = allOff(unit::Socket::output);
    knobs.delay = {true, 100, 100, 100};
    knobs.chorus = {true, 60, 50, 100, 20, 100};
    Rig rig(knobs);
    const auto loud = rig.play(4.0, playing);
    CHECK(allFinite(loud));
    CHECK(*std::max_element(loud.begin(), loud.end()) < 13.5);
    CHECK(*std::min_element(loud.begin(), loud.end()) > -13.5);
    knobs.delay.feedback = knobs.chorus.feedback = 0;
    rig.rack.setKnobs(knobs);
    rig.play(3.0, silence);
    CHECK(levelDb(rig.play(0.5, silence)) < levelDb(loud) - 60.0);
    CHECK(rig.rack.unsolvedSamples() == 0);
}

TEST_CASE("no click: DIGITAL CHORUS") {
    const ChorusKnobs usual{true, 38, 58, 100, 35, 0};
    const std::pair<ChorusKnobs, ChorusKnobs> moves[] = {
        {{false, 38, 58, 100, 35, 0}, usual},        {{true, 38, 58, 0, 35, 0}, usual},
        {{true, 0, 58, 100, 35, 0}, {true, 100, 58, 100, 35, 0}}, {usual, {true, 38, 58, 100, 35, 60}}};
    for (const auto& [a, b] : moves) {
        CAPTURE(b.on, b.rate, b.depth, b.level, b.preDelay, b.feedback);
        checkNoClick(only(a), only(b));
        checkNoClick(only(b), only(a));
    }
}

// Listened to without the direct sound, which adds up with the copies as they pass each other.
TEST_CASE("PRE DELAY and DEPTH glide without a click") {
    const auto note = sine(200, 0.1);
    const ChorusKnobs usual{true, 38, 0, 100, 35, 0};
    for (const auto& to : {ChorusKnobs{true, 38, 100, 100, 35, 0}, ChorusKnobs{true, 38, 0, 100, 60, 0}})
        for (const bool there : {true, false}) {
            CAPTURE(to.depth, to.preDelay, there);
            Alone alone(there ? usual : to);
            alone.play(0.3, note);
            const auto before = alone.play(0.1, note).left;
            alone.chorus.setKnobs(there ? to : usual, false);
            auto during = alone.play(0.3, note).left;
            during.insert(during.begin(), before.back());
            CHECK(largestStep(during) <= 1.5 * largestStep(before));
        }
}

TEST_CASE("the chorus alone makes the two sides differ") {
    for (const bool on : {false, true}) {
        CAPTURE(on);
        auto knobs = only(ChorusKnobs{on, 38, 58, 100, 35, 0});
        knobs.delay = {true, 100, 50, 50};
        Rig rig(knobs);
        const auto left = rig.play(0.5, sine(440, 0.1));
        CHECK((left == rig.right) == !on);
    }
}

TEST_CASE("the direct sound passes the chorus untouched") {
    for (const double hz : {100.0, 1000.0, 5000.0, 15000.0}) {
        CAPTURE(hz);
        Rig off(only(ChorusKnobs{false, 38, 58, 100, 35, 100})), on(only(ChorusKnobs{true, 38, 58, 0, 35, 0}));
        off.play(0.2, sine(hz, 0.1));
        on.play(0.2, sine(hz, 0.1));
        CHECK(toDb(rms(on.play(0.1, sine(hz, 0.1))) / rms(off.play(0.1, sine(hz, 0.1)))) == Approx(0.0).margin(0.1));
    }
}

TEST_CASE("nothing old comes back out of the chorus, and it sleeps while it is off") {
    const auto note = sine(1000, 0.3);
    Alone alone({true, 38, 58, 100, 100, 100});
    alone.play(1.0, note);
    alone.chorus.setKnobs({false, 38, 58, 100, 100, 100}, false);
    alone.play(0.2, silence);
    CHECK(alone.chorus.silent());
    alone.chorus.setKnobs({true, 38, 58, 100, 100, 100}, false);
    CHECK(levelDb(alone.play(0.5, silence).left) < -90.0);
}

// In the rack the chip's movement never stops. So a chorus switched on again is where it would have been.
TEST_CASE("the chorus keeps moving while it is off") {
    const auto note = sine(1000, 0.3);
    const ChorusKnobs on{true, 60, 100, 100, 50, 0}, off{false, 60, 100, 100, 50, 0};
    Alone always(on), rested(on);
    always.play(1.37, note);
    rested.play(0.3, note);
    rested.chorus.setKnobs(off, false);
    rested.play(0.7, note);
    CHECK(rested.chorus.silent());
    rested.chorus.setKnobs(on, false);
    rested.play(0.37, note);
    const auto a = lateness(always.play(0.2, note).left), b = lateness(rested.play(0.2, note).left);
    const double whole = std::round(a[0] - b[0]);  // the count starts anywhere
    for (size_t i = 0; i < a.size(); ++i)
        CHECK(std::abs(a[i] - b[i] - whole) < 0.01);
}

TEST_CASE("DIGITAL CHORUS sounds the same at any sample rate") {
    // Mixed with the direct sound, so a chip that answers a little later would sound different.
    const auto level = [](double rate, double hz) {
        Rig rig(only(ChorusKnobs{true, 0, 0, 70, 0, 50}), rate);
        rig.play(0.3, sine(hz, 0.05));
        return toDb(amplitudeAt(rig.play(0.1, sine(hz, 0.05)), rate, hz));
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
