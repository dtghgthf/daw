// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {

// The menu bar. The application menu holds the action that opens the settings. View > Theme lists
// the theme files of a folder by their names in the language file (theme.<file name>) and marks the
// current one.
class MainMenu final : public juce::MenuBarModel {
public:
    using ThemeChoice = std::function<void(const juce::File& file)>;

    // The menu keeps references to texts and commands. The commands have the actions of the menu
    // registered, which gives their items text and key.
    MainMenu(const Language& texts, const juce::File& themeFolder, ThemeChoice chooseTheme,
             juce::ApplicationCommandManager& commands);

    void setCurrentTheme(const juce::File& file);

    // The items of the application menu, which the platform shows in its own place.
    [[nodiscard]] juce::PopupMenu applicationMenu() const;

    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex(int topLevelMenuIndex, const juce::String& menuName) override;
    void menuItemSelected(int menuItemID, int topLevelMenuIndex) override;

private:
    const Language* language;
    juce::Array<juce::File> themes;
    juce::File currentTheme;
    ThemeChoice onThemeChosen;
    juce::ApplicationCommandManager* commandManager;
};

} // namespace daw
