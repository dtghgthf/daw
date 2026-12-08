// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Actions.h"
#include "app/ConfigFile.h"
#include "app/Language.h"
#include "app/MainMenu.h"

#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

juce::File shippedConfig() { return {DAW_CONFIG_DIRECTORY}; }

struct ThemeItem {
    juce::String name;
    bool ticked = false;
    int id = 0;
};

// The items of View > Theme.
juce::Array<ThemeItem> themeItems(MainMenu& menu) {
    juce::Array<ThemeItem> items;
    const juce::PopupMenu viewMenu = menu.getMenuForIndex(0, {});
    for (juce::PopupMenu::MenuItemIterator view(viewMenu); view.next();) {
        if (view.getItem().subMenu == nullptr)
            continue;
        for (juce::PopupMenu::MenuItemIterator theme(*view.getItem().subMenu); theme.next();) {
            const juce::PopupMenu::Item& item = theme.getItem();
            items.add({.name = item.text, .ticked = item.isTicked, .id = item.itemID});
        }
    }
    return items;
}

} // namespace

TEST_CASE("The theme menu lists the shipped themes by name", "[app][menu]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
            ConfigProblem::none);
    const juce::File folder = shippedConfig().getChildFile("themes");
    juce::File chosen;
    juce::ApplicationCommandManager commands;
    MainMenu menu(language, folder, [&chosen](const juce::File& file) { chosen = file; }, commands);
    menu.setCurrentTheme(folder.getChildFile("neutral-dark.json"));

    CHECK(menu.getMenuBarNames() == juce::StringArray{"View"});
    const juce::Array<ThemeItem> items = themeItems(menu);
    REQUIRE(items.size() == 2);
    CHECK(items[0].name == "Console");
    CHECK(!items[0].ticked);
    CHECK(items[1].name == "Neutral dark");
    CHECK(items[1].ticked);

    menu.menuItemSelected(items[0].id, 0);
    CHECK(chosen == folder.getChildFile("console.json"));
}

TEST_CASE("Every shipped theme has a name in the language file", "[app][menu]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
            ConfigProblem::none);
    juce::ApplicationCommandManager commands;
    MainMenu menu(
        language, shippedConfig().getChildFile("themes"),
        []([[maybe_unused]] const juce::File& file) {}, commands);

    for (const ThemeItem& item : themeItems(menu))
        CHECK(!item.name.startsWith("theme."));
}

TEST_CASE("The application menu holds the settings action", "[app][menu]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
            ConfigProblem::none);
    juce::ApplicationCommandManager commands;
    commands.registerCommand(commandInfo(Action::appSettings, language, {}));
    const MainMenu menu(
        language, shippedConfig().getChildFile("themes"),
        []([[maybe_unused]] const juce::File& file) {}, commands);

    const juce::PopupMenu applicationMenu = menu.applicationMenu();
    juce::PopupMenu::MenuItemIterator items(applicationMenu);
    REQUIRE(items.next());
    const juce::PopupMenu::Item& settings = items.getItem();
    CHECK(settings.text == "Settings" + juce::String::charToString(0x2026));
    CHECK(settings.itemID == static_cast<int>(Action::appSettings));
    CHECK(settings.commandManager == &commands);
    CHECK(!items.next());
}

} // namespace daw::test
