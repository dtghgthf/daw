// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ChannelSettings.h"

#include "app/ThemeLook.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace daw {

ChannelSettings::ChannelSettings(AudioEngine& audioEngine, const Language& texts, const Theme& look)
    : engine(&audioEngine), language(&texts), theme(&look) {
    channelView.setViewedComponent(&channels, false);
    channelView.setScrollBarsShown(true, false);
    addAndMakeVisible(channelView);

    engine->deviceChanges().addChangeListener(this);
    refresh();
}

ChannelSettings::~ChannelSettings() { engine->deviceChanges().removeChangeListener(this); }

void ChannelSettings::changeListenerCallback([[maybe_unused]] juce::ChangeBroadcaster* source) {
    refresh();
}

void ChannelSettings::refresh() {
    AudioDevice& device = engine->devices();
    const DeviceChoice choice = device.choice();
    fillChannels(inputSwitches, device.inputChannelNames(), choice.inputChannels, true);
    fillChannels(outputSwitches, device.outputChannelNames(), choice.outputChannels, false);
    resized();
    repaint();
}

void ChannelSettings::fillChannels(std::vector<std::unique_ptr<juce::ToggleButton>>& switches,
                                   const juce::StringArray& names, const juce::BigInteger& active,
                                   bool inputs) {
    const bool sameNames =
        std::ranges::equal(switches, names, [](const auto& button, const juce::String& name) {
            return button->getButtonText() == name;
        });
    if (!sameNames) {
        switches.clear();
        for (int channel = 0; channel < names.size(); ++channel) {
            auto button = std::make_unique<juce::ToggleButton>(names[channel]);
            button->setComponentID((inputs ? "input." : "output.") + juce::String(channel));
            button->onClick = [this, inputs, channel, toggle = button.get()] {
                switchChannel(inputs, channel, toggle->getToggleState());
            };
            channels.addAndMakeVisible(*button);
            switches.push_back(std::move(button));
        }
    }
    for (std::size_t channel = 0; channel < switches.size(); ++channel)
        switches[channel]->setToggleState(active[static_cast<int>(channel)],
                                          juce::dontSendNotification);
}

void ChannelSettings::switchChannel(bool input, int channel, bool on) {
    DeviceChoice choice = engine->devices().choice();
    (input ? choice.inputChannels : choice.outputChannels).setBit(channel, on);
    engine->open(choice);
}

void ChannelSettings::updateLayout() {
    resized();
    repaint();
}

juce::Font ChannelSettings::font(float size, int weight) const {
    if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
        return look->textFont(size, weight);
    return {juce::FontOptions()};
}

int ChannelSettings::columnWidth() const {
    return (channelView.getMaximumVisibleWidth() - theme->grid.spacing.at(3)) / 2;
}

void ChannelSettings::resized() {
    const ThemeGrid& grid = theme->grid;
    // The group labels take the first row.
    channelView.setBounds(getLocalBounds()
                              .reduced(grid.spacing.at(3))
                              .withTrimmedTop(grid.textControlHeight + grid.spacing.at(1)));
    const int width = channelView.getMaximumVisibleWidth();
    const int column = columnWidth();
    const int switchHeight = grid.stateControlHeight;
    const int pitch = switchHeight + grid.spacing.at(0);
    const auto place = [&](std::vector<std::unique_ptr<juce::ToggleButton>>& switches, int left) {
        for (std::size_t channel = 0; channel < switches.size(); ++channel)
            switches[channel]->setBounds(left, static_cast<int>(channel) * pitch, column,
                                         switchHeight);
    };
    place(inputSwitches, 0);
    place(outputSwitches, width - column);
    const auto numRows = static_cast<int>(std::max(inputSwitches.size(), outputSwitches.size()));
    channels.setSize(width, numRows * pitch);
}

void ChannelSettings::drawGroupLabel(juce::Graphics& g, const juce::String& text,
                                     juce::Rectangle<int> area) const {
    const ThemeType& type = theme->type;
    g.setColour(theme->colours.secondaryText);
    g.setFont(font(type.labelSize, type.labelWeight).withExtraKerningFactor(type.labelSpacing));
    g.drawText(text.toUpperCase(), area, juce::Justification::centredLeft, true);
    g.setColour(theme->colours.line);
    g.fillRect(area.removeFromBottom(static_cast<int>(theme->grid.lineWidth)));
}

void ChannelSettings::paint(juce::Graphics& g) {
    const ThemeGrid& grid = theme->grid;
    const juce::Rectangle<int> labels = getLocalBounds()
                                            .reduced(grid.spacing.at(3))
                                            .removeFromTop(grid.textControlHeight)
                                            .withWidth(channelView.getMaximumVisibleWidth());
    const int column = columnWidth();
    const std::array<juce::Rectangle<int>, 2> columns{labels.withWidth(column),
                                                      labels.withLeft(labels.getRight() - column)};
    const std::array<const char*, 2> names{"settings.inputs", "settings.outputs"};
    const std::array<bool, 2> empty{inputSwitches.empty(), outputSwitches.empty()};
    for (std::size_t group = 0; group < names.size(); ++group) {
        const juce::Rectangle<int> label = columns.at(group);
        drawGroupLabel(g, language->text(names.at(group)), label);
        if (empty.at(group)) {
            g.setColour(theme->colours.secondaryText);
            g.setFont(font(theme->type.bodySize, theme->type.textWeight));
            g.drawText(language->text("settings.noChannels"),
                       label.withY(channelView.getY()).withHeight(grid.stateControlHeight),
                       juce::Justification::centredLeft, true);
        }
    }
}

} // namespace daw
