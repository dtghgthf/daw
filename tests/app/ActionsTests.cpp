// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Actions.h"
#include "app/ConfigFile.h"
#include "app/Language.h"

#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

juce::File shippedConfig() { return {DAW_CONFIG_DIRECTORY}; }

ConfigError loadText(ShortcutsConfig& config, const juce::String& shortcuts) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(R"({ "version": 2, "shortcuts": )" + shortcuts + " }"));
    return loadShortcutsConfig(file.getFile(), config);
}

ShortcutsConfig settingsOnKey(const juce::KeyPress& key) {
    ShortcutsConfig config;
    config.keys[Action::appSettings] = key;
    return config;
}

} // namespace

TEST_CASE("The shipped shortcuts open the settings with Cmd+, and delete a strip with Backspace",
          "[app][actions]") {
    ShortcutsConfig config;
    REQUIRE(loadShortcutsConfig(shippedConfig().getChildFile("shortcuts/default.json"), config)
                .problem == ConfigProblem::none);

    REQUIRE(config.keys.size() == 2);
    CHECK(config.keys[Action::appSettings] ==
          juce::KeyPress(',', juce::ModifierKeys::commandModifier, 0));
    CHECK(config.keys[Action::stripDelete] == juce::KeyPress(juce::KeyPress::backspaceKey));
}

TEST_CASE("A version 1 shortcuts config file is read with the new action names", "[app][actions]") {
    ShortcutsConfig config;
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(
        R"({ "version": 1, "shortcuts": { "track.rename": "F2", "track.delete": "backspace" } })"));

    REQUIRE(loadShortcutsConfig(file.getFile(), config).problem == ConfigProblem::none);

    CHECK(config.keys[Action::stripRename] == juce::KeyPress(juce::KeyPress::F2Key));
    CHECK(config.keys[Action::stripDelete] == juce::KeyPress(juce::KeyPress::backspaceKey));
}

TEST_CASE("A shortcuts config file reads keys as JUCE describes them", "[app][actions]") {
    juce::String description;
    juce::KeyPress expected;

    SECTION("A character with modifiers") {
        description = "shift + command + S";
        expected = juce::KeyPress(
            'S', juce::ModifierKeys::shiftModifier | juce::ModifierKeys::commandModifier, 0);
    }
    SECTION("A key name") {
        description = "backspace";
        expected = juce::KeyPress(juce::KeyPress::backspaceKey);
    }
    SECTION("A function key") {
        description = "option + F5";
        expected = juce::KeyPress(juce::KeyPress::F5Key, juce::ModifierKeys::altModifier, 0);
    }

    ShortcutsConfig config;
    REQUIRE(loadText(config, R"({ "app.settings": ")" + description + R"(" })").problem ==
            ConfigProblem::none);
    CHECK(config.keys[Action::appSettings] == expected);
}

TEST_CASE("A shortcuts config file without an action leaves it without a key", "[app][actions]") {
    ShortcutsConfig config = settingsOnKey(juce::KeyPress('K'));

    REQUIRE(loadText(config, "{}").problem == ConfigProblem::none);
    CHECK(config.keys.empty());
}

TEST_CASE("An invalid shortcut leaves the shortcuts unchanged", "[app][actions]") {
    ShortcutsConfig config = settingsOnKey(juce::KeyPress('K'));
    juce::String shortcuts;
    juce::String path = "shortcuts.app.settings";

    SECTION("No shortcuts object") {
        shortcuts = "[]";
        path = "shortcuts";
    }
    SECTION("An unknown action") {
        shortcuts = R"({ "app.unknown": "F1" })";
        path = "shortcuts.app.unknown";
    }
    SECTION("Not a string") { shortcuts = R"({ "app.settings": 5 })"; }
    SECTION("An empty key") { shortcuts = R"({ "app.settings": "" })"; }
    SECTION("A key JUCE doesn't name") { shortcuts = R"({ "app.settings": "command + comma" })"; }
    SECTION("An unknown modifier") { shortcuts = R"({ "app.settings": "hyper + K" })"; }

    const ConfigError error = loadText(config, shortcuts);

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == path);
    REQUIRE(config.keys.size() == 1);
    CHECK(config.keys[Action::appSettings] == juce::KeyPress('K'));
}

TEST_CASE("Every action has a text in the language file", "[app][actions]") {
    Language language;
    REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
            ConfigProblem::none);

    for (const NamedAction& named : namedActions) {
        const juce::ApplicationCommandInfo info = commandInfo(named.action, language, {});
        CHECK(!info.shortName.startsWith("action."));
    }
}

TEST_CASE("The command of an action has its text and its key", "[app][actions]") {
    Language language;
    REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
            ConfigProblem::none);
    const juce::KeyPress key(',', juce::ModifierKeys::commandModifier, 0);

    const juce::ApplicationCommandInfo info =
        commandInfo(Action::appSettings, language, settingsOnKey(key));

    CHECK(info.commandID == static_cast<juce::CommandID>(Action::appSettings));
    CHECK(info.shortName == "Settings" + juce::String::charToString(0x2026));
    CHECK(info.defaultKeypresses == juce::Array<juce::KeyPress>{key});
    CHECK(commandInfo(Action::appSettings, language, {}).defaultKeypresses.isEmpty());
}

} // namespace daw::test
