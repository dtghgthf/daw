// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainMenu.h"

#include "app/Actions.h"

#include <algorithm>
#include <utility>

namespace daw {

namespace {

// The ids of the actions also reach menuItemSelected(), so the theme items start above them.
constexpr int firstThemeItem = 1000;
static_assert(std::ranges::all_of(namedActions, [](const NamedAction& named) {
    return static_cast<int>(named.action) < firstThemeItem;
}));

} // namespace

MainMenu::MainMenu(const Language& texts, const juce::File& themeFolder, ThemeChoice chooseTheme,
                   juce::ApplicationCommandManager& commands)
    : language(&texts), themes(themeFolder.findChildFiles(juce::File::findFiles, false, "*.json")),
      onThemeChosen(std::move(chooseTheme)), commandManager(&commands) {
    themes.sort();
}

void MainMenu::setCurrentTheme(const juce::File& file) {
    currentTheme = file;
    menuItemsChanged();
}

juce::PopupMenu MainMenu::applicationMenu() const {
    juce::PopupMenu menu;
    menu.addCommandItem(commandManager, static_cast<juce::CommandID>(Action::appSettings));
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
    if (menuItemID >= firstThemeItem && menuItemID < firstThemeItem + themes.size())
        onThemeChosen(themes.getReference(menuItemID - firstThemeItem));
}

} // namespace daw
