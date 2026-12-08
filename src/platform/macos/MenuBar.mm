// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/MenuBar.h"

#import <AppKit/AppKit.h>

namespace daw {

namespace {

// The position of the item in the menu, counting separators as JUCE adds them, or -1.
int positionOf(const juce::PopupMenu& menu, int itemId) {
    int position = 0;
    for (juce::PopupMenu::MenuItemIterator items(menu); items.next(); ++position) {
        if (items.getItem().itemID == itemId)
            return position;
    }
    return -1;
}

} // namespace

void setMenuBar(juce::MenuBarModel* model, const juce::PopupMenu& applicationMenu,
                int settingsItem) {
    // JUCE copies the items. It takes none without a model.
    juce::MenuBarModel::setMacMainMenu(model, model != nullptr ? &applicationMenu : nullptr);
    if (model == nullptr)
        return;

    // JUCE puts the items at the top of the application menu, in their order, and sets no
    // shortcut there. It builds this menu again only in setMacMainMenu.
    const int position = positionOf(applicationMenu, settingsItem);
    NSMenu* const menu = [[[NSApp mainMenu] itemAtIndex:0] submenu];
    if (position < 0 || menu == nil || position >= [menu numberOfItems])
        return;
    NSMenuItem* const item = [menu itemAtIndex:position];
    [item setKeyEquivalent:@","];
    [item setKeyEquivalentModifierMask:NSEventModifierFlagCommand];
}

} // namespace daw
