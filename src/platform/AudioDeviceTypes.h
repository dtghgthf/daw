// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <memory>
#include <vector>

namespace daw {

// The audio device types (drivers) this platform offers, in the order the device settings list
// them.
[[nodiscard]] std::vector<std::unique_ptr<juce::AudioIODeviceType>> createAudioDeviceTypes();

} // namespace daw
