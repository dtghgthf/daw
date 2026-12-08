// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AddTrackPanel.h"

#include "app/MixerLabels.h"
#include "app/ThemeLook.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace daw {

namespace {

// The width of the panel and the inputs the list shows at once.
constexpr int panelWidth = 232;
constexpr int visibleInputs = 6;
// The radio group of the mono and stereo buttons.
constexpr int channelGroup = 1;

} // namespace

std::vector<int> inputChoices(int inputs, int channels) {
    std::vector<int> firsts;
    for (int first = 0; first + channels <= inputs; first += channels)
        firsts.push_back(first);
    return firsts;
}

std::optional<int> firstFreeInput(int inputs, int channels, const std::set<int>& used) {
    const std::vector<int> firsts = inputChoices(inputs, channels);
    if (firsts.empty())
        return std::nullopt;
    const auto free = std::ranges::find_if(firsts, [&](int first) {
        return !used.contains(first) && (channels == 1 || !used.contains(first + 1));
    });
    return free != firsts.end() ? *free : firsts.front();
}

AddTrackPanel::AddTrackPanel(const Language& texts, const Theme& look, int inputs,
                             std::set<int> used, TracksChoice add)
    : language(&texts), theme(&look), onAdd(std::move(add)), inputCount(inputs),
      usedInputs(std::move(used)) {
    monoButton.setButtonText(texts.text("mixer.mono"));
    stereoButton.setButtonText(texts.text("mixer.stereo"));
    monoButton.setConnectedEdges(juce::Button::ConnectedOnRight);
    stereoButton.setConnectedEdges(juce::Button::ConnectedOnLeft);
    for (juce::TextButton* button : {&monoButton, &stereoButton}) {
        button->setClickingTogglesState(true);
        button->setRadioGroupId(channelGroup);
        addAndMakeVisible(*button);
    }
    monoButton.setToggleState(true, juce::dontSendNotification);
    monoButton.onClick = [this] { chooseChannels(1); };
    stereoButton.onClick = [this] { chooseChannels(2); };

    inputList.setModel(&rows);
    inputList.setRowHeight(look.grid.textControlHeight);
    inputList.setOutlineThickness(static_cast<int>(look.grid.lineWidth));
    addAndMakeVisible(inputList);

    nameEditor.onTextChange = [this] { nameEdited = true; };
    nameEditor.onReturnKey = [this] { addButton.triggerClick(); };
    addAndMakeVisible(nameEditor);

    const juce::Colour none = juce::Colours::transparentBlack;
    monoTracksButton.setButtonText(texts.text("mixer.monoTracks"));
    cancelButton.setButtonText(texts.text("mixer.cancel"));
    for (juce::TextButton* button : {&monoTracksButton, &cancelButton}) {
        button->setColour(juce::TextButton::buttonColourId, none);
        addAndMakeVisible(*button);
    }
    monoTracksButton.onClick = [this] {
        std::vector<NewTrack> tracks;
        tracks.reserve(static_cast<std::size_t>(inputCount));
        for (int input = 0; input < inputCount; ++input)
            tracks.push_back(
                {.name = inputText(*language, input, 1), .firstInput = input, .channels = 1});
        finish(tracks);
    };
    cancelButton.onClick = [this] { finish({}); };

    addButton.setButtonText(texts.text("action.track.add"));
    addButton.setColour(juce::TextButton::buttonColourId, look.colours.selectionSurface);
    addButton.setColour(juce::TextButton::textColourOffId, look.colours.selectionText);
    addButton.onClick = [this] {
        if (!chosen.has_value())
            return;
        const juce::String name = nameEditor.getText().trim();
        finish({{.name = name.isNotEmpty() ? name : inputText(*language, *chosen, channels),
                 .firstInput = *chosen,
                 .channels = channels}});
    };
    addAndMakeVisible(addButton);

    chooseChannels(1);
    const ThemeGrid& grid = look.grid;
    const int labelHeight = grid.stripControlHeight;
    setSize(panelWidth, (2 * grid.spacing.at(2)) + grid.stateControlHeight + (2 * labelHeight) +
                            (visibleInputs * grid.textControlHeight) +
                            (3 * grid.textControlHeight) + (4 * grid.spacing.at(1)));
}

void AddTrackPanel::chooseChannels(int count) {
    channels = count;
    choices = inputChoices(inputCount, count);
    chosen = firstFreeInput(inputCount, count, usedInputs);
    inputList.updateContent();
    if (chosen.has_value()) {
        const auto row = std::ranges::find(choices, *chosen) - choices.begin();
        inputList.selectRow(static_cast<int>(row));
    }
    inputList.setVisible(!choices.empty());
    monoTracksButton.setEnabled(inputCount > 0);
    addButton.setEnabled(chosen.has_value());
    if (!nameEdited && chosen.has_value())
        nameEditor.setText(inputText(*language, *chosen, channels), false);
    repaint();
}

