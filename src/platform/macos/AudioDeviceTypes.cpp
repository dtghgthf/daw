// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/AudioDeviceTypes.h"

namespace daw {

std::vector<std::unique_ptr<juce::AudioIODeviceType>> createAudioDeviceTypes() {
    std::vector<std::unique_ptr<juce::AudioIODeviceType>> types;
    types.emplace_back(juce::AudioIODeviceType::createAudioIODeviceType_CoreAudio());
    return types;
}

} // namespace daw
