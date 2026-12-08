// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/TestDevice.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace daw::test {

namespace {

juce::StringArray numberedNames(const juce::String& prefix, int count) {
    juce::StringArray names;
    for (int channel = 1; channel <= count; ++channel)
        names.add(prefix + juce::String(channel));
    return names;
}

juce::BigInteger below(juce::BigInteger channels, int count) {
    const int highest = channels.getHighestBit();
    if (highest >= count)
        channels.setRange(count, highest + 1 - count, false);
    return channels;
}

} // namespace

TestDevice::TestDevice(TestDeviceType& owner, const juce::String& outputName,
                       const juce::String& inputName, int numInputs, int numOutputs)
    : juce::AudioIODevice(outputName.isNotEmpty() ? outputName : inputName, owner.getTypeName()),
      type(&owner), inputCount(numInputs), outputCount(numOutputs) {
    type->created(*this);
}

TestDevice::~TestDevice() {
    if (callback != nullptr)
        type->record(getName() + " deleted while playing");
    type->record(getName() + " delete");
    type->deleted(*this);
}

bool TestDevice::process(const juce::AudioBuffer<float>& input, juce::AudioBuffer<float>& output) {
    const std::scoped_lock lock(callbackLock);
    if (callback == nullptr)
        return false;

    const int numSamples = input.getNumSamples();
    std::vector<const float*> inputs;
    for (int channel = 0; channel < inputCount; ++channel) {
        if (activeInputs[channel])
            inputs.push_back(input.getReadPointer(channel));
    }
    juce::AudioBuffer<float> packed(activeOutputs.countNumberOfSetBits(), numSamples);
    packed.clear();

    callback->audioDeviceIOCallbackWithContext(inputs.data(), static_cast<int>(inputs.size()),
                                               packed.getArrayOfWritePointers(),
                                               packed.getNumChannels(), numSamples, {});

    output.clear();
    int packedChannel = 0;
    for (int channel = 0; channel < outputCount; ++channel) {
        if (activeOutputs[channel])
            output.copyFrom(channel, 0, packed, packedChannel++, 0, numSamples);
    }
    lastLevel = 0.0f;
    for (int channel = 0; channel < outputCount; ++channel)
        lastLevel = std::max(lastLevel, std::abs(output.getSample(channel, numSamples - 1)));
    return true;
}

void TestDevice::stopByItself() {
    const std::scoped_lock lock(callbackLock);
    type->record(getName() + " stopped by itself");
    std::exchange(callback, nullptr)->audioDeviceStopped();
}

float TestDevice::levelAtLastStop() const {
    const std::scoped_lock lock(callbackLock);
    return stopLevel;
}

juce::StringArray TestDevice::getOutputChannelNames() { return numberedNames("Out ", outputCount); }

juce::StringArray TestDevice::getInputChannelNames() { return numberedNames("In ", inputCount); }

juce::Array<double> TestDevice::getAvailableSampleRates() { return {44100.0, 48000.0, 96000.0}; }

juce::Array<int> TestDevice::getAvailableBufferSizes() { return {64, 128, 256, 512}; }

int TestDevice::getDefaultBufferSize() { return 256; }

juce::String TestDevice::open(const juce::BigInteger& inputChannels,
                              const juce::BigInteger& outputChannels, double newSampleRate,
                              int bufferSizeSamples) {
    type->record(getName() + " open");
    if (newSampleRate > 0.0 && !getAvailableSampleRates().contains(newSampleRate)) {
        lastError = "Unsupported sample rate";
        return lastError;
    }
    lastError.clear();
    activeInputs = below(inputChannels, inputCount);
    activeOutputs = below(outputChannels, outputCount);
    if (newSampleRate > 0.0)
        sampleRate = newSampleRate;
    blockSize = bufferSizeSamples > 0 ? bufferSizeSamples : getDefaultBufferSize();
    opened = true;
    return {};
}

void TestDevice::close() {
    const std::scoped_lock lock(callbackLock);
    if (callback != nullptr)
        type->record(getName() + " closed while playing");
    type->record(getName() + " close");
    opened = false;
}

bool TestDevice::isOpen() { return opened; }

void TestDevice::start(juce::AudioIODeviceCallback* newCallback) {
    if (!opened || newCallback == nullptr)
        return;
    type->record(getName() + " start");
    const std::scoped_lock lock(callbackLock);
    newCallback->audioDeviceAboutToStart(this);
    callback = newCallback;
}

void TestDevice::stop() {
    const std::scoped_lock lock(callbackLock);
    if (callback == nullptr)
        return;
    type->record(getName() + " stop");
    stopLevel = lastLevel;
    std::exchange(callback, nullptr)->audioDeviceStopped();
}

bool TestDevice::isPlaying() {
    const std::scoped_lock lock(callbackLock);
    return callback != nullptr;
}

juce::String TestDevice::getLastError() { return lastError; }

int TestDevice::getCurrentBufferSizeSamples() { return blockSize; }

double TestDevice::getCurrentSampleRate() { return sampleRate; }

int TestDevice::getCurrentBitDepth() { return 32; }

juce::BigInteger TestDevice::getActiveOutputChannels() const { return activeOutputs; }

juce::BigInteger TestDevice::getActiveInputChannels() const { return activeInputs; }

int TestDevice::getOutputLatencyInSamples() { return 0; }

int TestDevice::getInputLatencyInSamples() { return 0; }

TestDeviceType::TestDeviceType() : juce::AudioIODeviceType("Test") {}

void TestDeviceType::addDevice(const juce::String& name, int numInputs, int numOutputs) {
    order.addIfNotAlreadyThere(name);
    devices[name] = {.inputs = numInputs, .outputs = numOutputs};
}

void TestDeviceType::removeDevice(const juce::String& name) {
    order.removeString(name);
    devices.erase(name);
}

void TestDeviceType::deleted(const TestDevice& deleted) {
    if (newest == &deleted)
        newest = nullptr;
}

void TestDeviceType::announceChanges() { callDeviceChangeListeners(); }

void TestDeviceType::scanForDevices() {}

juce::StringArray TestDeviceType::getDeviceNames(bool wantInputNames) const {
    juce::StringArray names;
    for (const juce::String& name : order) {
        const Channels& channels = devices.at(name);
        if ((wantInputNames ? channels.inputs : channels.outputs) > 0)
            names.add(name);
    }
    return names;
}

int TestDeviceType::getDefaultDeviceIndex([[maybe_unused]] bool forInput) const { return 0; }

int TestDeviceType::getIndexOfDevice(juce::AudioIODevice* audioDevice, bool asInput) const {
    return getDeviceNames(asInput).indexOf(audioDevice->getName());
}

bool TestDeviceType::hasSeparateInputsAndOutputs() const { return true; }

juce::AudioIODevice* TestDeviceType::createDevice(const juce::String& outputDeviceName,
                                                  const juce::String& inputDeviceName) {
    const auto input = devices.find(inputDeviceName);
    const auto output = devices.find(outputDeviceName);
    if (input == devices.end() && output == devices.end())
        return nullptr;
    // The caller takes ownership.
    return std::make_unique<TestDevice>(*this, outputDeviceName, inputDeviceName,
                                        input != devices.end() ? input->second.inputs : 0,
                                        output != devices.end() ? output->second.outputs : 0)
        .release();
}

std::vector<std::unique_ptr<juce::AudioIODeviceType>>
typesWith(std::unique_ptr<TestDeviceType> type) {
    std::vector<std::unique_ptr<juce::AudioIODeviceType>> types;
    types.push_back(std::move(type));
    return types;
}

} // namespace daw::test
