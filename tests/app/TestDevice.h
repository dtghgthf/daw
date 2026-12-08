// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace daw::test {

class TestDeviceType;

// An audio device that calls its callback only when a test asks it to, with the active channels
// packed one after the other as JUCE's devices pass them. It offers 44.1, 48 and 96 kHz, runs at
// 48 kHz unless asked otherwise, and offers block sizes from 64 to 512 with 256 as the default.
// Like JUCE's devices, it doesn't return from stop() while a callback runs, so a test thread can
// play it.
class TestDevice final : public juce::AudioIODevice {
public:
    TestDevice(TestDeviceType& owner, const juce::String& outputName, const juce::String& inputName,
               int numInputs, int numOutputs);
    ~TestDevice() override;

    TestDevice(const TestDevice&) = delete;
    TestDevice& operator=(const TestDevice&) = delete;
    TestDevice(TestDevice&&) = delete;
    TestDevice& operator=(TestDevice&&) = delete;

    // Plays one block: input holds one channel per physical input, output receives one per
    // physical output, inactive outputs silent. Returns false without calling back if the device
    // isn't playing.
    bool process(const juce::AudioBuffer<float>& input, juce::AudioBuffer<float>& output);
    // Stops as a device does that can't start again after the system changed it: the callback is
    // told, and nobody else.
    void stopByItself();
    // The largest magnitude among the last samples of the output channels in the last block
    // played before the latest stop.
    [[nodiscard]] float levelAtLastStop() const;

    juce::StringArray getOutputChannelNames() override;
    juce::StringArray getInputChannelNames() override;
    juce::Array<double> getAvailableSampleRates() override;
    juce::Array<int> getAvailableBufferSizes() override;
    int getDefaultBufferSize() override;
    juce::String open(const juce::BigInteger& inputChannels, const juce::BigInteger& outputChannels,
                      double sampleRate, int bufferSizeSamples) override;
    void close() override;
    bool isOpen() override;
    void start(juce::AudioIODeviceCallback* newCallback) override;
    void stop() override;
    bool isPlaying() override;
    juce::String getLastError() override;
    int getCurrentBufferSizeSamples() override;
    double getCurrentSampleRate() override;
    int getCurrentBitDepth() override;
    [[nodiscard]] juce::BigInteger getActiveOutputChannels() const override;
    [[nodiscard]] juce::BigInteger getActiveInputChannels() const override;
    int getOutputLatencyInSamples() override;
    int getInputLatencyInSamples() override;

private:
    TestDeviceType* type;
    int inputCount;
    int outputCount;
    juce::BigInteger activeInputs;
    juce::BigInteger activeOutputs;
    double sampleRate = 48000.0;
    int blockSize = 256;
    bool opened = false;
    // Held while the callback is called and while it is set or cleared.
    mutable std::mutex callbackLock;
    juce::AudioIODeviceCallback* callback = nullptr;
    float lastLevel = 0.0f;
    float stopLevel = 0.0f;
    juce::String lastError;
};

// A device type whose devices a test adds and removes. It records what happens to its devices in
// events, such as "Interface open", "Interface start", "Interface stop", "Interface close" and
// "Interface delete", named after the output device or, without one, the input device.
class TestDeviceType final : public juce::AudioIODeviceType {
public:
    TestDeviceType();

    // A device without inputs isn't in the list of inputs, one without outputs not in the list of
    // outputs. The first device in each list is the default.
    void addDevice(const juce::String& name, int numInputs, int numOutputs);
    void removeDevice(const juce::String& name);
    // Tells the listeners that the list changed, as a type does when the system's list changes.
    void announceChanges();

    void scanForDevices() override;
    juce::StringArray getDeviceNames(bool wantInputNames) const override;
    int getDefaultDeviceIndex(bool forInput) const override;
    int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override;
    bool hasSeparateInputsAndOutputs() const override;
    juce::AudioIODevice* createDevice(const juce::String& outputDeviceName,
                                      const juce::String& inputDeviceName) override;

    // The newest device this type created that still exists, or null.
    [[nodiscard]] TestDevice* device() const { return newest; }
    [[nodiscard]] const juce::StringArray& events() const { return log; }

    // For the devices of this type.
    void record(const juce::String& event) { log.add(event); }
    void created(TestDevice& created) { newest = &created; }
    void deleted(const TestDevice& deleted);

private:
    struct Channels {
        int inputs = 0;
        int outputs = 0;
    };

    juce::StringArray order;
    std::map<juce::String, Channels> devices;
    TestDevice* newest = nullptr;
    juce::StringArray log;
};

// A list with one test device type, as AudioDevice and AudioEngine take it.
std::vector<std::unique_ptr<juce::AudioIODeviceType>>
typesWith(std::unique_ptr<TestDeviceType> type);

} // namespace daw::test
