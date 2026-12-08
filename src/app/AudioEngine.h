// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/DeviceCallback.h"
#include "app/EngineConfig.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>

#include <optional>

namespace daw {

// Owns the audio device and the graph it plays. All methods run on the message thread, which is
// the control thread of the graph.
class AudioEngine final : private juce::ChangeListener {
public:
    explicit AudioEngine(const EngineConfig& config);
    // Stops the device callback before the graph and the renderer are deleted.
    ~AudioEngine() override;

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;
    AudioEngine(AudioEngine&&) = delete;
    AudioEngine& operator=(AudioEngine&&) = delete;

    // Opens the system's default device with all its channels. Returns JUCE's error message, or
    // an empty string on success.
    [[nodiscard]] juce::String openDefaultDevice();

    [[nodiscard]] juce::AudioDeviceManager& devices();

    // Sends a change message after the graph has followed a change of device.
    [[nodiscard]] juce::ChangeBroadcaster& deviceChanges();

    // Whether hardware input `input` feeds hardware output `output`.
    [[nodiscard]] bool isConnected(int input, int output) const;
    // Connects or disconnects hardware input `input` and hardware output `output` and commits at
    // once.
    [[nodiscard]] GraphResult setConnected(int input, int output, bool connected);
    // The level of the connection from hardware input `input` to hardware output `output` in
    // decibels, or nothing if they aren't connected. Minus infinity is silence.
    [[nodiscard]] std::optional<double> levelDecibels(int input, int output) const;
    // Sets the level of a connection in decibels; it takes effect at once.
    [[nodiscard]] GraphResult setLevelDecibels(int input, int output, double decibels);

    // One name per channel of the hardware nodes: every physical channel of the current device, up
    // to channelLimit. Not const because JUCE's device doesn't mark its getters const.
    [[nodiscard]] juce::StringArray inputNames();
    [[nodiscard]] juce::StringArray outputNames();

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    [[nodiscard]] std::optional<ConnectionId> connectionId(int input, int output) const;

    // Declared in this order so that they are deleted in the opposite one: the device first, the
    // renderer last.
    GraphRenderer renderer;
    Graph graph;
    DeviceCallback callback;
    juce::AudioDeviceManager deviceManager;
    juce::ChangeBroadcaster changes;
    double rampMilliseconds;
    juce::TimedCallback collection{[this] {
        graph.removeSilentConnections();
        renderer.collectRetiredPlans();
    }};
};

} // namespace daw
