// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"
#include "app/Language.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <map>
#include <string_view>

namespace daw {

// The actions a user can start from a menu or with a key. Each value is the action's command id in
// JUCE's ApplicationCommandManager.
enum class Action : juce::CommandID {
    appSettings = 1,
};

// The name of an action is its key in the shortcuts config files and, after "action.", in the
// language file.
struct NamedAction {
    Action action;
    std::string_view name;
};

inline constexpr std::array namedActions{
    NamedAction{.action = Action::appSettings, .name = "app.settings"},
};

// The settings of a shortcuts config file: the key of each action that has one.
struct ShortcutsConfig {
    std::map<Action, juce::KeyPress> keys;
};

inline constexpr int newestShortcutsConfigVersion = 1;

// A key is written as JUCE describes it on macOS: any of the modifiers "ctrl", "shift", "option"
// and "command", each followed by " + ", then one character or a key name such as "backspace" or
// "F5". Two actions can't share a key. On error the settings stay as they were.
[[nodiscard]] ConfigError loadShortcutsConfig(const juce::File& file, ShortcutsConfig& config);

// The name, menu text and key of an action, for a command target's getCommandInfo().
[[nodiscard]] juce::ApplicationCommandInfo commandInfo(Action action, const Language& language,
                                                       const ShortcutsConfig& shortcuts);

} // namespace daw
