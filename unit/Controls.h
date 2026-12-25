// Turns knob positions into the voltages the rack's processor sent out, and those into circuit values.
#pragma once

namespace unit {

double toneVolts(double tone0to100);   // 0 is 0 V, 100 is 5 V
double driveVolts(double drive0to100);  // 0 is 5 V, 100 is 0 V. More DRIVE means less voltage

// What the two halves of the overdrive's tone chip pass, 0 to 1: the treble, and everything together.
struct OverdriveTone {
    double treble, sum;
};
OverdriveTone overdriveTone(double toneVolts);
double driveOhms(double driveVolts, double trimAmps);  // the value for drive_ohms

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
