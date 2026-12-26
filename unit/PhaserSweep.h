// What moves the phaser: a slow triangle wave, and a detector of how loud the sound is, which the delay and the chorus
// have too.
#pragma once

namespace unit {

// Op-amps 75a and 75b with IC76: a triangle wave at the speed of RATE, made as large as DEPTH asks. Returns the voltage
// at pin 9 of IC59, which sets how far the four moving stages turn the sound.
class PhaserSweep {
public:
    void prepare(double rate);
    void reset() noexcept;
    void setControls(double rateGain, double depthGain) noexcept;  // see phaserGains
    double next() noexcept;

private:
    double seconds = 0.0, smoothing = 0.0;  // the time of one step, and how far the last capacitor gets in it
    double slope = 0.0, reach = 0.0;        // volts per second, and volts at pin 9 per volt of the triangle
    double triangle = 0.0, direction = 1.0, before = 0.0, pin9 = 0.0;
};

// One half of a noise reduction chip, NE572: its rectifier with the two capacitors that decide how fast it rises and
// falls, each with 10K in the chip. Returns the current that sets the gain, in amps.
class NoiseLevel {
public:
    NoiseLevel(double riseSeconds, double fallSeconds) : rise(riseSeconds), fall(fallSeconds) {}
    void prepare(double rate);
    void reset() noexcept;
    double next(double volts) noexcept;

private:
    double rise, fall;
    double inputStep = 0.0, averageStep = 0.0, riseStep = 0.0, fallStep = 0.0;
    double input = 0.0, average = 0.0, held = 0.0;
};

}  // namespace unit
