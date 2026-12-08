// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/DeviceSettings.h"

#include "app/ThemeLook.h"
#include "engine/EngineLimits.h"

#include <algorithm>
#include <cmath>
#include <limits>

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

juce::Rectangle<int> DeviceSettings::statusArea() {
    const ThemeGrid& grid = theme->grid;
    const auto numRows = static_cast<int>(rows().size());
    const int rowsHeight =
        (numRows * grid.textControlHeight) + ((numRows - 1) * grid.spacing.at(1));
    const juce::Rectangle<int> bottom = getLocalBounds()
                                            .reduced(grid.spacing.at(3))
                                            .withTrimmedTop(rowsHeight + grid.spacing.at(4));
    // The text wraps instead of being cut off.
    juce::GlyphArrangement glyphs;
    glyphs.addJustifiedText(font(theme->type.bodySize, theme->type.textWeight), statusText(), 0.0f,
                            0.0f, static_cast<float>(statusTextArea(bottom).getWidth()),
                            juce::Justification::left);
    const auto textHeight =
        static_cast<int>(std::ceil(glyphs.getBoundingBox(0, -1, true).getHeight()));
    const int padding = statusNeedsAction() ? 2 * grid.spacing.at(1) : 0;
    const int height = std::max(grid.textControlHeight, textHeight + padding);
    return bottom.withHeight(height);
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

    drawStatus(g);
}

void DeviceSettings::drawStatus(juce::Graphics& g) {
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
