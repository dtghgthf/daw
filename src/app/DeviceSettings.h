// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw {

// The audio device settings: the device type if there is more than one, the input and the output
// device, sample rate and block size, and a status line. Every change opens the device again at
// once.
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
    void chooseType();
    void chooseDevice(bool input);
    void chooseSampleRate();
    void chooseBlockSize();

    [[nodiscard]] juce::Font font(float size, int weight) const;
    [[nodiscard]] std::vector<Row> rows();
    [[nodiscard]] juce::String statusText() const;
    // Whether the status is a message that asks the user to act.
    [[nodiscard]] bool statusNeedsAction() const;
    // The status line below the rows, as high as its text needs.
    [[nodiscard]] juce::Rectangle<int> statusArea();
    [[nodiscard]] juce::Rectangle<int> statusTextArea(juce::Rectangle<int> status) const;
    void drawStatus(juce::Graphics& g);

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
};

} // namespace daw
