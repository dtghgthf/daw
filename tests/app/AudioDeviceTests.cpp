// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AudioDevice.h"
#include "app/AudioEngine.h"
#include "app/EngineConfig.h"
#include "app/TestDevice.h"
#include "engine/GraphTestHelpers.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

namespace daw::test {

namespace {

constexpr int numSamples = 64;

juce::BigInteger bits(std::initializer_list<int> positions) {
    juce::BigInteger result;
    for (const int position : positions)
        result.setBit(position);
    return result;
}

// An engine with a test device type whose devices have 4 inputs and 4 outputs. Levels switch
// without a ramp, so that a connection plays at once. It keeps the device events it receives.
class TestEngine {
public:
    explicit TestEngine(const juce::StringArray& deviceNames) {
        auto owned = std::make_unique<TestDeviceType>();
        testType = owned.get();
        for (const juce::String& name : deviceNames)
            testType->addDevice(name, 4, 4);
        audioEngine = std::make_unique<AudioEngine>(
            EngineConfig{.rampMilliseconds = 0.0}, typesWith(std::move(owned)),
            [events = received.get()](DeviceEvent event) { events->push_back(event); });
    }

    [[nodiscard]] AudioEngine& engine() const { return *audioEngine; }
    [[nodiscard]] TestDeviceType& type() const { return *testType; }
    [[nodiscard]] TestDevice& device() const {
        REQUIRE(testType->device() != nullptr);
        return *testType->device();
    }
    [[nodiscard]] const std::vector<DeviceEvent>& events() const { return *received; }

private:
    const juce::ScopedJuceInitialiser_GUI gui;
    TestDeviceType* testType = nullptr;
    // Outside the object, which tests declare const.
    std::unique_ptr<std::vector<DeviceEvent>> received =
        std::make_unique<std::vector<DeviceEvent>>();
    std::unique_ptr<AudioEngine> audioEngine;
};

// Whether input 0 plays on output 0.
bool playsThrough(const TestEngine& test) {
    const auto input = makeTestSignal(4, numSamples);
    juce::AudioBuffer<float> output(4, numSamples);
    if (!test.device().process(input, output))
        return false;
    juce::AudioBuffer<float> expected(4, numSamples);
    expected.clear();
    expected.copyFrom(0, 0, input, 0, 0, numSamples);
    checkAudio(expected, output);
    return true;
}

} // namespace

TEST_CASE("The default device opens with all channels at its own values", "[app][device]") {
    const TestEngine test({"Interface", "Speakers"});
    REQUIRE(test.engine().openDefaultDevice() == DeviceStatus::open);

    const DeviceChoice choice = test.engine().devices().choice();
    CHECK(choice.type == "Test");
    CHECK(choice.input == "Interface");
    CHECK(choice.output == "Interface");
    CHECK(choice.sampleRate == 48000.0);
    CHECK(choice.blockSize == 256);
    CHECK(choice.inputChannels == bits({0, 1, 2, 3}));
    CHECK(choice.outputChannels == bits({0, 1, 2, 3}));
    CHECK(test.type().events() == juce::StringArray{"Interface open", "Interface start"});
    CHECK(test.engine().inputNames() == juce::StringArray{"In 1", "In 2", "In 3", "In 4"});
}

TEST_CASE("Active channels play at their physical position", "[app][device]") {
    const TestEngine test({"Interface"});
    DeviceChoice choice = test.engine().devices().defaultChoice();
    choice.inputChannels = bits({1, 3});
    choice.outputChannels = bits({0, 2});
    REQUIRE(test.engine().open(choice) == DeviceStatus::open);
    CHECK(test.device().getActiveInputChannels() == bits({1, 3}));
    CHECK(test.device().getActiveOutputChannels() == bits({0, 2}));

    // The hardware nodes keep one channel per physical channel.
    REQUIRE(test.engine().setConnected(3, 2, true) == GraphResult::ok);
    const auto input = makeTestSignal(4, numSamples);
    juce::AudioBuffer<float> output(4, numSamples);
    REQUIRE(test.device().process(input, output));

    juce::AudioBuffer<float> expected(4, numSamples);
    expected.clear();
    expected.copyFrom(2, 0, input, 3, 0, numSamples);
    checkAudio(expected, output);
}

TEST_CASE("A new sample rate and block size keep the device object", "[app][device]") {
    const TestEngine test({"Interface"});
    REQUIRE(test.engine().openDefaultDevice() == DeviceStatus::open);
    const TestDevice* const first = &test.device();

    DeviceChoice choice = test.engine().devices().choice();
    choice.sampleRate = 96000.0;
    choice.blockSize = 64;
    REQUIRE(test.engine().open(choice) == DeviceStatus::open);

    CHECK(test.type().device() == first);
    CHECK(test.device().getCurrentSampleRate() == 96000.0);
    CHECK(test.device().getCurrentBufferSizeSamples() == 64);
    CHECK(test.type().events() == juce::StringArray{"Interface open", "Interface start",
                                                    "Interface stop", "Interface close",
                                                    "Interface open", "Interface start"});
}

TEST_CASE("A device is stopped before it is closed and deleted", "[app][device]") {
    const TestEngine test({"Interface", "Speakers"});
    REQUIRE(test.engine().openDefaultDevice() == DeviceStatus::open);

    DeviceChoice choice = test.engine().devices().choice();
    choice.input.clear();
    choice.output = "Speakers";
    REQUIRE(test.engine().open(choice) == DeviceStatus::open);
    CHECK(test.type().events() == juce::StringArray{"Interface open", "Interface start",
                                                    "Interface stop", "Interface close",
                                                    "Interface delete", "Speakers open",
                                                    "Speakers start"});

    test.engine().devices().close();
    CHECK(test.engine().devices().status() == DeviceStatus::closed);
    CHECK(test.type().device() == nullptr);
    CHECK(test.type().events().joinIntoString(", ").endsWith(
        "Speakers stop, Speakers close, Speakers delete"));
    CHECK(test.engine().inputNames().isEmpty());
}

TEST_CASE("A device that can't be opened reports why and doesn't play", "[app][device]") {
    const TestEngine test({"Interface"});
    DeviceChoice choice = test.engine().devices().defaultChoice();
    choice.sampleRate = 22050.0;

    CHECK(test.engine().open(choice) == DeviceStatus::failed);
    CHECK(test.engine().devices().error() == "Unsupported sample rate");
    CHECK(test.engine().inputNames().isEmpty());
    // The device stays, so that its values can be offered.
    CHECK(test.engine().devices().sampleRates().size() == 3);

    juce::AudioBuffer<float> output(4, numSamples);
    CHECK(!test.device().process(makeTestSignal(4, numSamples), output));
}

TEST_CASE("A chosen device that isn't in the list is lost", "[app][device]") {
    const TestEngine test({"Interface"});
    DeviceChoice choice = test.engine().devices().defaultChoice();
    choice.output = "Speakers";

    CHECK(test.engine().open(choice) == DeviceStatus::lost);
    CHECK(test.engine().devices().missingDevices() == juce::StringArray{"Speakers"});
    CHECK(test.type().device() == nullptr);
}

TEST_CASE("A device that leaves the list is closed and opens again with the same choice",
          "[app][device]") {
    const TestEngine test({"Interface"});
    DeviceChoice choice = test.engine().devices().defaultChoice();
    choice.sampleRate = 96000.0;
    choice.inputChannels = bits({0, 2});
    REQUIRE(test.engine().open(choice) == DeviceStatus::open);
    REQUIRE(test.engine().setConnected(0, 0, true) == GraphResult::ok);

    test.type().removeDevice("Interface");
    test.type().announceChanges();
    CHECK(test.engine().devices().status() == DeviceStatus::lost);
    CHECK(test.engine().devices().missingDevices() == juce::StringArray{"Interface"});
    CHECK(test.type().device() == nullptr);
    CHECK(test.type().events().joinIntoString(", ").endsWith(
        "Interface stop, Interface close, Interface delete"));
    CHECK(test.events() == std::vector{DeviceEvent::lost});

    test.type().addDevice("Interface", 4, 4);
    test.type().announceChanges();
    CHECK(test.engine().devices().status() == DeviceStatus::open);
    CHECK(test.events() == std::vector{DeviceEvent::lost, DeviceEvent::reopened});
    CHECK(test.device().getCurrentSampleRate() == 96000.0);
    CHECK(test.device().getActiveInputChannels() == bits({0, 2}));
    // The routing stays.
    CHECK(test.engine().isConnected(0, 0));
    CHECK(playsThrough(test));
}

TEST_CASE("A device stays open when other devices come and go", "[app][device]") {
    const TestEngine test({"Interface"});
    REQUIRE(test.engine().openDefaultDevice() == DeviceStatus::open);
    const TestDevice* const first = &test.device();

    test.type().addDevice("Speakers", 0, 2);
    test.type().announceChanges();
    CHECK(test.engine().devices().status() == DeviceStatus::open);
    CHECK(test.type().device() == first);
    CHECK(test.events() == std::vector{DeviceEvent::listChanged});
}

TEST_CASE("A device that stopped by itself opens again", "[app][device]") {
    const TestEngine test({"Interface"});
    REQUIRE(test.engine().openDefaultDevice() == DeviceStatus::open);
    REQUIRE(test.engine().setConnected(0, 0, true) == GraphResult::ok);

    test.engine().devices().reopenIfStopped();
    CHECK(test.events().empty());

    test.device().stopByItself();
    test.engine().devices().reopenIfStopped();
    CHECK(test.engine().devices().status() == DeviceStatus::open);
    CHECK(test.events() == std::vector{DeviceEvent::reopened});
    CHECK(test.type().events().joinIntoString(", ").endsWith(
        "Interface stopped by itself, Interface close, Interface open, Interface start"));
    CHECK(playsThrough(test));
}

} // namespace daw::test
