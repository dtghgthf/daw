// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Actions.h"
#include "app/ConfigFile.h"
#include "app/Language.h"
#include "app/ShortcutSettings.h"

#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace daw::test {

namespace {

const juce::KeyPress settingsKey(',', juce::ModifierKeys::commandModifier, 0);

// The groups of all actions, with a key only for the settings.
std::vector<ShortcutGroup> groupsWithSettingsKey() {
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    REQUIRE(
        language.load(juce::File(DAW_CONFIG_DIRECTORY).getChildFile("languages/en.json")).problem ==
        ConfigProblem::none);
    ShortcutsConfig shortcuts;
    shortcuts.keys[Action::appSettings] = settingsKey;
    juce::ApplicationCommandManager commands;
    for (const NamedAction& named : namedActions)
        commands.registerCommand(commandInfo(named.action, language, shortcuts));
    return shortcutGroups(commands, language);
}

} // namespace

TEST_CASE("The shortcut settings list every action by group", "[app][settings]") {
    const std::vector<ShortcutGroup> groups = groupsWithSettingsKey();

    REQUIRE(groups.size() == 6);
    CHECK(groups[0].name == "Application");
    CHECK(groups[0].shortcuts.size() == 1);
    CHECK(groups[1].name == "View");
    CHECK(groups[1].shortcuts.size() == 2);
    CHECK(groups[2].name == "Track");
    CHECK(groups[2].shortcuts.size() == 1);
    CHECK(groups[3].name == "Bus");
    CHECK(groups[3].shortcuts.size() == 1);
    CHECK(groups[4].name == "Track or bus");
    CHECK(groups[4].shortcuts.size() == 2);
    CHECK(groups[5].name == "Mixer");
    CHECK(groups[5].shortcuts.size() == 2);
}

TEST_CASE("The shortcut settings show each action's key or that it has none", "[app][settings]") {
    const std::vector<ShortcutGroup> groups = groupsWithSettingsKey();

    REQUIRE(groups.size() == 6);
    REQUIRE(!groups[0].shortcuts.empty());
    CHECK(groups[0].shortcuts[0].action == "Settings" + juce::String::charToString(0x2026));
    CHECK(groups[0].shortcuts[0].assigned);
    CHECK(groups[0].shortcuts[0].key == settingsKey.getTextDescriptionWithIcons());
    REQUIRE(!groups[1].shortcuts.empty());
    CHECK(!groups[1].shortcuts[0].assigned);
    CHECK(groups[1].shortcuts[0].key == "None");
}

} // namespace daw::test
