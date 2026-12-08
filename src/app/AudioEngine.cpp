// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AudioEngine.h"

#include <cmath>
#include <limits>
#include <utility>

namespace daw {

namespace {

// How often a device that stopped by itself is opened again, the graph follows a restart of the
// device, connections that have faded out are removed, and plans the audio thread no longer uses
// are deleted, and removed nodes with them. All are cheap; the interval decides how long a
// disconnected connection stays in the plan after its fade and how long that memory stays in use.
constexpr int timerIntervalMs = 100;

} // namespace

AudioEngine::AudioEngine(const EngineConfig& config,
                         std::vector<std::unique_ptr<juce::AudioIODeviceType>> deviceTypes,
                         DeviceEvents deviceEvents)
    : graph({.hardwareInputs = 0, .hardwareOutputs = 0, .maxBlockSize = 1, .rampLength = 0},
            renderer),
      callback(renderer, config.rampMilliseconds), events(std::move(deviceEvents)),
      device(std::move(deviceTypes), callback, [this](DeviceEvent event) { deviceEvent(event); }),
      rampMilliseconds(config.rampMilliseconds) {
    timer.startTimer(timerIntervalMs);
}

AudioEngine::~AudioEngine() {
    timer.stopTimer();
    device.close();
}

DeviceStatus AudioEngine::openDefaultDevice() { return open(device.defaultChoice()); }

DeviceStatus AudioEngine::open(const DeviceChoice& choice) {
    const DeviceStatus status = device.open(choice);
    followDevice();
    changes.sendChangeMessage();
    return status;
}

AudioDevice& AudioEngine::devices() { return device; }

Graph& AudioEngine::audioGraph() { return graph; }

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

std::optional<double> AudioEngine::levelDecibels(int input, int output) const {
    const std::optional<ConnectionId> id = connectionId(input, output);
    const std::optional<float> level = id ? graph.level(*id) : std::nullopt;
    if (!level)
        return std::nullopt;

    return static_cast<double>(
        juce::Decibels::gainToDecibels(*level, -std::numeric_limits<float>::infinity()));
}

GraphResult AudioEngine::setLevelDecibels(int input, int output, double decibels) {
    const std::optional<ConnectionId> id = connectionId(input, output);
    if (!id)
        return GraphResult::notConnected;

    return graph.setLevel(*id, static_cast<float>(std::pow(10.0, decibels / 20.0)));
}

void AudioEngine::deviceEvent(DeviceEvent event) {
    followDevice();
    changes.sendChangeMessage();
    if (events)
        events(event);
}

std::optional<ConnectionId> AudioEngine::connectionId(int input, int output) const {
    return graph.connectionId({.node = graph.hardwareInputNode(), .channel = input},
                              {.node = graph.hardwareOutputNode(), .channel = output});
}

juce::StringArray AudioEngine::inputNames() {
    return device.status() == DeviceStatus::open ? device.inputChannelNames() : juce::StringArray();
}

juce::StringArray AudioEngine::outputNames() {
    return device.status() == DeviceStatus::open ? device.outputChannelNames()
                                                 : juce::StringArray();
}

void AudioEngine::followDevice() {
    if (!callback.takeStart())
        return;

    // Until the new plan arrives, the renderer plays the old one, which copes with other channel
    // counts and block sizes.
    const DeviceChoice current = device.choice();
    graph.changeSettings({.hardwareInputs = inputNames().size(),
                          .hardwareOutputs = outputNames().size(),
                          .maxBlockSize = current.blockSize,
                          .rampLength = static_cast<int>(
                              std::lround(rampMilliseconds * current.sampleRate / 1000.0))});

    // Routing edits are committed at once, so only the settings are pending and can't form a
    // cycle.
    [[maybe_unused]] const GraphResult result = graph.commit();
    changes.sendChangeMessage();
}

} // namespace daw
