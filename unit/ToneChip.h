// The M5241L gain chip: from the voltages at its control pins to the gain of each half.
//
// The two halves of a chip compare their control pin with pin 3, which they share. All the pins draw a little current,
// so each setting moves the others slightly.
#pragma once

#include <array>
#include <cstddef>
#include <initializer_list>

namespace unit {

// What drives a pin: the voltage it would have if it drew nothing, and the resistance behind that.
struct ControlPin {
    double volts, ohms;
};

// Several resistors meeting at one pin. Each source is the far end's voltage and the resistor to it.
ControlPin joined(std::initializer_list<ControlPin> sources);

// The resistors at pin 3, how many chips share it, and the resistor at pin 5.
struct Pin3 {
    double topOhms, bottomOhms;  // to +15 V and to ground
    int chips = 1;
    double rcOhms = 1.5e3;
};

void findToneChipGains(const ControlPin* pins, double* gains, size_t count, const Pin3& pin3);

// The gain of each half, 0 to 1, for every control pin that shares one pin 3.
template <size_t Count>
std::array<double, Count> toneChipGains(const std::array<ControlPin, Count>& pins, const Pin3& pin3) {
    std::array<double, Count> gains{};
    findToneChipGains(pins.data(), gains.data(), Count, pin3);
    return gains;
}

}  // namespace unit
