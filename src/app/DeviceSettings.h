// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace daw {

// The audio device settings: the device type if there is more than one, the input and the output
// device, sample rate and block size, one switch per input and output channel, and a status line.
// Every change opens the device again at once.
class DeviceSettings final : public juce::Component, private juce::ChangeListener {
public:
    DeviceSettings(AudioEngine& audioEngine, const Language& texts, const Theme& look);
    ~DeviceSettings() override;

    DeviceSettings(const DeviceSettings&) = delete;
    DeviceSettings& operator=(const DeviceSettings&) = delete;
    DeviceSettings(DeviceSettings&&) = delete;
    DeviceSettings& operator=(DeviceSettings&&) = delete;

    // Takes the sizes of the current theme.
    void updateLayout();

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // A label and the control next to it.
    struct Row {
        juce::String label;
        juce::Component* control = nullptr;
    };

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    // Fills every control from the device.
    void refresh();
    void fillDevices(juce::ComboBox& box, const juce::StringArray& names,
                     const juce::String& chosen);
    void fillChannels(std::vector<std::unique_ptr<juce::ToggleButton>>& switches,
                      const juce::StringArray& names, const juce::BigInteger& active, bool inputs);
    void chooseType();
    void chooseDevice(bool input);
    void chooseSampleRate();
    void chooseBlockSize();
    void switchChannel(bool input, int channel, bool on);

    [[nodiscard]] juce::Font font(float size, int weight) const;
    [[nodiscard]] std::vector<Row> rows();
    // The area of the channel lists, below the rows and above the status line.
    [[nodiscard]] juce::Rectangle<int> channelArea();
    // The width of each of the two channel columns, which fill the channel area.
    [[nodiscard]] int channelColumnWidth() const;
    [[nodiscard]] juce::String statusText() const;
    // Whether the status is a message that asks the user to act.
    [[nodiscard]] bool statusNeedsAction() const;
    // The status line, as high as its text needs.
    [[nodiscard]] juce::Rectangle<int> statusArea() const;
    [[nodiscard]] juce::Rectangle<int> statusTextArea(juce::Rectangle<int> status) const;
    void drawGroupLabel(juce::Graphics& g, const juce::String& text,
                        juce::Rectangle<int> area) const;
    void drawStatus(juce::Graphics& g) const;

    AudioEngine* engine;
    const Language* language;
    const Theme* theme;
    juce::ComboBox typeBox;
    juce::ComboBox inputBox;
    juce::ComboBox outputBox;
    juce::ComboBox sampleRateBox;
    juce::ComboBox blockSizeBox;
    juce::StringArray types;
    juce::StringArray inputDevices;
    juce::StringArray outputDevices;
    juce::Array<double> sampleRates;
    juce::Array<int> blockSizes;
    juce::Component channels;
    juce::Viewport channelView;
    std::vector<std::unique_ptr<juce::ToggleButton>> inputSwitches;
    std::vector<std::unique_ptr<juce::ToggleButton>> outputSwitches;
};

} // namespace daw
