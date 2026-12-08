// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"

#include <juce_core/juce_core.h>

namespace daw {

// How a fader turns its position, from 0 at the bottom to 1 at the top, into a level. Until a
// controls config file is loaded, the position is the linear level factor and the top is 0 dB.
struct FaderBehaviour {
    // The position of 0 dB.
    double unityPosition = 1.0;
    // The level at the top. Above unityPosition the level rises in equal decibel steps.
    double topDecibels = 0.0;
    // Below unityPosition, the level falls by this much each time the position falls to a tenth:
    // the position is unityPosition × 10^(dB / decadeDecibels).
    double decadeDecibels = 20.0;
    double doubleClickDecibels = 0.0;
    // With Shift held, a drag moves the fader this many times less.
    double fineDivisor = 1.0;
};

// How a meter shows the levels it receives. Until a controls config file is loaded, the scale
// reaches down to the quietest level a setting may name, the high colour starts at 0 dBFS and the
// level falls at once, without a held peak.
struct MeterBehaviour {
    // The level at the bottom of the scale, in dBFS. The top is 0 dBFS.
    double floorDecibels = -144.0;
    // Where the high colour starts, in dBFS.
    double highDecibels = 0.0;
    // How long the highest level of the last moment stays lit.
    double holdSeconds = 0.0;
    // How fast the level falls after a peak. 0 falls at once.
    double fallDecibelsPerSecond = 0.0;
};

// The settings of a controls config file: the behaviour of controls, not their look.
struct ControlsConfig {
    FaderBehaviour fader;
    MeterBehaviour meter;
};

// Version 2 added the meter. A file in version 1 leaves it as it was.
inline constexpr int newestControlsConfigVersion = 2;

// On error the settings stay as they were.
[[nodiscard]] ConfigError loadControlsConfig(const juce::File& file, ControlsConfig& config);

// The fader position of a level in decibels; −∞ is the bottom, levels above the top are the top.
[[nodiscard]] double faderPosition(const FaderBehaviour& fader, double decibels);

// The level in decibels at a fader position; the bottom is −∞.
[[nodiscard]] double faderDecibels(const FaderBehaviour& fader, double position);

} // namespace daw
