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

// How fast knobs and switches act.
inline constexpr double kToneKnobSeconds = 0.0221;     // Derived: 4.7K x 4.7 uF, page 10
inline constexpr double kDriveKnobSeconds = 0.0074;    // Derived: the same, loaded by R314 and R317, page 12
inline constexpr double kSwitchSeconds = 0.010;        // Derived: 1M x 0.01 uF on each JFET switch, page 12

// Between the computer and the rack.
inline constexpr double kVoltsAtFullScale = 4.36;      // Our choice: a full-scale sample is a +12 dBu peak
inline constexpr double kMasterUnity = 70.0;           // Published: -20 dBm in gives -20 dBm out at MASTER VOLUME 70
inline constexpr double kCeiling = 0.891;              // Our choice: output never passes -1 dB below full scale

}  // namespace unit
