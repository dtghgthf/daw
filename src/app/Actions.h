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
    viewRouting,
    viewTheme,
    trackAdd,
    busAdd,
    stripRename,
    stripDelete,
    mixerShowSoloBus,
    mixerFixBuses,
};

// The name of an action is its key in the shortcuts config files and, after "action.", in the
// language file. The part before the dot is its group, whose name the language file holds after
// "actionGroup.".
struct NamedAction {
    Action action;
    std::string_view name;
};

inline constexpr std::array namedActions{
    NamedAction{.action = Action::appSettings, .name = "app.settings"},
    NamedAction{.action = Action::viewRouting, .name = "view.routing"},
    NamedAction{.action = Action::viewTheme, .name = "view.theme"},
    NamedAction{.action = Action::trackAdd, .name = "track.add"},
    NamedAction{.action = Action::busAdd, .name = "bus.add"},
    NamedAction{.action = Action::stripRename, .name = "strip.rename"},
    NamedAction{.action = Action::stripDelete, .name = "strip.delete"},
    NamedAction{.action = Action::mixerShowSoloBus, .name = "mixer.showSoloBus"},
    NamedAction{.action = Action::mixerFixBuses, .name = "mixer.fixBuses"},
};

// The settings of a shortcuts config file: the key of each action that has one.
struct ShortcutsConfig {
    std::map<Action, juce::KeyPress> keys;
};

inline constexpr int newestShortcutsConfigVersion = 2;

// A key is written as JUCE describes it on macOS: any of the modifiers "ctrl", "shift", "option"
// and "command", each followed by " + ", then one character or a key name such as "backspace" or
// "F5". Two actions can't share a key. Version 2 renamed "track.rename" and "track.delete" to
// "strip.rename" and "strip.delete"; a version 1 file is read with the new names. On error the
// settings stay as they were.
[[nodiscard]] ConfigError loadShortcutsConfig(const juce::File& file, ShortcutsConfig& config);

// The name, menu text and key of an action, for a command target's getCommandInfo().
[[nodiscard]] juce::ApplicationCommandInfo commandInfo(Action action, const Language& language,
                                                       const ShortcutsConfig& shortcuts);

} // namespace daw
