// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/EngineLimits.h"
#include "engine/GraphRenderer.h"
#include "engine/LevelRamp.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace daw {

// Connects the audio device to the graph renderer. The hardware nodes have one channel per
// physical channel of the device, so that a connection stays with its socket when channels are
// switched on or off. JUCE passes only the active channels, packed one after the other. This
// callback puts every active channel back at its physical position and passes null for the
// inactive ones, which the renderer reads as silence and skips as outputs.
//
// The outputs fade in whenever the device starts, and fade out on request before it is stopped,
// over the ramp length. Until the first start they play at full level.
class DeviceCallback final : public juce::AudioIODeviceCallback {
public:
    DeviceCallback(GraphRenderer& graphRenderer, double fadeMilliseconds);

    // Call only while the device doesn't call back, as JUCE's devices do with
    // audioDeviceAboutToStart(), before they start calling back. Channels at or above channelLimit
    // are left out.
    void setChannels(int numInputs, const juce::BigInteger& activeInputs, int numOutputs,
                     const juce::BigInteger& activeOutputs);

    void audioDeviceIOCallbackWithContext(
        const float* const* inputChannelData, int numInputChannels, float* const* outputChannelData,
        int numOutputChannels, int numSamples,
        const juce::AudioIODeviceCallbackContext& context) noexcept [[clang::nonblocking]] override;

    // Takes the device's channels and starts the fade-in. The device calls it whenever it starts,
    // also when it restarts after the system changed its sample rate or block size.
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    // Whether the device started since the last call.
    [[nodiscard]] bool takeStart();

    // Message thread. Fades the outputs out; the device keeps calling back.
    void fadeOut();
    // Message thread. Whether the outputs are silent after fadeOut(). Without a ramp they always
    // are: stopping then is as abrupt as the fade would be.
    [[nodiscard]] bool hasFadedOut() const;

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
    std::atomic<bool> started{false};
    double fadeLengthMilliseconds;
    // Set like the channels, while the device doesn't call back.
    int rampLength = 0;
    std::unique_ptr<LevelRamp> fade = std::make_unique<LevelRamp>();
};

} // namespace daw
