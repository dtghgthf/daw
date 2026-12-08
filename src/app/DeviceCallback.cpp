// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/DeviceCallback.h"

#include "engine/SampleOperations.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace daw {

namespace {

// The positions of the set bits below numChannels, lowest first.
std::vector<int> activePositions(int numChannels, const juce::BigInteger& active) {
    std::vector<int> positions;
    for (int channel = 0; channel < numChannels; ++channel) {
        if (active[channel])
            positions.push_back(channel);
    }
    return positions;
}

} // namespace

DeviceCallback::DeviceCallback(GraphRenderer& graphRenderer, double fadeMilliseconds)
    : renderer(&graphRenderer), fadeLengthMilliseconds(fadeMilliseconds) {
    fade->setTarget(1.0f);
}

void DeviceCallback::setChannels(int numInputs, const juce::BigInteger& activeInputs,
                                 int numOutputs, const juce::BigInteger& activeOutputs) {
    numPhysicalInputs = std::clamp(numInputs, 0, channelLimit);
    numPhysicalOutputs = std::clamp(numOutputs, 0, channelLimit);
    inputPositions = activePositions(numPhysicalInputs, activeInputs);
    outputPositions = activePositions(numPhysicalOutputs, activeOutputs);
}

void DeviceCallback::audioDeviceIOCallbackWithContext(
    const float* const* inputChannelData, int numInputChannels, float* const* outputChannelData,
    int numOutputChannels, int numSamples,
    [[maybe_unused]] const juce::AudioIODeviceCallbackContext& context) noexcept
    [[clang::nonblocking]] {
    const std::span physicalInputs(inputs.data(), static_cast<std::size_t>(numPhysicalInputs));
    const std::span physicalOutputs(outputs.data(), static_cast<std::size_t>(numPhysicalOutputs));
    std::ranges::fill(physicalInputs, nullptr);
    std::ranges::fill(physicalOutputs, nullptr);

    const auto numInputs =
        std::min(static_cast<std::size_t>(std::max(0, numInputChannels)), inputPositions.size());
    for (std::size_t channel = 0; channel < numInputs; ++channel) {
        physicalInputs[static_cast<std::size_t>(inputPositions[channel])] =
            inputChannelData[channel];
    }

    const auto numOutputs = static_cast<std::size_t>(std::max(0, numOutputChannels));
    for (std::size_t channel = 0; channel < numOutputs; ++channel) {
        if (channel < outputPositions.size()) {
            physicalOutputs[static_cast<std::size_t>(outputPositions[channel])] =
                outputChannelData[channel];
        } else if (outputChannelData[channel] != nullptr) {
            // JUCE passed more outputs than are active; each one has to be written.
            clearSamples(outputChannelData[channel], numSamples);
        }
    }

    renderer->process(physicalInputs, physicalOutputs, numSamples);
    fade->scale(physicalOutputs, numSamples, rampLength);
}

void DeviceCallback::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    setChannels(device->getInputChannelNames().size(), device->getActiveInputChannels(),
                device->getOutputChannelNames().size(), device->getActiveOutputChannels());
    rampLength = static_cast<int>(
        std::clamp(std::lround(fadeLengthMilliseconds * device->getCurrentSampleRate() / 1000.0),
                   0L, static_cast<long>(rampLengthLimit)));
    // A new ramp starts at 0.
    fade = std::make_unique<LevelRamp>();
    fade->setTarget(1.0f);
    started = true;
}

void DeviceCallback::audioDeviceStopped() {}

bool DeviceCallback::takeStart() { return started.exchange(false); }

void DeviceCallback::fadeOut() { fade->setTarget(0.0f); }

bool DeviceCallback::hasFadedOut() const { return rampLength == 0 || fade->hasReachedTarget(); }

} // namespace daw
