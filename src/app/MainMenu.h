// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// The menu bar. The application menu holds Settings…; View holds Routing… and Theme…, which open
// the settings on their page. Every item is an action, which the command manager performs.
class MainMenu final : public juce::MenuBarModel {
public:
    // The menu keeps references to texts and commands. The commands have the actions of the menu
    // registered, which gives their items text and key.
    MainMenu(const Language& texts, juce::ApplicationCommandManager& commands);

    // The items of the application menu, which the platform shows in its own place.
    [[nodiscard]] juce::PopupMenu applicationMenu() const;

    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex(int topLevelMenuIndex, const juce::String& menuName) override;
    // The command manager performs every item.
    void menuItemSelected(int menuItemID, int topLevelMenuIndex) override;

private:
    const Language* language;
    juce::ApplicationCommandManager* commandManager;
};

} // namespace daw
