// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/DeviceSettings.h"

#include "app/ThemeLook.h"
#include "engine/EngineLimits.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace daw {

namespace {

// Item ids of the device lists. They start at 1, because 0 means that nothing is chosen.
constexpr int noDeviceItem = 1;
constexpr int firstDeviceItem = 2;

int itemId(int index) { return index + 1; }

int indexOf(const juce::ComboBox& box) { return box.getSelectedId() - 1; }

} // namespace

DeviceSettings::DeviceSettings(AudioEngine& audioEngine, const Language& texts, const Theme& look)
    : engine(&audioEngine), language(&texts), theme(&look) {
    typeBox.setComponentID("type");
    inputBox.setComponentID("input");
    outputBox.setComponentID("output");
    sampleRateBox.setComponentID("sampleRate");
    blockSizeBox.setComponentID("blockSize");
    addChildComponent(typeBox);
    for (juce::ComboBox* box : {&inputBox, &outputBox, &sampleRateBox, &blockSizeBox})
        addAndMakeVisible(box);

    typeBox.onChange = [this] { chooseType(); };
    inputBox.onChange = [this] { chooseDevice(true); };
    outputBox.onChange = [this] { chooseDevice(false); };
    sampleRateBox.onChange = [this] { chooseSampleRate(); };
    blockSizeBox.onChange = [this] { chooseBlockSize(); };

    channelView.setViewedComponent(&channels, false);
    channelView.setScrollBarsShown(true, false);
    addAndMakeVisible(channelView);

    engine->deviceChanges().addChangeListener(this);
    refresh();
}

DeviceSettings::~DeviceSettings() { engine->deviceChanges().removeChangeListener(this); }

void DeviceSettings::changeListenerCallback([[maybe_unused]] juce::ChangeBroadcaster* source) {
    refresh();
}

void DeviceSettings::refresh() {
    AudioDevice& device = engine->devices();
    const DeviceChoice choice = device.choice();

    types = device.typeNames();
    const juce::String type = choice.type.isNotEmpty() ? choice.type : types[0];
    typeBox.clear(juce::dontSendNotification);
    for (int index = 0; index < types.size(); ++index)
        typeBox.addItem(types[index], itemId(index));
    typeBox.setSelectedId(itemId(types.indexOf(type)), juce::dontSendNotification);

    inputDevices = device.deviceNames(type, true);
    outputDevices = device.deviceNames(type, false);
    fillDevices(inputBox, inputDevices, choice.input);
    fillDevices(outputBox, outputDevices, choice.output);

    sampleRates = device.sampleRates();
    sampleRateBox.clear(juce::dontSendNotification);
    for (int index = 0; index < sampleRates.size(); ++index) {
        const double rate = sampleRates[index];
        sampleRateBox.addItem(language->text("settings.sampleRateValue")
                                  .replace("{rate}", juce::String(juce::roundToInt(rate))),
                              itemId(index));
        if (juce::approximatelyEqual(rate, choice.sampleRate))
            sampleRateBox.setSelectedId(itemId(index), juce::dontSendNotification);
    }
    sampleRateBox.setEnabled(!sampleRates.isEmpty());

    blockSizes = device.blockSizes();
    blockSizeBox.clear(juce::dontSendNotification);
    for (int index = 0; index < blockSizes.size(); ++index) {
        const int size = blockSizes[index];
        const double milliseconds =
            choice.sampleRate > 0.0 ? 1000.0 * size / choice.sampleRate : 0.0;
        blockSizeBox.addItem(language->text("settings.blockSizeValue")
                                 .replace("{size}", juce::String(size))
                                 .replace("{milliseconds}", juce::String(milliseconds, 1)),
                             itemId(index));
        if (size == choice.blockSize)
            blockSizeBox.setSelectedId(itemId(index), juce::dontSendNotification);
    }
    blockSizeBox.setEnabled(!blockSizes.isEmpty());

    fillChannels(inputSwitches, device.inputChannelNames(), choice.inputChannels, true);
    fillChannels(outputSwitches, device.outputChannelNames(), choice.outputChannels, false);
    resized();
    repaint();
}

void DeviceSettings::fillDevices(juce::ComboBox& box, const juce::StringArray& names,
                                 const juce::String& chosen) {
    box.clear(juce::dontSendNotification);
    box.addItem(language->text("settings.noDevice"), noDeviceItem);
    for (int index = 0; index < names.size(); ++index)
        box.addItem(names[index], firstDeviceItem + index);

    if (chosen.isEmpty())
        box.setSelectedId(noDeviceItem, juce::dontSendNotification);
    else if (names.contains(chosen))
        box.setSelectedId(firstDeviceItem + names.indexOf(chosen), juce::dontSendNotification);
    else
        // A device that isn't available keeps its name in the box.
        box.setText(chosen, juce::dontSendNotification);
}

