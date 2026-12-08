// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainMenu.h"

#include <utility>

namespace daw {

namespace {

// Item ids start at 1, because 0 means that nothing was chosen.
constexpr int settingsItem = 1;
constexpr int firstThemeItem = 2;

} // namespace

MainMenu::MainMenu(const Language& texts, const juce::File& themeFolder, ThemeChoice chooseTheme,
                   SettingsRequest showSettings)
    : language(&texts), themes(themeFolder.findChildFiles(juce::File::findFiles, false, "*.json")),
      onThemeChosen(std::move(chooseTheme)), onSettingsRequested(std::move(showSettings)) {
    themes.sort();
}

void MainMenu::setCurrentTheme(const juce::File& file) {
    currentTheme = file;
    menuItemsChanged();
}

juce::PopupMenu MainMenu::applicationMenu() const {
    juce::PopupMenu menu;
    menu.addItem(settingsItem, language->text("menu.settings"));
    return menu;
}

juce::StringArray MainMenu::getMenuBarNames() { return {language->text("menu.view")}; }

juce::PopupMenu MainMenu::getMenuForIndex([[maybe_unused]] int topLevelMenuIndex,
                                          [[maybe_unused]] const juce::String& menuName) {
    juce::PopupMenu themeMenu;
    for (int index = 0; index < themes.size(); ++index) {
        const juce::File& file = themes.getReference(index);
        themeMenu.addItem(firstThemeItem + index,
                          language->text("theme." + file.getFileNameWithoutExtension()), true,
                          file == currentTheme);
    }

    juce::PopupMenu view;
    view.addSubMenu(language->text("menu.theme"), themeMenu);
    return view;
}

void MainMenu::menuItemSelected(int menuItemID, [[maybe_unused]] int topLevelMenuIndex) {
    if (menuItemID == settingsItem)
        onSettingsRequested();
    else if (menuItemID >= firstThemeItem && menuItemID < firstThemeItem + themes.size())
        onThemeChosen(themes.getReference(menuItemID - firstThemeItem));
}

} // namespace daw
