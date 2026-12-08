// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainMenu.h"

#include <utility>

namespace daw {

MainMenu::MainMenu(const Language& texts, const juce::File& themeFolder, ThemeChoice chooseTheme)
    : language(&texts), themes(themeFolder.findChildFiles(juce::File::findFiles, false, "*.json")),
      onThemeChosen(std::move(chooseTheme)) {
    themes.sort();
}

void MainMenu::setCurrentTheme(const juce::File& file) {
    currentTheme = file;
    menuItemsChanged();
}

juce::StringArray MainMenu::getMenuBarNames() { return {language->text("menu.view")}; }

juce::PopupMenu MainMenu::getMenuForIndex([[maybe_unused]] int topLevelMenuIndex,
                                          [[maybe_unused]] const juce::String& menuName) {
    juce::PopupMenu themeMenu;
    // Item ids start at 1, because 0 means that nothing was chosen.
    for (int index = 0; index < themes.size(); ++index) {
        const juce::File& file = themes.getReference(index);
        themeMenu.addItem(index + 1, language->text("theme." + file.getFileNameWithoutExtension()),
                          true, file == currentTheme);
    }

    juce::PopupMenu view;
    view.addSubMenu(language->text("menu.theme"), themeMenu);
    return view;
}

void MainMenu::menuItemSelected(int menuItemID, [[maybe_unused]] int topLevelMenuIndex) {
    if (menuItemID >= 1 && menuItemID <= themes.size())
        onThemeChosen(themes.getReference(menuItemID - 1));
}

} // namespace daw
