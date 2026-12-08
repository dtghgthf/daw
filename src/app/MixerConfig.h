// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"
#include "engine/SoloBus.h"

#include <juce_core/juce_core.h>

namespace daw {

// The settings of a mixer config file: how the strips of a new setup start. Until a mixer config
// file is loaded, every level is 0 dB, nothing is muted, pan is centred, solo listens before the
// fader and the solo bus is hidden.
struct MixerConfig {
    // A track the user adds.
    double trackFaderDecibels = 0.0;
    // From −1 (left) to 1 (right).
    double trackPan = 0.0;
    bool trackMuted = false;
    double masterFaderDecibels = 0.0;
    SoloMode soloMode = SoloMode::preFader;
    double soloLevelDecibels = 0.0;
    // Whether the mixer shows the strip of the solo bus.
    bool soloBusVisible = false;
};

inline constexpr int newestMixerConfigVersion = 1;
// The quietest level a mixer config file may set, so that a value stays far from the limits of a
// float. The loudest is the engine's levelLimit.
inline constexpr double quietestMixerDecibels = -144.0;

// On error the settings stay as they were.
[[nodiscard]] ConfigError loadMixerConfig(const juce::File& file, MixerConfig& config);

} // namespace daw
