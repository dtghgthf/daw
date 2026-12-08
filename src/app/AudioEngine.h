// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioDevice.h"
#include "app/DeviceCallback.h"
#include "app/EngineConfig.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>

#include <memory>
#include <optional>
#include <vector>

namespace daw {

// Owns the audio device and the graph it plays. All methods run on the message thread, which is
// the control thread of the graph.
class AudioEngine final {
public:
    // events receives what happens to the device without being asked, after the graph has
    // followed it.
    AudioEngine(const EngineConfig& config,
                std::vector<std::unique_ptr<juce::AudioIODeviceType>> deviceTypes,
                DeviceEvents events);
    // Stops the device before the graph and the renderer are deleted.
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;
    AudioEngine(AudioEngine&&) = delete;
    AudioEngine& operator=(AudioEngine&&) = delete;

    // Opens the system's default devices with all their channels.
    DeviceStatus openDefaultDevice();
    // Opens the chosen device; the graph follows its channels and block size.
    DeviceStatus open(const DeviceChoice& choice);

    [[nodiscard]] AudioDevice& devices();

    // The graph the device plays, for the mixer, which edits it on the same thread.
    [[nodiscard]] Graph& audioGraph();

    // Sends a change message after a device was opened or failed to open, after the graph has
    // followed a restart of the device, and with every device event.
    [[nodiscard]] juce::ChangeBroadcaster& deviceChanges();

    // The output channel of the hardware input node for hardware input `input`.
    [[nodiscard]] OutputChannel hardwareInput(int input) const;
    // Whether source feeds hardware output `output`.
    [[nodiscard]] bool isConnected(OutputChannel source, int output) const;
    // Connects or disconnects source and hardware output `output` and commits at once.
    [[nodiscard]] GraphResult setConnected(OutputChannel source, int output, bool connected);
    // The level of the connection from source to hardware output `output` in decibels, or nothing
    // if they aren't connected. Minus infinity is silence.
    [[nodiscard]] std::optional<double> levelDecibels(OutputChannel source, int output) const;
    // Sets the level of a connection in decibels; it takes effect at once.
    [[nodiscard]] GraphResult setLevelDecibels(OutputChannel source, int output, double decibels);

    // One name per channel of the hardware nodes: every physical channel of the open device, up to
    // channelLimit. Empty while no device is open. Not const because JUCE's device doesn't mark
    // its getters const.
    [[nodiscard]] juce::StringArray inputNames();
    [[nodiscard]] juce::StringArray outputNames();

private:
    // If the device started since the last call, the graph takes its channel counts, block size
    // and sample rate.
    void followDevice();
    void deviceEvent(DeviceEvent event);
    [[nodiscard]] std::optional<ConnectionId> connectionId(OutputChannel source, int output) const;

    // Declared in this order so that they are deleted in the opposite one: the device first, the
    // renderer last.
    GraphRenderer renderer;
    Graph graph;
    DeviceCallback callback;
    DeviceEvents events;
    AudioDevice device;
    juce::ChangeBroadcaster changes;
    double rampMilliseconds;
    juce::TimedCallback timer{[this] {
        device.reopenIfStopped();
        followDevice();
        graph.removeFadedOut();
        renderer.collectRetiredPlans();
    }};
};

} // namespace daw