void DeviceSettings::fillChannels(std::vector<std::unique_ptr<juce::ToggleButton>>& switches,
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

void DeviceSettings::chooseType() {
    const int index = indexOf(typeBox);
    if (index >= 0 && index < types.size())
        engine->open(engine->devices().defaultChoice(types[index]));
}

void DeviceSettings::chooseDevice(bool input) {
    const juce::ComboBox& box = input ? inputBox : outputBox;
    const juce::StringArray& names = input ? inputDevices : outputDevices;
    const int index = box.getSelectedId() - firstDeviceItem;
    if (box.getSelectedId() == 0)
        return;

    DeviceChoice choice = engine->devices().choice();
    if (choice.type.isEmpty())
        choice.type = types[0];
    (input ? choice.input : choice.output) = names[index];
    // A device chosen anew starts with all its channels.
    juce::BigInteger& active = input ? choice.inputChannels : choice.outputChannels;
    active.setRange(0, channelLimit, true);
    engine->open(choice);
}

void DeviceSettings::chooseSampleRate() {
    const int index = indexOf(sampleRateBox);
    if (index < 0 || index >= sampleRates.size())
        return;
    DeviceChoice choice = engine->devices().choice();
    choice.sampleRate = sampleRates[index];
    engine->open(choice);
}

void DeviceSettings::chooseBlockSize() {
    const int index = indexOf(blockSizeBox);
    if (index < 0 || index >= blockSizes.size())
        return;
    DeviceChoice choice = engine->devices().choice();
    choice.blockSize = blockSizes[index];
    engine->open(choice);
}

void DeviceSettings::switchChannel(bool input, int channel, bool on) {
    DeviceChoice choice = engine->devices().choice();
    (input ? choice.inputChannels : choice.outputChannels).setBit(channel, on);
    engine->open(choice);
}

void DeviceSettings::updateLayout() {
    resized();
    repaint();
}

juce::Font DeviceSettings::font(float size, int weight) const {
    if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
        return look->textFont(size, weight);
    return {juce::FontOptions()};
}

std::vector<DeviceSettings::Row> DeviceSettings::rows() {
    std::vector<Row> result;
    if (types.size() > 1)
        result.push_back({.label = language->text("settings.type"), .control = &typeBox});
    result.push_back({.label = language->text("settings.input"), .control = &inputBox});
    result.push_back({.label = language->text("settings.output"), .control = &outputBox});
    result.push_back({.label = language->text("settings.sampleRate"), .control = &sampleRateBox});
    result.push_back({.label = language->text("settings.blockSize"), .control = &blockSizeBox});
    return result;
}

juce::Rectangle<int> DeviceSettings::channelArea() {
    const ThemeGrid& grid = theme->grid;
    const auto numRows = static_cast<int>(rows().size());
    const int rowsBottom = grid.spacing.at(3) + (numRows * grid.textControlHeight) +
                           ((numRows - 1) * grid.spacing.at(1));
    return getLocalBounds()
        .reduced(grid.spacing.at(3), 0)
        .withTop(rowsBottom + grid.spacing.at(4))
        .withBottom(statusArea().getY() - grid.spacing.at(4));
}

int DeviceSettings::channelColumnWidth() const {
    return (channelView.getMaximumVisibleWidth() - theme->grid.spacing.at(3)) / 2;
}

juce::String DeviceSettings::statusText() const {
    const AudioDevice& device = engine->devices();
    switch (device.status()) {
    case DeviceStatus::closed:
        return language->text("settings.statusClosed");
    case DeviceStatus::open:
        return language->text("settings.statusOpen");
    case DeviceStatus::failed:
        return language->text("device.openFailed").replace("{detail}", device.error());
    case DeviceStatus::lost:
        return language->text("settings.statusLost")
            .replace("{device}", device.missingDevices().joinIntoString(", "));
    }
    return {};
}

bool DeviceSettings::statusNeedsAction() const {
    const DeviceStatus status = engine->devices().status();
    return status == DeviceStatus::failed || status == DeviceStatus::lost;
}

juce::Rectangle<int> DeviceSettings::statusTextArea(juce::Rectangle<int> status) const {
    if (!statusNeedsAction())
        return status;
    // A step of space, the marker and a step of space before the text, a step after it.
    const int step = theme->grid.spacing.at(1);
    return status.reduced(step).withTrimmedLeft(2 * step);
}

juce::Rectangle<int> DeviceSettings::statusArea() const {
    const ThemeGrid& grid = theme->grid;
    const juce::Rectangle<int> bottom = getLocalBounds().reduced(grid.spacing.at(3));
    // The text wraps instead of being cut off.
    juce::GlyphArrangement glyphs;
    glyphs.addJustifiedText(font(theme->type.bodySize, theme->type.textWeight), statusText(), 0.0f,
                            0.0f, static_cast<float>(statusTextArea(bottom).getWidth()),
                            juce::Justification::left);
    const auto textHeight =
        static_cast<int>(std::ceil(glyphs.getBoundingBox(0, -1, true).getHeight()));
    const int padding = statusNeedsAction() ? 2 * grid.spacing.at(1) : 0;
    const int height = std::max(grid.textControlHeight, textHeight + padding);
    return bottom.withTrimmedTop(bottom.getHeight() - height);
}

void DeviceSettings::resized() {
    const ThemeGrid& grid = theme->grid;
    const juce::Rectangle<int> area = getLocalBounds().reduced(grid.spacing.at(3));

    typeBox.setVisible(types.size() > 1);
    const juce::Font labelFont = font(theme->type.bodySize, theme->type.textWeight);
    int labelWidth = 0;
    for (const Row& row : rows())
        labelWidth =
            std::max(labelWidth, juce::GlyphArrangement::getStringWidthInt(labelFont, row.label));
    labelWidth += grid.spacing.at(3);

    int top = area.getY();
    for (const Row& row : rows()) {
        row.control->setBounds(area.getX() + labelWidth, top, area.getWidth() - labelWidth,
                               grid.textControlHeight);
        top += grid.textControlHeight + grid.spacing.at(1);
    }

    // The group labels take the first row of the channel area.
    channelView.setBounds(
        channelArea().withTrimmedTop(grid.textControlHeight + grid.spacing.at(1)));
    const int width = channelView.getMaximumVisibleWidth();
    const int columnWidth = channelColumnWidth();
    const int switchHeight = grid.stateControlHeight;
    const int pitch = switchHeight + grid.spacing.at(0);
    const auto place = [&](std::vector<std::unique_ptr<juce::ToggleButton>>& switches, int left) {
        for (std::size_t channel = 0; channel < switches.size(); ++channel)
            switches[channel]->setBounds(left, static_cast<int>(channel) * pitch, columnWidth,
                                         switchHeight);
    };
    place(inputSwitches, 0);
    place(outputSwitches, width - columnWidth);
    const auto numRows = static_cast<int>(std::max(inputSwitches.size(), outputSwitches.size()));
    channels.setSize(width, numRows * pitch);
}

void DeviceSettings::drawGroupLabel(juce::Graphics& g, const juce::String& text,
                                    juce::Rectangle<int> area) const {
    const ThemeType& type = theme->type;
    g.setColour(theme->colours.secondaryText);
    g.setFont(font(type.labelSize, type.labelWeight).withExtraKerningFactor(type.labelSpacing));
    g.drawText(text.toUpperCase(), area, juce::Justification::centredLeft, true);
    g.setColour(theme->colours.line);
    g.fillRect(area.removeFromBottom(static_cast<int>(theme->grid.lineWidth)));
}

void DeviceSettings::paint(juce::Graphics& g) {
    const ThemeGrid& grid = theme->grid;
    const juce::Font bodyFont = font(theme->type.bodySize, theme->type.textWeight);

    g.setColour(theme->colours.text);
    g.setFont(bodyFont);
    for (const Row& row : rows()) {
        const juce::Rectangle<int> control = row.control->getBounds();
        g.drawText(row.label, control.withX(grid.spacing.at(3)).withRight(control.getX()),
                   juce::Justification::centredLeft, true);
    }

    const juce::Rectangle<int> labels = channelArea()
                                            .removeFromTop(grid.textControlHeight)
                                            .withWidth(channelView.getMaximumVisibleWidth());
    const int columnWidth = channelColumnWidth();
    const std::array<juce::Rectangle<int>, 2> columns{
        labels.withWidth(columnWidth), labels.withLeft(labels.getRight() - columnWidth)};
    const std::array<std::pair<const char*, const char*>, 2> groups{
        {{"settings.inputs", "settings.noChannels"}, {"settings.outputs", "settings.noChannels"}}};
    const std::array<bool, 2> empty{inputSwitches.empty(), outputSwitches.empty()};
    for (std::size_t group = 0; group < groups.size(); ++group) {
        const juce::Rectangle<int> label = columns.at(group);
        drawGroupLabel(g, language->text(groups.at(group).first), label);
        if (empty.at(group)) {
            g.setColour(theme->colours.secondaryText);
            g.setFont(bodyFont);
            g.drawText(language->text(groups.at(group).second),
                       label.withY(channelView.getY()).withHeight(grid.stateControlHeight),
                       juce::Justification::centredLeft, true);
        }
    }

    drawStatus(g);
}

void DeviceSettings::drawStatus(juce::Graphics& g) const {
    const ThemeColours& colours = theme->colours;
    const juce::Rectangle<int> area = statusArea();
    const juce::Rectangle<int> textArea = statusTextArea(area);
    if (statusNeedsAction()) {
        // A message that needs an action is inverted and carries a small square marker.
        const int step = theme->grid.spacing.at(1);
        g.setColour(colours.messageSurface);
        g.fillRect(area);
        g.setColour(colours.messageMarker);
        g.fillRect(juce::Rectangle<int>(step, step)
                       .withCentre({area.getX() + step + (step / 2), area.getCentreY()}));
    }
    g.setColour(statusNeedsAction() ? colours.messageText : colours.secondaryText);
    g.setFont(font(theme->type.bodySize, theme->type.textWeight));
    g.drawFittedText(statusText(), textArea, juce::Justification::centredLeft,
                     std::numeric_limits<int>::max(), 1.0f);
}

} // namespace daw
