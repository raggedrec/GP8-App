// What a player runs into: switches, knobs, odd hosts and bad samples.
#include "UnitRig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <random>

using Catch::Approx;
using unit::Knobs;
using unit::OverdriveKnobs;

TEST_CASE("no click: TURBO") {
    checkNoClick(only(OverdriveKnobs{true, 50, 50, false}), only(OverdriveKnobs{true, 50, 50, true}));
    checkNoClick(only(OverdriveKnobs{true, 50, 50, true}), only(OverdriveKnobs{true, 50, 50, false}));
}

TEST_CASE("no click: effect on and off") {
    for (const bool turbo : {false, true}) {
        INFO("turbo " << turbo);
        checkNoClick(only(OverdriveKnobs{true, 50, 50, turbo}), only(OverdriveKnobs{false, 50, 50, turbo}));
        checkNoClick(only(OverdriveKnobs{false, 50, 50, turbo}), only(OverdriveKnobs{true, 50, 50, turbo}));
    }
}

TEST_CASE("no click: DRIVE and TONE") {
    for (const bool turbo : {false, true}) {
        INFO("turbo " << turbo);
        checkNoClick(only(OverdriveKnobs{true, 50, 0, turbo}), only(OverdriveKnobs{true, 50, 100, turbo}));
        checkNoClick(only(OverdriveKnobs{true, 50, 100, turbo}), only(OverdriveKnobs{true, 50, 0, turbo}));
        checkNoClick(only(OverdriveKnobs{true, 0, 50, turbo}), only(OverdriveKnobs{true, 100, 50, turbo}));
    }
}

// The rack smooths DRIVE over 7 ms and TONE over 22 ms, so 3 ms after a full turn little has changed yet.
TEST_CASE("DRIVE and TONE glide instead of jumping") {
    const auto glides = [](const OverdriveKnobs& to) {
        const auto note = sine(3000, kTestPeak);
        Rig rig(only(OverdriveKnobs{true, 0, 0, false}));
        rig.play(0.5, note);
        const double before = dbm(rig.play(0.003, note));
        rig.rack.setKnobs(only(to));
        const double early = dbm(rig.play(0.003, note));
        rig.play(0.5, note);
        const double after = dbm(rig.play(0.003, note));
        CHECK(after - before > 10.0);
        CHECK(early - before < 3.0);
    };
    glides({true, 0, 100, false});
    glides({true, 100, 0, false});
}

TEST_CASE("flicking TURBO faster than it can switch does not click") {
    const auto note = sine(200, 0.1);
    Rig rig(only(OverdriveKnobs{true, 50, 50, false}), 48000.0, 64);  // 64 samples is 1.3 ms, and the switch takes 10
    rig.play(0.5, note);
    const auto off = rig.play(0.1, note);
    std::vector<double> during{off.back()};
    for (int i = 0; i < 40; ++i) {
        rig.rack.setKnobs(only(OverdriveKnobs{true, 50, 50, i % 2 == 0}));
        const auto part = rig.play(64.0 / 48000.0 * (1 + i % 3), note);
        during.insert(during.end(), part.begin(), part.end());
    }
    rig.rack.setKnobs(only(OverdriveKnobs{true, 50, 50, true}));
    rig.play(0.5, note);
    CHECK(largestStep(during) <= 1.5 * std::max(largestStep(off), largestStep(rig.play(0.1, note))));
}

TEST_CASE("sounds the same at any sample rate") {
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        INFO(rate);
        Rig rig(only(OverdriveKnobs{true, 50, 100, true}), rate);
        rig.play(0.5, sine(1000, kTestPeak));
        CHECK(dbm(rig.play(0.5, sine(1000, kTestPeak))) == Approx(-20.0).margin(0.5));
        CHECK(rig.rack.latencySamples() / rate < 0.003);
    }
}

