// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace daw {

// The theme settings: one switch per theme file of a folder, named in the language file
// (theme.<file name>), with the current theme switched on. A click asks for the theme; the switch
// follows only once setCurrentTheme() reports it, since a theme file can fail to load.
class ThemeSettings final : public juce::Component {
public:
    using ThemeChoice = std::function<void(const juce::File& file)>;

    // The settings keep references to texts and look.
    ThemeSettings(const Language& texts, const Theme& look, const juce::File& themeFolder,
                  ThemeChoice chooseTheme);

    void setCurrentTheme(const juce::File& file);

    // Takes the sizes of the current theme.
    void updateLayout();

    void resized() override;

private:
    const Theme* theme;
    juce::Array<juce::File> files;
    std::vector<std::unique_ptr<juce::ToggleButton>> switches;
    ThemeChoice onThemeChosen;
};

} // namespace daw
