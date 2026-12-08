// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainMenu.h"

#include "app/Actions.h"

namespace daw {

namespace {

void addAction(juce::PopupMenu& menu, juce::ApplicationCommandManager* commands, Action action) {
    menu.addCommandItem(commands, static_cast<juce::CommandID>(action));
}

} // namespace

MainMenu::MainMenu(const Language& texts, juce::ApplicationCommandManager& commands)
    : language(&texts), commandManager(&commands) {
    setApplicationCommandManagerToWatch(&commands);
}

juce::PopupMenu MainMenu::applicationMenu() const {
    juce::PopupMenu menu;
    addAction(menu, commandManager, Action::appSettings);
    return menu;
}

juce::StringArray MainMenu::getMenuBarNames() { return {language->text("menu.view")}; }

juce::PopupMenu MainMenu::getMenuForIndex([[maybe_unused]] int topLevelMenuIndex,
                                          [[maybe_unused]] const juce::String& menuName) {
    juce::PopupMenu view;
    addAction(view, commandManager, Action::viewRouting);
    addAction(view, commandManager, Action::viewTheme);
    return view;
}

void MainMenu::menuItemSelected([[maybe_unused]] int menuItemID,
                                [[maybe_unused]] int topLevelMenuIndex) {}

} // namespace daw
