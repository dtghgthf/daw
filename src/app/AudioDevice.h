// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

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

// Opens and closes the audio device with JUCE's device types, without JUCE's AudioDeviceManager,
// whose audio callback locks and allocates (docs/architecture.md, section The audio device). Input
// and output can be different devices of one type. All methods run on the message thread.
class AudioDevice final {
public:
    // The callback receives the audio of every device this object opens.
    AudioDevice(std::vector<std::unique_ptr<juce::AudioIODeviceType>> deviceTypes,
                juce::AudioIODeviceCallback& deviceCallback);
    // Stops the device before it is closed.
    ~AudioDevice();

    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;
    AudioDevice(AudioDevice&&) = delete;
    AudioDevice& operator=(AudioDevice&&) = delete;

    // The default input and output of the first type that has devices, with all channels and the
    // devices' own sample rate and block size.
    [[nodiscard]] DeviceChoice defaultChoice() const;
    // The same for the given type.
    [[nodiscard]] DeviceChoice defaultChoice(const juce::String& type) const;

    // Stops the current device and opens the chosen one. The device object stays when only the
    // sample rate, the block size or the channels change.
    DeviceStatus open(const DeviceChoice& choice);
    // Stops and closes the device. The choice stays.
    void close();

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
    [[nodiscard]] juce::AudioIODeviceType* findType(const juce::String& name) const;
    void stop();

    std::vector<std::unique_ptr<juce::AudioIODeviceType>> types;
    juce::AudioIODeviceCallback* callback;
    std::unique_ptr<juce::AudioIODevice> device;
    DeviceChoice chosen;
    DeviceStatus currentStatus = DeviceStatus::closed;
    juce::String errorText;
};

} // namespace daw
