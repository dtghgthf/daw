// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/MenuBar.h"

namespace daw {

void setMenuBar(juce::MenuBarModel* model) { juce::MenuBarModel::setMacMainMenu(model); }

} // namespace daw