// A headset with its microphone in use runs at 16,000 or 24,000 Hz, slower than the digital chips in the rack.
TEST_CASE("silent when nothing is played, at any sample rate") {
    unit::Knobs all;
    all.filter.on = all.compressor.on = all.overdrive.on = all.distortion.on = all.phaser.on = all.equalizer.on = true;
    all.delay = {true, 100, 300, 50};
    all.chorus = {true, 38, 58, 100, 35, 50};
    for (const double rate : {8000.0, 11025.0, 16000.0, 22050.0, 24000.0, 32000.0, 44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        Rig rig(all, rate);
        const auto out = rig.play(3.0, [](double) { return 0.0; });
        CHECK(toDb(rms(out)) < -90.0);
        CHECK(toDb(rms(rig.right)) < -90.0);
        CHECK(rig.rack.unsolvedSamples() == 0);
    }
}

TEST_CASE("sounds the same at any buffer size") {
    unit::Knobs before, after;
    before.filter = {true, 60, 40, 50, true};
    before.compressor = {true, 50, 60};
    before.overdrive = {true, 50, 50, true};
    before.distortion = {true, 50, 50};
    before.phaser = {true, 70, 80, 50};
    before.equalizer = {true, 10, -5, 5, 80};
    before.delay = {true, 80, 60, 60};
    before.chorus = {true, 70, 80, 100, 20, 50};
    after = before;
    after.filter.up = false;
    after.overdrive = {true, 80, 90, false};
    after.phaser.rate = 90;
    after.delay = {true, 60, 90, 40};
    after.chorus = {true, 40, 30, 80, 60, 20};
    after.masterVolume = 55;
    after.socket = unit::Socket::lineOut;
    const auto play = [&](int block) {
        Rig rig(before, 48000.0, 128);  // the host promises 128
        rig.block = block;
        // Knobs and switches move mid-note, at a moment every buffer size can hit.
        std::vector<double> out;
        const auto keep = [&](const std::vector<double>& left) {
            out.insert(out.end(), left.begin(), left.end());
            out.insert(out.end(), rig.right.begin(), rig.right.end());
        };
        keep(rig.play(0.25, sine(196, 0.05)));
        rig.rack.setKnobs(after);
        keep(rig.play(0.75, sine(196, 0.05)));
        return out;
    };
    const auto expected = play(128);
    for (const int block : {1, 37, 1000}) {
        INFO(block);
        const auto found = play(block);
        REQUIRE(found.size() == expected.size());
        double worst = 0.0;
        for (size_t i = 0; i < found.size(); ++i)
            worst = std::max(worst, std::abs(found[i] - expected[i]));
        CHECK(worst < 1e-6);
    }
}

TEST_CASE("recovers from bad input") {
    const auto nan = [](double) { return std::nan(""); };
    const auto infinite = [](double) { return HUGE_VAL; };
    const auto huge = [](double t) { return std::fmod(t * 500.0, 1.0) < 0.5 ? 50.0 : -50.0; };
    const auto note = sine(1000, kTestPeak);
    for (const bool turbo : {false, true}) {
        INFO("turbo " << turbo);
        Rig rig(only(OverdriveKnobs{true, 50, 100, turbo}));
        rig.play(0.5, note);
        const double normal = dbm(rig.play(0.1, note));
        const auto bad = [&](auto&& signal) {
            CHECK(allFinite(rig.play(0.01, signal)));
            CHECK(allFinite(rig.play(0.4, note)));
            CHECK(dbm(rig.play(0.1, note)) == Approx(normal).margin(0.5));
        };
        bad(nan);
        bad(infinite);
        bad(huge);
    }
}

TEST_CASE("false tones stay 40 dB down") {
    CHECK(falseTonesDb(only(OverdriveKnobs{true, 50, 100, true})) < -40.0);
    CHECK(falseTonesDb(only(unit::DistortionKnobs{true, 50, 100})) < -40.0);
}

TEST_CASE("a chord at any INPUT LEVEL is solved from start to end") {
    const auto chord = strummedChord(1.0, 48000.0);
    for (const bool turbo : {false, true})
        for (const double levelDb : {0.0, 6.0, 12.0, 24.0}) {
            CAPTURE(turbo, levelDb);
            Rig rig(only(OverdriveKnobs{true, 50, 100, turbo}));
            const double gain = std::pow(10.0, levelDb / 20.0);
            const auto out = rig.play(1.0, [&](double t) { return gain * chord[static_cast<size_t>(std::lround(t * 48000.0))]; });
            CHECK(allFinite(out));
            CHECK(rig.rack.unsolvedSamples() == 0);
        }
}

// Each switch puts a circuit to sleep or wakes it from rest, with DRIVE somewhere new.
TEST_CASE("a loud chord is solved while every control moves at random") {
    const auto chord = strummedChord(1.0, 48000.0);
    const auto playing = [&](double t) { return 4.0 * chord[static_cast<size_t>(std::lround(t * 48000.0)) % chord.size()]; };
    Rig rig(only(OverdriveKnobs{true, 50, 50, false}));
    std::minstd_rand random(1);
    const auto anywhere = [&random] { return static_cast<double>(random() % 101); };
    bool finite = true;
    for (int i = 0; i < 400; ++i) {
        rig.rack.setKnobs(only(OverdriveKnobs{random() % 4 != 0, anywhere(), anywhere(), random() % 2 == 0}));
        if (i % 40 == 39) {  // a music program stops and starts again
            rig.rack.prepare(48000.0, 128);
            rig.rack.setKnobs(only(OverdriveKnobs{true, anywhere(), anywhere(), random() % 2 == 0}));
        }
        finite = finite && allFinite(rig.play(0.02, playing));
        REQUIRE(rig.rack.unsolvedSamples() == 0);
    }
    CHECK(finite);
}

TEST_CASE("with every effect off it is as loud as the guitar") {
    Rig rig(allOff());
    for (const double hz : {80.0, 200.0, 1000.0, 5000.0, 10000.0}) {
        INFO(hz);
        rig.play(0.5, sine(hz, 0.1));
        CHECK(toDb(rms(rig.play(0.1, sine(hz, 0.1))) / (0.1 / std::numbers::sqrt2)) == Approx(0.0).margin(0.3));
    }
}

TEST_CASE("the bypass wiring never sleeps") {
    struct Silent {
        void reset() noexcept {}
        double next(double) noexcept { return 0.0; }
    } silent;
    unit::Switched used, untouched;
    for (auto* wiring : {&used, &untouched}) {
        wiring->prepare(96000.0);
        wiring->reset();
        wiring->setOn(false, true);
    }
    double apart = 0.0;
    for (int i = 0; i < 96000; ++i) {
        const double in = 0.1 * std::sin(2.0 * std::numbers::pi * 40.0 * i / 96000.0);
        if (i == 24000 || i == 48000)  // on, then off again
            used.setOn(i == 24000, false);
        const double a = used.next(in, silent), b = untouched.next(in, silent);
        if (i > 48000 + 96000 * 0.011)  // the fade takes 10 ms
            apart = std::max(apart, std::abs(a - b));
    }
    CHECK(apart < 1e-9);
}

// Effects do sleep. They have to wake as the real one stands with no sound, or their capacitors charge up in the note.
TEST_CASE("switching in the middle of a note leaves no slow drift") {
    const auto note = sine(40, 0.1);
    for (const bool on : {true, false}) {
        INFO("starts " << (on ? "on" : "off"));
        Rig rig(only(OverdriveKnobs{on, 50, 0, false}));
        rig.play(2.0, note);  // whole waves
        rig.rack.setKnobs(only(OverdriveKnobs{!on, 50, 0, false}));
        rig.play(0.025, note);
        const auto after = rig.play(0.2, note);
        double mean = 0.0, top = 0.0;
        for (const double v : after) {
            mean += v / static_cast<double>(after.size());
            top = std::max(top, std::abs(v));
        }
        CHECK(std::abs(mean) / top < 0.01);
    }
}

// The compressor comes first, so the distortion always gets the same level and makes the same overtones. The other way
// round, the overtones would follow the guitar.
TEST_CASE("effects are heard in the rack's order") {
    const auto third = [](bool compressed, double peak) {  // the third overtone against the note, in dB
        auto knobs = only(unit::DistortionKnobs{true, 50, 0});
        knobs.compressor = {compressed, 50, 100};
        Rig rig(knobs);
        rig.play(1.0, sine(400, peak));
        const auto found = harmonicsDb(rig.play(0.1, sine(400, peak)), rig.rate, 400);
        return found[2] - found[0];
    };
    CHECK(std::abs(third(true, 0.03) - third(true, 0.003)) < 1.0);
    CHECK(third(false, 0.03) - third(false, 0.003) > 10.0);
}

TEST_CASE("everything on, played hard, is solved from start to end") {
    const auto chord = strummedChord(1.0, 48000.0);
    const auto playing = [&](double t) { return 4.0 * chord[static_cast<size_t>(std::lround(t * 48000.0)) % chord.size()]; };
    for (unsigned seed = 1; seed <= 20; ++seed) {
        INFO("seed " << seed);
        std::minstd_rand random(seed);
        const auto anywhere = [&random] { return static_cast<double>(random() % 101); };
        const auto on = [&random] { return random() % 8 != 0; };
        const auto either = [&random] { return random() % 2 == 0; };
        const auto band = [&anywhere] { return anywhere() - 50.0; };
        const auto somewhere = [&] {
            Knobs k;
            k.filter = {on(), anywhere(), anywhere(), anywhere(), either()};
            k.compressor = {on(), anywhere(), anywhere()};
            k.overdrive = {on(), anywhere(), anywhere(), either()};
            k.distortion = {on(), anywhere(), anywhere()};
            k.phaser = {on(), anywhere(), anywhere(), anywhere()};
            k.equalizer = {on(), band(), band(), band(), anywhere()};
            k.delay = {on(), anywhere(), static_cast<int>(random() % 1001), anywhere()};
            k.chorus = {on(), anywhere(), anywhere(), anywhere(), anywhere(), anywhere()};
            k.masterVolume = anywhere();
            k.socket = either() ? unit::Socket::output : unit::Socket::lineOut;
            return k;
        };
        Rig rig(somewhere());
        for (int i = 0; i < 50; ++i) {
            REQUIRE(allFinite(rig.play(0.02, playing)));
            REQUIRE(rig.rack.unsolvedSamples() == 0);
            rig.rack.setKnobs(somewhere());
        }
    }
}

TEST_CASE("no click: MASTER VOLUME, and OUTPUT to LINE OUT") {
    auto quiet = allOff(unit::Socket::output), loud = quiet, line = quiet;
    quiet.masterVolume = 10;
    loud.masterVolume = 100;
    line.socket = unit::Socket::lineOut;
    checkNoClick(quiet, loud);
    checkNoClick(loud, quiet);
    checkNoClick(allOff(unit::Socket::output), line);
    checkNoClick(line, allOff(unit::Socket::output));
}

TEST_CASE("MASTER VOLUME at 0 is silent") {
    for (const auto socket : {unit::Socket::output, unit::Socket::lineOut}) {
        auto knobs = allOff(socket);
        knobs.masterVolume = 0;
        Rig rig(knobs);
        rig.play(0.5, sine(1000, 0.3));
        CHECK(toDb(rms(rig.play(0.1, sine(1000, 0.3)))) < -80.0);
    }
}
