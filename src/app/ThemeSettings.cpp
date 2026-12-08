// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ThemeSettings.h"

#include <cstddef>
#include <utility>

namespace daw {

ThemeSettings::ThemeSettings(const Language& texts, const Theme& look,
                             const juce::File& themeFolder, ThemeChoice chooseTheme)
    : theme(&look), files(themeFolder.findChildFiles(juce::File::findFiles, false, "*.json")),
      onThemeChosen(std::move(chooseTheme)) {
    files.sort();
    for (const juce::File& file : files) {
        auto button = std::make_unique<juce::ToggleButton>(
            texts.text("theme." + file.getFileNameWithoutExtension()));
        button->setComponentID(file.getFileNameWithoutExtension());
        button->setClickingTogglesState(false);
        button->onClick = [this, file] { onThemeChosen(file); };
        addAndMakeVisible(*button);
        switches.push_back(std::move(button));
    }
}

void ThemeSettings::setCurrentTheme(const juce::File& file) {
    for (std::size_t index = 0; index < switches.size(); ++index)
        switches[index]->setToggleState(files[static_cast<int>(index)] == file,
                                        juce::dontSendNotification);
}

void ThemeSettings::updateLayout() { resized(); }

void ThemeSettings::resized() {
    const ThemeGrid& grid = theme->grid;
    juce::Rectangle<int> area = getLocalBounds().reduced(grid.spacing.at(3));
    for (const auto& button : switches) {
        button->setBounds(area.removeFromTop(grid.stateControlHeight));
        area.removeFromTop(grid.spacing.at(0));
    }
}

} // namespace daw
