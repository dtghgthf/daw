// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AudioDevice.h"

#include "engine/EngineLimits.h"

#include <utility>

namespace daw {

namespace {

juce::BigInteger allChannels() {
    juce::BigInteger channels;
    channels.setRange(0, channelLimit, true);
    return channels;
}

// Leaves out the positions at or above count.
juce::BigInteger below(juce::BigInteger channels, int count) {
    const int highest = channels.getHighestBit();
    if (highest >= count)
        channels.setRange(count, highest + 1 - count, false);
    return channels;
}

// The longest wait for the fade-out before a stop, so that a device that has stopped calling back
// without saying so doesn't hold the application. A fade longer than about 90 ms is cut short.
constexpr juce::uint32 fadeOutTimeoutMs = 100;

juce::StringArray limited(juce::StringArray names) {
    names.removeRange(channelLimit, names.size() - channelLimit);
    return names;
}

} // namespace

AudioDevice::AudioDevice(std::vector<std::unique_ptr<juce::AudioIODeviceType>> deviceTypes,
                         DeviceCallback& deviceCallback, DeviceEvents deviceEvents)
    : types(std::move(deviceTypes)), callback(&deviceCallback), events(std::move(deviceEvents)) {
    for (const auto& type : types) {
        type->scanForDevices();
        type->addListener(this);
    }
}

AudioDevice::~AudioDevice() {
    for (const auto& type : types)
        type->removeListener(this);
    close();
}

DeviceChoice AudioDevice::defaultChoice() const {
    for (const auto& type : types) {
        if (!type->getDeviceNames(true).isEmpty() || !type->getDeviceNames(false).isEmpty())
            return defaultChoice(type->getTypeName());
    }
    return {};
}

DeviceChoice AudioDevice::defaultChoice(const juce::String& type) const {
    const juce::AudioIODeviceType* const found = findType(type);
    if (found == nullptr)
        return {};

    // StringArray returns an empty string for an index out of range, such as -1.
    return {.type = type,
            .input = found->getDeviceNames(true)[found->getDefaultDeviceIndex(true)],
            .output = found->getDeviceNames(false)[found->getDefaultDeviceIndex(false)],
            .inputChannels = allChannels(),
            .outputChannels = allChannels()};
}

DeviceStatus AudioDevice::open(const DeviceChoice& choice) {
    const bool sameDevice = device != nullptr && choice.type == chosen.type &&
                            choice.input == chosen.input && choice.output == chosen.output;
    stop(true);
    if (!sameDevice)
        device = nullptr;
    chosen = choice;
    errorText.clear();

    if (device == nullptr) {
        juce::AudioIODeviceType* const type = findType(choice.type);
        if (type == nullptr || (choice.input.isEmpty() && choice.output.isEmpty())) {
            currentStatus = DeviceStatus::closed;
            return currentStatus;
        }
        if (missingDevices().isEmpty())
            device.reset(type->createDevice(choice.output, choice.input));
        if (device == nullptr) {
            currentStatus = DeviceStatus::lost;
            return currentStatus;
        }
    }

    chosen.inputChannels = below(choice.inputChannels, device->getInputChannelNames().size());
    chosen.outputChannels = below(choice.outputChannels, device->getOutputChannelNames().size());
    errorText = device->open(chosen.inputChannels, chosen.outputChannels, chosen.sampleRate,
                             chosen.blockSize);
    if (errorText.isEmpty()) {
        device->start(callback);
        if (!device->isPlaying())
            errorText = device->getLastError();
    }
    if (!device->isPlaying()) {
        device->close();
        currentStatus = DeviceStatus::failed;
        return currentStatus;
    }

    chosen.sampleRate = device->getCurrentSampleRate();
    chosen.blockSize = device->getCurrentBufferSizeSamples();
    currentStatus = DeviceStatus::open;
    return currentStatus;
}

void AudioDevice::close() {
    stop(true);
    device = nullptr;
    errorText.clear();
    currentStatus = DeviceStatus::closed;
}

void AudioDevice::reopenIfStopped() {
    if (currentStatus != DeviceStatus::open || device->isPlaying())
        return;
    // The last choice holds the values the device ran with, not the ones it failed to restart at.
    open(chosen);
    events(DeviceEvent::reopened);
}

void AudioDevice::audioDeviceListChanged() {
    const bool complete = missingDevices().isEmpty();
    if (currentStatus == DeviceStatus::lost && complete) {
        open(chosen);
        events(DeviceEvent::reopened);
    } else if (currentStatus != DeviceStatus::lost && currentStatus != DeviceStatus::closed &&
               !complete) {
        chosen = choice();
        stop(false);
        device = nullptr;
        errorText.clear();
        currentStatus = DeviceStatus::lost;
        events(DeviceEvent::lost);
    } else {
        events(DeviceEvent::listChanged);
    }
}

DeviceChoice AudioDevice::choice() {
    DeviceChoice result = chosen;
    if (currentStatus == DeviceStatus::open) {
        result.sampleRate = device->getCurrentSampleRate();
        result.blockSize = device->getCurrentBufferSizeSamples();
        result.inputChannels = device->getActiveInputChannels();
        result.outputChannels = device->getActiveOutputChannels();
    }
    return result;
}

juce::StringArray AudioDevice::missingDevices() const {
    juce::StringArray missing;
    if (chosen.input.isNotEmpty() && !deviceNames(chosen.type, true).contains(chosen.input))
        missing.add(chosen.input);
    if (chosen.output.isNotEmpty() && !deviceNames(chosen.type, false).contains(chosen.output))
        missing.addIfNotAlreadyThere(chosen.output);
    return missing;
}

juce::StringArray AudioDevice::typeNames() const {
    juce::StringArray names;
    for (const auto& type : types)
        names.add(type->getTypeName());
    return names;
}

juce::StringArray AudioDevice::deviceNames(const juce::String& type, bool inputs) const {
    const juce::AudioIODeviceType* const found = findType(type);
    return found != nullptr ? found->getDeviceNames(inputs) : juce::StringArray();
}

juce::Array<double> AudioDevice::sampleRates() {
    return device != nullptr ? device->getAvailableSampleRates() : juce::Array<double>();
}

juce::Array<int> AudioDevice::blockSizes() {
    return device != nullptr ? device->getAvailableBufferSizes() : juce::Array<int>();
}

juce::StringArray AudioDevice::inputChannelNames() {
    return device != nullptr ? limited(device->getInputChannelNames()) : juce::StringArray();
}

juce::StringArray AudioDevice::outputChannelNames() {
    return device != nullptr ? limited(device->getOutputChannelNames()) : juce::StringArray();
}

juce::AudioIODeviceType* AudioDevice::findType(const juce::String& name) const {
    for (const auto& type : types) {
        if (type->getTypeName() == name)
            return type.get();
    }
    return nullptr;
}

void AudioDevice::stop(bool fadeFirst) {
    if (device == nullptr)
        return;
    if (fadeFirst && device->isPlaying())
        fadeOut();
    // Returns only when the audio thread has left the callback for good.
    device->stop();
    device->close();
}

void AudioDevice::fadeOut() {
    callback->fadeOut();
    const juce::uint32 end = juce::Time::getMillisecondCounter() + fadeOutTimeoutMs;
    while (!callback->hasFadedOut() && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep(1);
}

} // namespace daw
