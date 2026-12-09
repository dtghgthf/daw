// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"
#include "engine/SoloBus.h"

#include <juce_core/juce_core.h>

namespace daw {

// Where the sends to a bus are taken from the strips that feed it.
enum class SendTap {
    // The tap before the fader, which goes on while the strip is muted.
    preFader,
    // The tap after fader, mute and pan.
    postFader,
};

// The settings of a mixer config file: how the strips of a new setup start. Until a mixer config
// file is loaded, every level is 0 dB, nothing is muted, pan is centred, sends to a new bus and
// solo are taken before the fader, a new bus feeds no strip, the solo bus is hidden and the
// buses follow the tracks.
struct MixerConfig {
    // A track the user adds.
    double trackFaderDecibels = 0.0;
    // From −1 (left) to 1 (right).
    double trackPan = 0.0;
    bool trackMuted = false;
    // A bus the user adds.
    double busFaderDecibels = 0.0;
    SendTap busSendTap = SendTap::preFader;
    // Whether a new bus feeds the master after its fader, or no strip, like a monitor bus that only
    // feeds hardware outputs.
    bool busFeedsMaster = false;
    double masterFaderDecibels = 0.0;
    SoloMode soloMode = SoloMode::preFader;
    double soloLevelDecibels = 0.0;
    // Whether the mixer shows the strip of the solo bus.
    bool soloBusVisible = false;
    // Whether the buses stay at the right edge of the mixer, or follow the tracks.
    bool busesAtRight = false;
};

inline constexpr int newestMixerConfigVersion = 2;
// The quietest level a mixer config file may set, so that a value stays far from the limits of a
// float. The loudest is the engine's levelLimit.
inline constexpr double quietestMixerDecibels = -144.0;

// Version 2 added the new bus and where the buses stand; a version 1 file leaves its values as they
// were. On error the settings stay as they were.
[[nodiscard]] ConfigError loadMixerConfig(const juce::File& file, MixerConfig& config);

} // namespace daw
