// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AudioEngine.h"
#include "app/ChannelSettings.h"
#include "app/ConfigFile.h"
#include "app/DeviceSettings.h"
#include "app/EngineConfig.h"
#include "app/Language.h"
#include "app/TestDevice.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>

namespace daw::test {

namespace {

juce::File shippedConfig() { return {DAW_CONFIG_DIRECTORY}; }

// The language file joins a number and its unit with a non-breaking space.
juce::String withUnit(const juce::String& number, const juce::String& unit) {
    return number + juce::String::charToString(0x00A0) + unit;
}

// The first component with the id among the children of parent, their children and so on.
juce::Component* findById(const juce::Component& parent, const juce::String& id) {
    juce::Array<juce::Component*> pending(parent.getChildren());
    for (int index = 0; index < pending.size(); ++index) {
        juce::Component* const component = pending[index];
        if (component->getComponentID() == id)
            return component;
        pending.addArray(component->getChildren());
    }
    return nullptr;
}

template <typename ComponentType>
ComponentType& find(const juce::Component& parent, const juce::String& id) {
    auto* const found = dynamic_cast<ComponentType*>(findById(parent, id));
    REQUIRE(found != nullptr);
    return *found;
}

juce::StringArray items(const juce::ComboBox& box) {
    juce::StringArray texts;
    for (int index = 0; index < box.getNumItems(); ++index)
        texts.add(box.getItemText(index));
    return texts;
}

// The device and channel settings of an engine with a test device type, opened on its default
// device. The interface has 4 inputs and 4 outputs, the speakers 2 outputs.
class TestSettings {
public:
    TestSettings() {
        REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
                ConfigProblem::none);
        REQUIRE(
            loadTheme(shippedConfig().getChildFile("themes/neutral-dark.json"), theme).problem ==
            ConfigProblem::none);
        auto owned = std::make_unique<TestDeviceType>();
        testType = owned.get();
        testType->addDevice("Interface", 4, 4);
        testType->addDevice("Speakers", 0, 2);
        audioEngine =
            std::make_unique<AudioEngine>(EngineConfig{}, typesWith(std::move(owned)), nullptr);
        REQUIRE(audioEngine->openDefaultDevice() == DeviceStatus::open);
        settings = std::make_unique<DeviceSettings>(*audioEngine, language, theme);
        settings->setSize(560, 640);
        channelSettings = std::make_unique<ChannelSettings>(*audioEngine, language, theme);
        channelSettings->setSize(560, 640);
    }

    [[nodiscard]] DeviceSettings& view() const { return *settings; }
    [[nodiscard]] ChannelSettings& channels() const { return *channelSettings; }
    [[nodiscard]] AudioEngine& engine() const { return *audioEngine; }
    [[nodiscard]] TestDevice& device() const {
        REQUIRE(testType->device() != nullptr);
        return *testType->device();
    }
    // The settings follow the device with a change message.
    void deliverChanges() const { audioEngine->deviceChanges().dispatchPendingMessages(); }

private:
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    Theme theme;
    TestDeviceType* testType = nullptr;
    std::unique_ptr<AudioEngine> audioEngine;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<ChannelSettings> channelSettings;
};

} // namespace

TEST_CASE("The device settings offer the devices of the device type", "[app][settings]") {
    const TestSettings test;
    CHECK(!find<juce::ComboBox>(test.view(), "type").isVisible());
    const auto& input = find<juce::ComboBox>(test.view(), "input");
    CHECK(items(input) == juce::StringArray{"None", "Interface"});
    CHECK(input.getText() == "Interface");
    const auto& output = find<juce::ComboBox>(test.view(), "output");
    CHECK(items(output) == juce::StringArray{"None", "Interface", "Speakers"});
    CHECK(output.getText() == "Interface");
}

TEST_CASE("The device settings offer the sample rates and block sizes of the device",
          "[app][settings]") {
    const TestSettings test;
    const auto& sampleRate = find<juce::ComboBox>(test.view(), "sampleRate");
    CHECK(items(sampleRate) == juce::StringArray{withUnit("44100", "Hz"), withUnit("48000", "Hz"),
                                                 withUnit("96000", "Hz")});
    CHECK(sampleRate.getText() == withUnit("48000", "Hz"));
    const auto& blockSize = find<juce::ComboBox>(test.view(), "blockSize");
    CHECK(items(blockSize)[0] == withUnit("64", "samples") + " (" + withUnit("1.3", "ms") + ")");
    CHECK(blockSize.getText() == withUnit("256", "samples") + " (" + withUnit("5.3", "ms") + ")");
}

TEST_CASE("The channel settings have a switch for every channel", "[app][settings]") {
    const TestSettings test;
    for (int channel = 0; channel < 4; ++channel) {
        const auto& inputSwitch =
            find<juce::ToggleButton>(test.channels(), "input." + juce::String(channel));
        CHECK(inputSwitch.getButtonText() == "In " + juce::String(channel + 1));
        CHECK(inputSwitch.getToggleState());
    }
    CHECK(findById(test.channels(), "input.4") == nullptr);
}

TEST_CASE("A channel switched off in the channel settings reaches the device", "[app][settings]") {
    const TestSettings test;
    auto& inputSwitch = find<juce::ToggleButton>(test.channels(), "input.1");
    // As a click does: the state changes, then the button reports the click.
    inputSwitch.setToggleState(false, juce::dontSendNotification);
    inputSwitch.onClick();

    CHECK(!test.device().getActiveInputChannels()[1]);
    CHECK(test.device().getActiveInputChannels()[0]);
    test.deliverChanges();
    CHECK(!find<juce::ToggleButton>(test.channels(), "input.1").getToggleState());
}

TEST_CASE("Another output device chosen in the device settings opens with the same input",
          "[app][settings]") {
    const TestSettings test;
    auto& output = find<juce::ComboBox>(test.view(), "output");
    output.setSelectedItemIndex(2, juce::sendNotificationSync);

    const DeviceChoice choice = test.engine().devices().choice();
    CHECK(choice.input == "Interface");
    CHECK(choice.output == "Speakers");
    CHECK(test.engine().devices().status() == DeviceStatus::open);
    test.deliverChanges();
    CHECK(find<juce::ComboBox>(test.view(), "output").getText() == "Speakers");
    CHECK(findById(test.channels(), "output.1") != nullptr);
    CHECK(findById(test.channels(), "output.2") == nullptr);
}

} // namespace daw::test
