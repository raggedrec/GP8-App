// Turns knob positions into the voltages the rack's processor sent out, and those into circuit values.
#pragma once

namespace unit {

double toneVolts(double tone0to100);   // 0 is 0 V, 100 is 5 V
double driveVolts(double drive0to100);  // 0 is 5 V, 100 is 0 V. More DRIVE means less voltage

// What the two halves of a tone chip pass, 0 to 1: the treble, and everything together.
struct ToneGains {
    double treble, sum;
};
ToneGains overdriveTone(double toneVolts);
ToneGains distortionTone(double toneVolts);
double driveOhms(double driveVolts, double trimAmps);  // the value for drive_ohms

double sensVolts(double sens0to100);        // 0 is 0 V, 100 is 5 V
double filterQVolts(double q0to100);        // 0 is 5 V, 100 is 0 V. Less voltage, more resonance
double cutoffVolts(double cutoff0to100);    // 0 is 5 V, 100 is 0 V

// What the two halves of the filter's gain chip pass: the resonance path (more means less of a peak), and the level that
// moves the filter.
struct FilterGains {
    double q, sens;
};
FilterGains filterGains(double sensVolts, double qVolts);

// The filter's sweep chip, M5207L: how much it passes for the voltage at its pins 3 and 8. It turns the signal over.
double sweepGain(double pin3Volts);

double attackVolts(double attack0to100);    // 0 is 0 V, 100 is 5 V
double sustainVolts(double sustain0to100);  // 0 is 5 V, 100 is 0 V
double attackGain(double attackVolts);      // of the chip that lets the compressor's gain back up, 0 to 1
double compressorCeiling(double sustainVolts);  // the voltage that the compressor's gain cannot rise past

// The compressor's and the distortion's gain chip, uPC1252H2: how much it passes for the voltage at its pin 2, and the
// strongest input it can take. "setAmps" comes from the resistor at its pin 5. It turns the signal over.
struct ChipGain {
    double gain, mostAmps;
};
ChipGain logGain(double pin2Volts, double setAmps);

double distVolts(double dist0to100);  // 0 is 5 V, 100 is 0 V
ChipGain distortionChip(double distVolts);

double rateVolts(double rate0to100);            // 0 is 0 V, 100 is 5 V, and the same for the next two
double depthVolts(double depth0to100);
double resonanceVolts(double resonance0to100);
struct PhaserGains {
    double rate, depth;
};
PhaserGains phaserGains(double rateVolts, double depthVolts);  // the two halves of IC76, 0 to 1
double resonanceGain(double resonanceVolts);                   // IC72, 0 to 1
double phaserStage(double pin9Volts);      // amps out of a moving stage of IC59 per volt in. It turns the signal over
double noiseCellGain(double levelAmps);    // of either half of IC58, from what its rectifier found

double bandVolts(double bandMinus50to50);        // -50 is 0 V, 50 is 5 V
double outLevelVolts(double outLevel0to100);     // 0 is 0 V, 100 is 5 V
struct EqualizerGains {
    double hi, mid, lo, level;
};
EqualizerGains equalizerGains(double hiVolts, double midVolts, double loVolts, double levelVolts);

// How much quieter the sound comes back from each trip round the delay or the chorus, in dB, for F.BACK 0 to 100.
double delayLossDb(double feedback0to100);
double chorusLossDb(double feedback0to100);

double delayVolts(double knob0to100);  // E.LEVEL and F.BACK, of the chorus too: 0 is 0 V, 100 is 5 V
struct DelayGains {
    double feedback, level;
};
DelayGains delayGains(double feedbackVolts, double levelVolts);  // the two halves of IC91, 0 to 1

struct ChorusGains {
    double feedback, left, right;
};
ChorusGains chorusGains(double feedbackVolts, double levelVolts);  // IC83, and half of IC82, 0 to 1
double chorusHz(double rate0to100);              // how often the chorus moves there and back
double chorusDepthMs(double depth0to100);        // how far
double chorusPreDelayMs(double preDelay0to100);  // and what it is added to

double masterVolts(double master0to100);  // 0 is 0 V, 100 is 5 V
double masterGain(double masterVolts);    // of IC80, M5207L, like the filter's sweep chip. It turns the signal over

// How quickly a control voltage follows its knob, given the resistors that load it.
constexpr double controlSeconds(double loadOhms) { return 4.7e-6 / (1.0 / 4.7e3 + 1.0 / loadOhms); }  // page 10

// Each control voltage passes a resistor and a capacitor on its way to the circuit. That is the rack's own knob
// smoothing.
class KnobFilter {
public:
    void prepare(double updatesPerSecond, double seconds);
    void set(double volts, bool jump) noexcept;  // where it is heading
    bool move() noexcept;                        // one step. False once it has arrived
    double volts() const noexcept { return value; }

private:
    double value = 0.0, target = 0.0, step = 1.0;
};

}  // namespace unit
