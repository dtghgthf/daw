// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Language.h"
#include "app/Theme.h"
#include "app/ThemeSettings.h"

#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

juce::File shippedConfig() { return {DAW_CONFIG_DIRECTORY}; }

juce::ToggleButton& switchFor(const ThemeSettings& settings, const juce::String& file) {
    for (juce::Component* child : settings.getChildren()) {
        if (child->getComponentID() == file) {
            auto* const button = dynamic_cast<juce::ToggleButton*>(child);
            REQUIRE(button != nullptr);
            return *button;
        }
    }
    FAIL("No switch for " << file);
    throw;
}

} // namespace

TEST_CASE("The theme settings offer the shipped themes by name", "[app][settings]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Language language;
    REQUIRE(language.load(shippedConfig().getChildFile("languages/en.json")).problem ==
            ConfigProblem::none);
    const juce::File folder = shippedConfig().getChildFile("themes");
    juce::File chosen;
    ThemeSettings settings(language, Theme{}, folder,
                           [&chosen](const juce::File& file) { chosen = file; });
    settings.setCurrentTheme(folder.getChildFile("neutral-dark.json"));

    CHECK(settings.getNumChildComponents() == 2);
    const juce::ToggleButton& console = switchFor(settings, "console");
    CHECK(console.getButtonText() == "Console");
    CHECK(!console.getToggleState());
    const juce::ToggleButton& neutralDark = switchFor(settings, "neutral-dark");
    CHECK(neutralDark.getButtonText() == "Neutral dark");
    CHECK(neutralDark.getToggleState());

    console.onClick();
    CHECK(chosen == folder.getChildFile("console.json"));
    // The switch waits until the theme is loaded.
    CHECK(!console.getToggleState());
}

} // namespace daw::test
