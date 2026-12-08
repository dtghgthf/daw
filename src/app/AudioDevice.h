// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/DeviceCallback.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw {

// What the user chose for the audio device.
struct DeviceChoice {
    // The name of a device type, such as "CoreAudio".
    juce::String type;
    // Device names as the type lists them, empty for none.
    juce::String input;
    juce::String output;
    // 0 takes the device's own sample rate and its default block size.
    double sampleRate = 0.0;
    int blockSize = 0;
    // The active channels by physical position. Positions the device doesn't have are left out
    // when it opens.
    juce::BigInteger inputChannels;
    juce::BigInteger outputChannels;
};

enum class DeviceStatus {
    // Nothing is chosen, or the device was closed.
    closed,
    // The device runs and calls the callback.
    open,
    // The device couldn't be opened or started; error() says why.
    failed,
    // A chosen device isn't in the list of its type.
    lost,
};

// What happened to the device without being asked.
enum class DeviceEvent {
    // The list of devices changed; the chosen ones are as present or missing as before.
    listChanged,
    // A chosen device left the list. The device is closed, the choice stays.
    lost,
    // The device was opened again after it came back or stopped by itself. status() tells whether
    // it runs.
    reopened,
};

using DeviceEvents = std::function<void(DeviceEvent)>;

// Opens and closes the audio device with JUCE's device types, without JUCE's AudioDeviceManager,
// whose audio callback locks and allocates (docs/architecture.md, section The audio device). Input
// and output can be different devices of one type. A chosen device that leaves the list is closed
// and opened again with the same choice when it comes back. All methods run on the message thread.
class AudioDevice final : private juce::AudioIODeviceType::Listener {
public:
    // The callback receives the audio of every device this object opens. events receives what
    // happens to the device without being asked.
    AudioDevice(std::vector<std::unique_ptr<juce::AudioIODeviceType>> deviceTypes,
                DeviceCallback& deviceCallback, DeviceEvents deviceEvents);
    // Fades the device out and stops it before it is closed.
    ~AudioDevice() override;

    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;
    AudioDevice(AudioDevice&&) = delete;
    AudioDevice& operator=(AudioDevice&&) = delete;

    // The default input and output of the first type that has devices, with all channels and the
    // devices' own sample rate and block size.
    [[nodiscard]] DeviceChoice defaultChoice() const;
    // The same for the given type.
    [[nodiscard]] DeviceChoice defaultChoice(const juce::String& type) const;

    // Fades the current device out, stops it and opens the chosen one. The device object stays
    // when only the sample rate, the block size or the channels change.
    DeviceStatus open(const DeviceChoice& choice);
    // Fades the device out, stops and closes it. The choice stays.
    void close();
    // Opens the device again with the last choice if it stopped by itself, as when the system
    // changed its sample rate and it couldn't start again. JUCE doesn't report every such stop,
    // so the owner calls this regularly.
    void reopenIfStopped();

    [[nodiscard]] DeviceStatus status() const { return currentStatus; }
    // JUCE's message while the status is failed.
    [[nodiscard]] const juce::String& error() const { return errorText; }
    // The last choice. While the device is open, sample rate, block size and channels are the ones
    // it runs with, which can differ from the choice when the system changes them. Not const
    // because JUCE's device doesn't mark its getters const.
    [[nodiscard]] DeviceChoice choice();

    // The chosen devices that aren't in the list of their type, the input first.
    [[nodiscard]] juce::StringArray missingDevices() const;

    [[nodiscard]] juce::StringArray typeNames() const;
    [[nodiscard]] juce::StringArray deviceNames(const juce::String& type, bool inputs) const;
    // The values of the current device, also of one that failed to open, so that another value
    // can be chosen. Empty without a device. At most channelLimit channel names.
    [[nodiscard]] juce::Array<double> sampleRates();
    [[nodiscard]] juce::Array<int> blockSizes();
    [[nodiscard]] juce::StringArray inputChannelNames();
    [[nodiscard]] juce::StringArray outputChannelNames();

private:
    void audioDeviceListChanged() override;
    [[nodiscard]] juce::AudioIODeviceType* findType(const juce::String& name) const;
    // A device that plays fades out first, unless it is lost: it no longer calls back.
    void stop(bool fadeFirst);
    // Waits until the outputs are silent, or at most fadeOutTimeoutMs.
    void fadeOut();

    std::vector<std::unique_ptr<juce::AudioIODeviceType>> types;
    DeviceCallback* callback;
    DeviceEvents events;
    std::unique_ptr<juce::AudioIODevice> device;
    DeviceChoice chosen;
    DeviceStatus currentStatus = DeviceStatus::closed;
    juce::String errorText;
};

} // namespace daw
