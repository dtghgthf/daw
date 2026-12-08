// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/MenuBar.h"

namespace daw {

void setMenuBar(juce::MenuBarModel* model, const juce::PopupMenu& applicationMenu) {
    // JUCE copies the items. It takes none without a model.
    juce::MenuBarModel::setMacMainMenu(model, model != nullptr ? &applicationMenu : nullptr);
}

} // namespace daw
