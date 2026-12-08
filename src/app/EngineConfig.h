// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"

#include <juce_core/juce_core.h>

namespace daw {

// The settings of an engine config file.
struct EngineConfig {
    // How long a connection level takes to reach a new value, including fading a connection in and
    // out, and how long the audio device fades in after a start and out before a stop. 0 switches
    // at once and can click.
    double rampMilliseconds = 0.0;
};

inline constexpr int newestEngineConfigVersion = 1;
// The longest ramp an engine config file may set. The graph also limits the ramp in samples
// (rampLengthLimit), which is shorter above 192 kHz.
inline constexpr double rampMillisecondsLimit = 1000.0;

// On error the settings stay as they were.
[[nodiscard]] ConfigError loadEngineConfig(const juce::File& file, EngineConfig& config);

} // namespace daw
