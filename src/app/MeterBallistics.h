// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"

#include <limits>

namespace daw {

// The level a meter shows, from the peaks it receives: the level falls at the rate of the
// behaviour after a peak, and the highest level stays held for the hold time. Levels are in dBFS;
// −∞ is silence.
class MeterBallistics {
public:
    // peak is the highest magnitude since the last update, as a linear factor, and seconds the
    // time since then.
    void update(float peak, double seconds, const MeterBehaviour& behaviour);

    [[nodiscard]] double levelDecibels() const { return level; }
    [[nodiscard]] double heldDecibels() const { return held; }

private:
    double level = -std::numeric_limits<double>::infinity();
    double held = -std::numeric_limits<double>::infinity();
    // How long the held level has been held.
    double heldFor = 0.0;
};

} // namespace daw
