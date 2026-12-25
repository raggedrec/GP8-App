#include "unit/Overdrive.h"

#include "CircuitText.h"
#include "unit/UnitSettings.h"

namespace unit {

Overdrive::Overdrive()
    : turboOn(circuits::kOverdriveTurboOn), turboOff(circuits::kOverdriveTurboOff), output(circuits::kOverdriveTone),
      onOhms(turboOn.param("drive_ohms")), offOhms(turboOff.param("drive_ohms")), treble(output.param("treble")),
      sum(output.param("sum")) {}

void Overdrive::prepare(double rate, double knobUpdatesPerSecond) {
    for (auto* circuit : {&turboOn, &turboOff, &output})
        circuit->prepare(rate);
    turbo.prepare(rate);
    tone.prepare(knobUpdatesPerSecond, kToneKnobSeconds);
    drive.prepare(knobUpdatesPerSecond, kDriveKnobSeconds);
}

void Overdrive::reset() noexcept {
    for (auto* circuit : {&turboOn, &turboOff, &output})
        circuit->sleep();
}

void Overdrive::setKnobs(const OverdriveKnobs& knobs, bool jump) noexcept {
    turbo.set(knobs.turbo, jump);
    tone.set(toneVolts(knobs.tone), jump);
    drive.set(driveVolts(knobs.drive), jump);
    if (jump) {
        applyTone();
        applyDrive();
    }
}

void Overdrive::updateKnobs() noexcept {
    if (tone.move())
        applyTone();
    if (drive.move())
        applyDrive();
}

void Overdrive::applyTone() noexcept {
    const auto passed = overdriveTone(tone.volts());
    output.set(treble, passed.treble);
    output.set(sum, passed.sum);
}

void Overdrive::applyDrive() noexcept {
    turboOn.set(onOhms, driveOhms(drive.volts(), kTurboOnTrimAmps));
    turboOff.set(offOhms, driveOhms(drive.volts(), kTurboOffTrimAmps));
}

double Overdrive::next(double volts) noexcept {
    turbo.move();
    const double weight = turbo.weight();
    double driven = 0.0;
    if (turbo.atZero())
        turboOn.sleep();
    else
        driven += weight * turboOn.next(volts);
    if (turbo.atOne())
        turboOff.sleep();
    else
        driven += (1.0 - weight) * turboOff.next(volts);
    return output.next(driven);
}

}  // namespace unit
