// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AudioEngine.h"

#include "engine/EngineLimits.h"

#include <cmath>

namespace daw {

namespace {

// How often connections that have faded out are removed, and plans the audio thread no longer uses
// are deleted, and removed nodes with them. Both are cheap; the interval decides how long a
// disconnected connection stays in the plan after its fade and how long that memory stays in use.
constexpr int collectionIntervalMs = 100;

juce::StringArray limited(juce::StringArray names) {
    names.removeRange(channelLimit, names.size() - channelLimit);
    return names;
}

} // namespace

AudioEngine::AudioEngine(const EngineConfig& config)
    : graph({.hardwareInputs = 0, .hardwareOutputs = 0, .maxBlockSize = 1, .rampLength = 0},
            renderer),
      callback(renderer), rampMilliseconds(config.rampMilliseconds) {
    deviceManager.addChangeListener(this);
    deviceManager.addAudioCallback(&callback);
    collection.startTimer(collectionIntervalMs);
}

AudioEngine::~AudioEngine() {
    collection.stopTimer();
    deviceManager.removeChangeListener(this);
    // Returns only when the audio thread has left the callback for good.
    deviceManager.removeAudioCallback(&callback);
    deviceManager.closeAudioDevice();
}

juce::String AudioEngine::openDefaultDevice() {
    return deviceManager.initialise(channelLimit, channelLimit, nullptr, true);
}

juce::AudioDeviceManager& AudioEngine::devices() { return deviceManager; }

juce::ChangeBroadcaster& AudioEngine::deviceChanges() { return changes; }

bool AudioEngine::isConnected(int input, int output) const {
    return graph.isConnected({.node = graph.hardwareInputNode(), .channel = input},
                             {.node = graph.hardwareOutputNode(), .channel = output});
}

GraphResult AudioEngine::setConnected(int input, int output, bool connected) {
    const OutputChannel source{.node = graph.hardwareInputNode(), .channel = input};
    const InputChannel destination{.node = graph.hardwareOutputNode(), .channel = output};
    const GraphResult result =
        connected ? graph.connect(source, destination) : graph.disconnect(source, destination);
    return result == GraphResult::ok ? graph.commit() : result;
}

juce::StringArray AudioEngine::inputNames() {
    juce::AudioIODevice* const device = deviceManager.getCurrentAudioDevice();
    return device != nullptr ? limited(device->getInputChannelNames()) : juce::StringArray();
}

juce::StringArray AudioEngine::outputNames() {
    juce::AudioIODevice* const device = deviceManager.getCurrentAudioDevice();
    return device != nullptr ? limited(device->getOutputChannelNames()) : juce::StringArray();
}

void AudioEngine::changeListenerCallback([[maybe_unused]] juce::ChangeBroadcaster* source) {
    // Until the new plan arrives, the renderer plays the old one, which copes with other channel
    // counts and block sizes.
    juce::AudioIODevice* const device = deviceManager.getCurrentAudioDevice();
    const double sampleRate = device != nullptr ? device->getCurrentSampleRate() : 0.0;
    graph.changeSettings(
        {.hardwareInputs = inputNames().size(),
         .hardwareOutputs = outputNames().size(),
         .maxBlockSize = device != nullptr ? device->getCurrentBufferSizeSamples() : 1,
         .rampLength = static_cast<int>(std::lround(rampMilliseconds * sampleRate / 1000.0))});

    // Routing edits are committed at once, so only the settings are pending and can't form a
    // cycle.
    [[maybe_unused]] const GraphResult result = graph.commit();
    changes.sendChangeMessage();
}

} // namespace daw
