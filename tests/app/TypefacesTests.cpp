// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Theme.h"
#include "app/Typefaces.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

const char* const missingFamily = "No Such Typeface 7F3A";

} // namespace

TEST_CASE("The shipped typefaces load", "[app][typefaces]") {
    Typefaces typefaces;

    CHECK(typefaces.load(juce::File(DAW_FONT_DIRECTORY)).isEmpty());
    CHECK(isTypefaceAvailable("Space Grotesk"));
    CHECK(isTypefaceAvailable("Necto Mono"));
}

TEST_CASE("The shipped themes name shipped typefaces", "[app][typefaces]") {
    Typefaces typefaces;
    REQUIRE(typefaces.load(juce::File(DAW_FONT_DIRECTORY)).isEmpty());
    const juce::File folder = juce::File(DAW_CONFIG_DIRECTORY).getChildFile("themes");

    for (const juce::File& file : folder.findChildFiles(juce::File::findFiles, false, "*.json")) {
        Theme theme;
        REQUIRE(loadTheme(file, theme).problem == ConfigProblem::none);
        INFO(file.getFileName());
        CHECK(isTypefaceAvailable(theme.type.textFamily));
        CHECK(isTypefaceAvailable(theme.type.valueFamily));
    }
}

TEST_CASE("The closest style is found by weight", "[app][typefaces]") {
    Typefaces typefaces;
    REQUIRE(typefaces.load(juce::File(DAW_FONT_DIRECTORY)).isEmpty());

    CHECK(closestStyle("Space Grotesk", 400) == "Regular");
    CHECK(closestStyle("Space Grotesk", 500) == "Medium");
    CHECK(closestStyle("Space Grotesk", 600) == "SemiBold");
    CHECK(closestStyle("Space Grotesk", 900) == "SemiBold");
    CHECK(closestStyle("Space Grotesk", 100) == "Regular");
    CHECK(closestStyle("Necto Mono", 600) == "Regular");
}

TEST_CASE("A missing family is replaced by the shipped one", "[app][typefaces]") {
    Typefaces typefaces;
    REQUIRE(typefaces.load(juce::File(DAW_FONT_DIRECTORY)).isEmpty());
    const ThemeType shipped{.textFamily = "Space Grotesk", .valueFamily = "Necto Mono"};

    SECTION("Both available") {
        ThemeType type{.textFamily = "Necto Mono", .valueFamily = "Space Grotesk"};
        const ConfigError error = replaceMissingTypefaces(type, shipped);

        CHECK(error.problem == ConfigProblem::none);
        CHECK(type.textFamily == "Necto Mono");
        CHECK(type.valueFamily == "Space Grotesk");
    }
    SECTION("Text family missing") {
        ThemeType type{.textFamily = missingFamily, .valueFamily = "Space Grotesk"};
        const ConfigError error = replaceMissingTypefaces(type, shipped);

        CHECK(error.problem == ConfigProblem::missingTypeface);
        CHECK(error.detail == "type.textFamily");
        CHECK(type.textFamily == "Space Grotesk");
        CHECK(type.valueFamily == "Space Grotesk");
    }
    SECTION("Both missing") {
        ThemeType type{.textFamily = missingFamily, .valueFamily = missingFamily};
        const ConfigError error = replaceMissingTypefaces(type, shipped);

        CHECK(error.problem == ConfigProblem::missingTypeface);
        CHECK(error.detail == "type.textFamily, type.valueFamily");
        CHECK(type.textFamily == "Space Grotesk");
        CHECK(type.valueFamily == "Necto Mono");
    }
}

} // namespace daw::test
