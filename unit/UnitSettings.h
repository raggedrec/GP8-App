// Every trimmer setting and every estimate, in one place. Recordings from a real unit would correct these numbers
// without touching anything else.
//
// "Derived" means worked out from the schematic or a datasheet. "Fitted" means set so that Roland's published test
// level comes out. "Estimate" means nobody has published it.
#pragma once

namespace unit {

// DRIVE. A lamp shines on a light-sensitive resistor (PC2 and PC3, P1501). VR2 and VR4 add a small constant current.
inline constexpr double kTurboOnTrimAmps = 24.50e-6;   // Fitted: -20 dBm, service notes page 9
inline constexpr double kTurboOffTrimAmps = 9.945e-6;  // Fitted: -25 dBm, service notes page 9
inline constexpr double kOptoOhms = 20e3;              // Estimate: resistance at the current below
inline constexpr double kOptoAtAmps = 355e-6;          // Derived: lamp current at DRIVE 0, page 12
inline constexpr double kOptoSlope = 0.9;              // Estimate: typical for this kind of part
inline constexpr double kOptoMaxOhms = 5e6;            // Estimate: resistance in the dark

// The gain chips (M5241L).
inline constexpr double kToneChipBeta = 100.0;         // Estimate: how many times less than the signal the pins draw

// The gain chips (uPC1252H2), which overload when input x (1 + gain) passes this.
inline constexpr double kCompressorChipAmps = 2.25e-3;  // Derived: 5.6K at pin 5 (R128), and NEC's data sheet
inline constexpr double kDistortionChipAmps = 4.67e-3;  // Derived: 2.7K at pin 5 (R185)

// The UP / DOWN switch in the filter (IC64, a 4066).
inline constexpr double kAnalogSwitchOhms = 100.0;     // Estimate: typical while it is on

// The phaser's moving stages (IR3109), and the voltage at their pin 9.
inline constexpr double kPhaserStageHzFarads = 250.0 * 240e-12;  // Published: 250 Hz with 240 pF at 0 V
inline constexpr double kPhaserVoltsPerOctave = 0.019;           // Published
inline constexpr double kPhaserRestVolts = -0.073;     // Fitted: trimmer VR7, to the waveform on service notes page 9
inline constexpr double kPhaserRestOhms = 53.5e3;      // Derived: R376 and what VR7, R361 and R362 add to it

// The noise reduction (NE572) in the phaser, delay and chorus.
inline constexpr double kNoiseInputOhms = 22.27e3;     // Derived: 22K outside (R222, R226), and NE572 data sheet
inline constexpr double kNoiseLeastAmps = 0.1e-6;      // Estimate: what the rectifier finds in silence
inline constexpr double kNoiseMostAmps = 300e-6;       // Published

// The noise reduction (NE572) next to the delay's and the chorus's converters.
inline constexpr double kConverterRiseSeconds = 0.001;  // Derived: 10K in the chip x 0.1 uF (C189, C192), page 15
inline constexpr double kConverterFallSeconds = 0.068;  // Derived: 10K in the chip x 6.8 uF (C188, C193)

// The digital delay (RDD63H101 with six 4164 memory chips).
inline constexpr double kDelayHz = 31250.0;            // Derived: 32,768 words hold just over the 1000 ms of D.TIME
inline constexpr int kDelayWords = 32768;              // Derived: half of each memory chip, page 10
inline constexpr double kDelayMuteSeconds = 0.033;     // Derived: IC8 with 47K and 1 uF, page 10

// The digital chorus (MB654119). Boss's RCE-10 has the same chip on the same clock.
inline constexpr double kChorusHz = 50000.0;           // Published
inline constexpr double kChorusSlowestHz = 0.1;        // Published for the RCE-10, and the next three
inline constexpr double kChorusFastestHz = 14.0;
inline constexpr double kChorusLeastMs = 0.5;
inline constexpr double kChorusMostMs = 35.0;
inline constexpr double kChorusDepthMs = 5.0;          // Guess: how far DEPTH 100 moves the sound, from end to end
inline constexpr double kChorusGlideSeconds = 0.030;   // Our choice: PRE DELAY and DEPTH would click if they jumped
inline constexpr double kChorusFeedbackTrimOhms = 7.2e3;  // Fitted: trimmer VR10, just before it howls, page 9

// How fast knobs and switches act.
inline constexpr double kToneKnobSeconds = 0.0221;     // Derived: 4.7K x 4.7 uF, page 10
inline constexpr double kDriveKnobSeconds = 0.0074;    // Derived: the same, loaded by R314 and R317, page 12
inline constexpr double kSwitchSeconds = 0.010;        // Derived: 1M x 0.01 uF on each JFET switch, page 12

// How long an effect that follows your playing runs unheard after it is switched on, before it fades in. In the rack it
// runs all the time. Shorter, and some notes swell or chirp as it comes in.
inline constexpr double kFilterListenSeconds = 0.020;      // Our choice. Its level detector never stops, so this is short
inline constexpr double kCompressorListenSeconds = 0.020;  // Our choice
inline constexpr double kPhaserListenSeconds = 0.070;      // Our choice: the NE572 takes this long with RESONANCE at 100

// Between the computer and the rack.
inline constexpr double kVoltsAtFullScale = 4.36;      // Our choice: a full-scale sample is a +12 dBu peak
inline constexpr double kMasterUnity = 70.0;           // Published: -20 dBm in gives -20 dBm out at MASTER VOLUME 70
inline constexpr double kCeiling = 0.891;              // Our choice: output never passes -1 dB below full scale

}  // namespace unit
