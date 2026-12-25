#include "unit/Controls.h"

#include "unit/ToneChip.h"
#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace unit {

double toneVolts(double tone0to100) { return 5.0 * tone0to100 / 100.0; }
double driveVolts(double drive0to100) { return 5.0 * (1.0 - drive0to100 / 100.0); }

OverdriveTone overdriveTone(double volts) {
    // Pin 6 of IC52: R173 to +15 V, R171 and the 4.7K in the control voltage's line, R169 to ground. Pin 7: R172, R170.
    const auto gains = toneChipGains<2>({joined({{15.0, 470e3}, {volts, 150e3 + 4.7e3}, {0.0, 4.7e3}}),
                                         joined({{15.0, 100e3}, {0.0, 2.2e3}})},
                                        {82e3, 1.5e3});  // R165 and R167
    return {gains[0], gains[1]};
}

double driveOhms(double volts, double trimAmps) {
    // The control voltage passes 4.7K, then splits between R314 and R317 (4.7K each), which feed the two lamps.
    constexpr double seriesOhms = 4.7e3 + 4.7e3 / 2.0;
    const double lampAmps = trimAmps + volts / seriesOhms / 2.0;
    return std::min(kOptoOhms * std::pow(lampAmps / kOptoAtAmps, -kOptoSlope), kOptoMaxOhms);
}

void KnobFilter::prepare(double updatesPerSecond, double seconds) {
    step = 1.0 - std::exp(-1.0 / (updatesPerSecond * seconds));
}

void KnobFilter::set(double volts, bool jump) noexcept {
    target = volts;
    if (jump)
        value = volts;
}

bool KnobFilter::move() noexcept {
    constexpr double closeEnough = 1e-6;  // volts, of 5
    if (value == target)
        return false;
    value += (target - value) * step;
    if (std::abs(target - value) < closeEnough)
        value = target;
    return true;
}

}  // namespace unit
