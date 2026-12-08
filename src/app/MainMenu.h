// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {

// The menu bar. The application menu opens the settings. View > Theme lists the theme files of a
// folder by their names in the language file (theme.<file name>) and marks the current one.
class MainMenu final : public juce::MenuBarModel {
public:
    using ThemeChoice = std::function<void(const juce::File& file)>;
    using SettingsRequest = std::function<void()>;

    MainMenu(const Language& texts, const juce::File& themeFolder, ThemeChoice chooseTheme,
             SettingsRequest showSettings);

    void setCurrentTheme(const juce::File& file);

    // Item ids start at 1, because 0 means that nothing was chosen.
    static constexpr int settingsItem = 1;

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
    SettingsRequest onSettingsRequested;
};

} // namespace daw
