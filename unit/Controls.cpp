#include "unit/Controls.h"

#include "unit/UnitSettings.h"

#include <algorithm>
#include <cmath>

namespace unit {

double toneVolts(double tone0to100) { return 5.0 * tone0to100 / 100.0; }
double driveVolts(double drive0to100) { return 5.0 * (1.0 - drive0to100 / 100.0); }

double trebleControlVolts(double volts) {
    // Pin 6 of IC52 is fed from +15 V through 470K and from the control voltage through R171 (150K) and the 4.7K in
    // its line, and is held near ground by 4.7K. Pin 3 sits at a fixed voltage from R165 and R167.
    constexpr double fromSupply = 1.0 / 470e3, fromControl = 1.0 / 154.7e3, toGround = 1.0 / 4.7e3;
    constexpr double pin3 = 15.0 * 1.5 / (82.0 + 1.5);
    return (15.0 * fromSupply + volts * fromControl) / (fromSupply + fromControl + toGround) - pin3;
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

}  // namespace unit
