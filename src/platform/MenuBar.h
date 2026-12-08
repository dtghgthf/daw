// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// Shows the menu bar of the application, or removes it with nullptr. On macOS it is the system's
// menu bar.
void setMenuBar(juce::MenuBarModel* model);

} // namespace daw
