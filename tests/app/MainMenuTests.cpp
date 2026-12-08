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

struct Item {
    juce::String text;
    int id = 0;
    const juce::ApplicationCommandManager* commands = nullptr;
};

juce::Array<Item> itemsOf(const juce::PopupMenu& menu) {
    juce::Array<Item> items;
    for (juce::PopupMenu::MenuItemIterator iterator(menu); iterator.next();) {
        const juce::PopupMenu::Item& item = iterator.getItem();
        items.add({.text = item.text, .id = item.itemID, .commands = item.commandManager});
    }
    return items;
}

// A menu on commands that have every action registered.
class TestMenu {
public:
    TestMenu() {
        REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
                ConfigProblem::none);
        for (const NamedAction& named : namedActions)
            commands.registerCommand(commandInfo(named.action, language, {}));
    }

    [[nodiscard]] MainMenu& menu() { return mainMenu; }
    [[nodiscard]] const juce::ApplicationCommandManager& manager() const { return commands; }

private:
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    juce::ApplicationCommandManager commands;
    MainMenu mainMenu{language, commands};
};

juce::String withEllipsis(const juce::String& text) {
    return text + juce::String::charToString(0x2026);
}

} // namespace

TEST_CASE("The application menu holds the settings action", "[app][menu]") {
    TestMenu test;

    const juce::Array<Item> items = itemsOf(test.menu().applicationMenu());

    REQUIRE(items.size() == 1);
    CHECK(items[0].text == withEllipsis("Settings"));
    CHECK(items[0].id == static_cast<int>(Action::appSettings));
    CHECK(items[0].commands == &test.manager());
}

TEST_CASE("The view menu opens the routing and the theme settings", "[app][menu]") {
    TestMenu test;

    CHECK(test.menu().getMenuBarNames() == juce::StringArray{"View"});
    const juce::Array<Item> items = itemsOf(test.menu().getMenuForIndex(0, "View"));

    REQUIRE(items.size() == 2);
    CHECK(items[0].text == withEllipsis("Routing"));
    CHECK(items[0].id == static_cast<int>(Action::viewRouting));
    CHECK(items[1].text == withEllipsis("Theme"));
    CHECK(items[1].id == static_cast<int>(Action::viewTheme));
    CHECK(items[1].commands == &test.manager());
}

} // namespace daw::test
