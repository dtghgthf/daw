// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/EngineLimits.h"
#include "engine/GraphRenderer.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <array>
#include <vector>

namespace daw {

// Connects the audio device to the graph renderer. The hardware nodes have one channel per
// physical channel of the device, so that a connection stays with its socket when channels are
// switched on or off. JUCE passes only the active channels, packed one after the other. This
// callback puts every active channel back at its physical position and passes null for the
// inactive ones, which the renderer reads as silence and skips as outputs.
class DeviceCallback final : public juce::AudioIODeviceCallback {
public:
    explicit DeviceCallback(GraphRenderer& graphRenderer);

    // Call only while the device doesn't call back, as JUCE does with audioDeviceAboutToStart().
    // AudioDeviceManager calls it under the lock it also holds around every audio callback, or
    // before it adds the callback under that lock, so the audio thread sees the new channels.
    // Channels at or above channelLimit are left out.
    void setChannels(int numInputs, const juce::BigInteger& activeInputs, int numOutputs,
                     const juce::BigInteger& activeOutputs);

    void audioDeviceIOCallbackWithContext(
        const float* const* inputChannelData, int numInputChannels, float* const* outputChannelData,
        int numOutputChannels, int numSamples,
        const juce::AudioIODeviceCallbackContext& context) noexcept [[clang::nonblocking]] override;

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

private:
    GraphRenderer* renderer;
    int numPhysicalInputs = 0;
    int numPhysicalOutputs = 0;
    // The physical position of every active channel, in the order JUCE passes them.
    std::vector<int> inputPositions;
    std::vector<int> outputPositions;
    // Filled in every block, one pointer per physical channel.
    std::array<const float*, channelLimit> inputs{};
    std::array<float*, channelLimit> outputs{};
};

} // namespace daw
