// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MeterBallistics.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace daw {

void MeterBallistics::update(float peak, double seconds, const MeterBehaviour& behaviour) {
    const double peakDecibels = peak > 0.0f ? 20.0 * std::log10(static_cast<double>(peak))
                                            : -std::numeric_limits<double>::infinity();
    const double fallen = behaviour.fallDecibelsPerSecond > 0.0
                              ? level - (behaviour.fallDecibelsPerSecond * seconds)
                              : -std::numeric_limits<double>::infinity();
    level = std::max(peakDecibels, fallen);

    heldFor += seconds;
    if (level >= held || heldFor > behaviour.holdSeconds) {
        held = level;
        heldFor = 0.0;
    }
}

} // namespace daw
