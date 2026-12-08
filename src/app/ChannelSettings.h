// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace daw {

// The channel settings: one switch per input and output channel of the open device, in two
// columns. Every change opens the device again at once.
class ChannelSettings final : public juce::Component, private juce::ChangeListener {
public:
    // The settings keep references to everything passed in.
    ChannelSettings(AudioEngine& audioEngine, const Language& texts, const Theme& look);
    ~ChannelSettings() override;

    ChannelSettings(const ChannelSettings&) = delete;
    ChannelSettings& operator=(const ChannelSettings&) = delete;
    ChannelSettings(ChannelSettings&&) = delete;
    ChannelSettings& operator=(ChannelSettings&&) = delete;

    // Takes the sizes of the current theme.
    void updateLayout();

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    // Fills the switches from the device.
    void refresh();
    void fillChannels(std::vector<std::unique_ptr<juce::ToggleButton>>& switches,
                      const juce::StringArray& names, const juce::BigInteger& active, bool inputs);
    void switchChannel(bool input, int channel, bool on);

    [[nodiscard]] juce::Font font(float size, int weight) const;
    // The width of each of the two channel columns, which fill the view.
    [[nodiscard]] int columnWidth() const;
    void drawGroupLabel(juce::Graphics& g, const juce::String& text,
                        juce::Rectangle<int> area) const;

    AudioEngine* engine;
    const Language* language;
    const Theme* theme;
    juce::Component channels;
    juce::Viewport channelView;
    std::vector<std::unique_ptr<juce::ToggleButton>> inputSwitches;
    std::vector<std::unique_ptr<juce::ToggleButton>> outputSwitches;
};

} // namespace daw