void AddTrackPanel::finish(const std::vector<NewTrack>& tracks) {
    if (!tracks.empty() && onAdd)
        onAdd(tracks);
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
}

int AddTrackPanel::InputRows::getNumRows() { return static_cast<int>(panel->choices.size()); }

void AddTrackPanel::InputRows::paintListBoxItem(int rowNumber, juce::Graphics& g, int width,
                                                int height, bool rowIsSelected) {
    if (rowNumber < 0 || rowNumber >= getNumRows())
        return;
    const Theme& look = *panel->theme;
    const std::set<int>& taken = panel->usedInputs;
    const int pair = panel->channels;
    const ThemeColours& colours = look.colours;
    const int first = panel->choices.at(static_cast<std::size_t>(rowNumber));
    const bool used = taken.contains(first) || (pair == 2 && taken.contains(first + 1));
    juce::Colour text = used ? colours.secondaryText : colours.text;
    if (rowIsSelected) {
        g.fillAll(colours.selectionSurface);
        text = colours.selectionText;
    }
    const int step = look.grid.spacing.at(1);
    juce::Rectangle<int> row(width, height);
    row.removeFromLeft(step);
    const juce::Rectangle<int> markArea = row.removeFromLeft(look.grid.spacing.at(3));
    g.setColour(text);
    if (rowIsSelected) {
        const auto mark = static_cast<float>(step);
        g.fillRect(juce::Rectangle<float>(mark, mark).withCentre(markArea.toFloat().getCentre()));
    }
    g.setFont(panel->font(look.type.bodySize, look.type.textWeight));
    g.drawText(inputText(*panel->language, first, pair), row, juce::Justification::centredLeft,
               true);
}

void AddTrackPanel::InputRows::selectedRowsChanged(int lastRowSelected) {
    if (lastRowSelected < 0 || lastRowSelected >= getNumRows())
        return;
    const int first = panel->choices.at(static_cast<std::size_t>(lastRowSelected));
    panel->chosen = first;
    panel->addButton.setEnabled(true);
    if (!panel->nameEdited)
        panel->nameEditor.setText(inputText(*panel->language, first, panel->channels), false);
}

juce::Font AddTrackPanel::font(float size, int weight) const {
    if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
        return look->textFont(size, weight);
    return {juce::FontOptions(size)};
}

void AddTrackPanel::resized() {
    const ThemeGrid& grid = theme->grid;
    const int gap = grid.spacing.at(1);
    juce::Rectangle<int> area = getLocalBounds().reduced(grid.spacing.at(2));

    juce::Rectangle<int> switches = area.removeFromTop(grid.stateControlHeight);
    const int switchWidth = switches.getWidth() / 4;
    monoButton.setBounds(switches.removeFromLeft(switchWidth + static_cast<int>(grid.lineWidth)));
    stereoButton.setBounds(
        switches.removeFromLeft(switchWidth).translated(-static_cast<int>(grid.lineWidth), 0));
    area.removeFromTop(gap);

    inputLabel = area.removeFromTop(grid.stripControlHeight);
    inputList.setBounds(area.removeFromTop(visibleInputs * grid.textControlHeight));
    area.removeFromTop(gap);

    nameLabel = area.removeFromTop(grid.stripControlHeight);
    nameEditor.setBounds(area.removeFromTop(grid.textControlHeight));
    area.removeFromTop(gap);

    const juce::Font buttonFont = font(theme->type.bodySize, theme->type.labelWeight);
    const auto textWidth = [&](const juce::TextButton& button) {
        return juce::GlyphArrangement::getStringWidthInt(buttonFont, button.getButtonText()) +
               (2 * grid.spacing.at(2));
    };
    monoTracksButton.setBounds(
        area.removeFromTop(grid.textControlHeight).withWidth(textWidth(monoTracksButton)));
    area.removeFromTop(gap);

    juce::Rectangle<int> actions = area.removeFromTop(grid.textControlHeight);
    addButton.setBounds(actions.removeFromRight(textWidth(addButton)));
    actions.removeFromRight(gap);
    cancelButton.setBounds(actions.removeFromRight(textWidth(cancelButton)));
}

void AddTrackPanel::paint(juce::Graphics& g) {
    const ThemeType& type = theme->type;
    g.setColour(theme->colours.secondaryText);
    g.setFont(font(type.labelSize, type.labelWeight).withExtraKerningFactor(type.labelSpacing));
    g.drawText(language->text("mixer.inputLabel").toUpperCase(), inputLabel,
               juce::Justification::centredLeft, true);
    g.drawText(language->text("mixer.nameLabel").toUpperCase(), nameLabel,
               juce::Justification::centredLeft, true);
    if (choices.empty()) {
        g.setFont(font(type.bodySize, type.textWeight));
        g.drawFittedText(language->text("mixer.noInputs"), inputList.getBounds(),
                         juce::Justification::topLeft, 4);
    }
}

} // namespace daw
