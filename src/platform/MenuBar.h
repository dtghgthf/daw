// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// Shows the menu bar of the application, or removes it with nullptr. The items of the application
// menu go where the platform puts them: on macOS at the top of the menu named after the
// application in the system's menu bar. They are passed to the model's menuItemSelected(). The item
// with the id settingsItem gets the platform's shortcut for settings: Cmd+, on macOS.
void setMenuBar(juce::MenuBarModel* model, const juce::PopupMenu& applicationMenu,
                int settingsItem);

} // namespace daw
