#include "unit/ToneChip.h"

#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace unit {

ControlPin joined(std::initializer_list<ControlPin> sources) {
    double conductance = 0.0, amps = 0.0;
    for (const auto& s : sources) {
        conductance += 1.0 / s.ohms;
        amps += s.volts / s.ohms;
    }
    return {amps / conductance, 1.0 / conductance};
}

void findToneChipGains(const ControlPin* pins, double* gains, size_t count, const Pin3& pin3) {
    constexpr double thermalVolts = 0.02585, insideOhms = 30e3;
    // The datasheet gives 340 uA with 1.8K at pin 5, which has 1.527K more inside the chip.
    const double pinAmps = 340e-6 * (1.8e3 + 1527.0) / (pin3.rcOhms + 1527.0) / kToneChipBeta;
    const auto shared = joined({{15.0, pin3.topOhms}, {0.0, pin3.bottomOhms}, {15.0, insideOhms / pin3.chips},
                                {-15.0, insideOhms / pin3.chips}});
    std::fill_n(gains, count, 0.5);
    for (int round = 0; round < 300; ++round) {
        double drawn = 0.0, moved = 0.0;
        for (size_t i = 0; i < count; ++i)
            drawn += pinAmps * (1.0 - gains[i]);
        const double reference = shared.volts - shared.ohms * drawn;
        for (size_t i = 0; i < count; ++i) {
            const double control = pins[i].volts - pins[i].ohms * pinAmps * gains[i];
            const double next = 1.0 / (1.0 + std::exp((reference - control) / thermalVolts));
            moved = std::max(moved, std::abs(next - gains[i]));
            gains[i] += 0.3 * (next - gains[i]);
        }
        if (moved < 1e-9)
            break;
    }
}

}  // namespace unit
