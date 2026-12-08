// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// Shows the menu bar of the application, or removes it with nullptr. The items of the application
// menu go where the platform puts them: on macOS at the top of the menu named after the
// application in the system's menu bar. They are passed to the model's menuItemSelected(), and
// command items also to their command manager, whose keys they show.
void setMenuBar(juce::MenuBarModel* model, const juce::PopupMenu& applicationMenu);

} // namespace daw
