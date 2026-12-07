// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Theme.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

ConfigError loadText(Theme& theme, const juce::String& text) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(text));
    return loadTheme(file.getFile(), theme);
}

} // namespace

TEST_CASE("A theme file sets the colours", "[app][theme]") {
    Theme theme;
    const ConfigError error =
        loadText(theme,
                 R"({ "version": 1, "colours": { "background": "#323E44", "accent": "#1a2FBF",
                                        "textOnAccent": "#FFFFFF" } })");

    CHECK(error.problem == ConfigProblem::none);
    CHECK(theme.background == juce::Colour(0xff323e44));
    CHECK(theme.accent == juce::Colour(0xff1a2fbf));
    CHECK(theme.textOnAccent == juce::Colours::white);
}

TEST_CASE("A theme file with an invalid colour leaves the theme unchanged", "[app][theme]") {
    Theme theme{.background = juce::Colours::green,
                .accent = juce::Colours::red,
                .textOnAccent = juce::Colours::black};
    juce::String accent;

    SECTION("Without #") { accent = R"("1A2FBF")"; }
    SECTION("Too short") { accent = R"("#1A2FB")"; }
    SECTION("Not hexadecimal") { accent = R"("#1A2FBG")"; }
    SECTION("Not a string") { accent = "5"; }

    const ConfigError error =
        loadText(theme, R"({ "version": 1, "colours": { "background": "#323E44", "accent": )" +
                            accent + R"(, "textOnAccent": "#FFFFFF" } })");

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == "colours.accent");
    CHECK(theme.background == juce::Colours::green);
    CHECK(theme.accent == juce::Colours::red);
    CHECK(theme.textOnAccent == juce::Colours::black);
}

TEST_CASE("A theme file without a background is rejected", "[app][theme]") {
    Theme theme;
    const ConfigError error = loadText(
        theme,
        R"({ "version": 1, "colours": { "accent": "#1A2FBF", "textOnAccent": "#FFFFFF" } })");

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == "colours.background");
}

TEST_CASE("The shipped themes are valid", "[app][theme]") {
    const juce::File folder = juce::File(DAW_CONFIG_DIRECTORY).getChildFile("themes");
    const juce::Array<juce::File> files =
        folder.findChildFiles(juce::File::findFiles, false, "*.json");
    REQUIRE(!files.isEmpty());

    for (const juce::File& file : files) {
        Theme theme;
        const ConfigError error = loadTheme(file, theme);
        INFO(file.getFullPathName() << ": " << error.detail);
        CHECK(error.problem == ConfigProblem::none);
    }
}

} // namespace daw::test
