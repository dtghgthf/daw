// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw {

struct Shortcut {
    juce::String action;
    // The key as the platform shows it, or the text for none.
    juce::String key;
    bool assigned = false;
};

struct ShortcutGroup {
    juce::String name;
    std::vector<Shortcut> shortcuts;
};

// Every action registered with commands and its key, by group in the order of registration.
[[nodiscard]] std::vector<ShortcutGroup>
shortcutGroups(const juce::ApplicationCommandManager& commands, const Language& language);

// The shortcut settings: every action with its key, by group. The keys come from the shortcuts
// config file and can't be changed here yet.
class ShortcutSettings final : public juce::Component {
public:
    // The settings keep a reference to look.
    ShortcutSettings(const juce::ApplicationCommandManager& commands, const Language& language,
                     const Theme& look);

    void paint(juce::Graphics& g) override;

private:
    const Theme* theme;
    std::vector<ShortcutGroup> groups;
};

} // namespace daw
