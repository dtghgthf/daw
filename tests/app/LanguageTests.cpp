// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Language.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

ConfigError loadText(Language& language, const juce::String& text) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(text));
    return language.load(file.getFile());
}

constexpr const char* validFile = R"({
    "version": 1,
    "texts": { "routing.inputs": "Inputs", "config.cannotRead": "{file} can't be read." },
    "juce": { "Reset Device": "Reset device", "Say \"hi\"": "Say \"hello\"" }
})";

} // namespace

TEST_CASE("A language returns its texts and the id of a missing one", "[app][language]") {
    Language language;
    REQUIRE(loadText(language, validFile).problem == ConfigProblem::none);

    CHECK(language.text("routing.inputs") == "Inputs");
    CHECK(language.text("routing.outputs") == "routing.outputs");
}

TEST_CASE("A language reaches JUCE's texts", "[app][language]") {
    Language language;
    REQUIRE(loadText(language, validFile).problem == ConfigProblem::none);

    const juce::LocalisedStrings strings(language.juceTranslations(), false);

    CHECK(strings.translate("Reset Device") == "Reset device");
    CHECK(strings.translate("Say \"hi\"") == "Say \"hello\"");
    CHECK(strings.translate("Test") == "Test");
}

TEST_CASE("A language file with an invalid section is rejected", "[app][language]") {
    Language language;
    REQUIRE(loadText(language, validFile).problem == ConfigProblem::none);

    SECTION("A text that isn't a string") {
        const ConfigError error =
            loadText(language, R"({ "version": 1, "texts": { "a": 5 }, "juce": {} })");
        CHECK(error.problem == ConfigProblem::invalidValue);
        CHECK(error.detail == "texts.a");
    }
    SECTION("A missing section") {
        const ConfigError error = loadText(language, R"({ "version": 1, "texts": {} })");
        CHECK(error.problem == ConfigProblem::invalidValue);
        CHECK(error.detail == "juce");
    }

    // The language keeps its last valid texts.
    CHECK(language.text("routing.inputs") == "Inputs");
}

TEST_CASE("A config error is described with file and detail", "[app][language]") {
    Language language;
    REQUIRE(loadText(language, validFile).problem == ConfigProblem::none);
    const juce::File file("/folder/theme.json");

    CHECK(
        describeConfigError(language, file, {.problem = ConfigProblem::cannotRead, .detail = {}}) ==
        "/folder/theme.json can't be read.");
    // Without a text, the id shows which one is missing, and the file and detail still show the
    // problem.
    CHECK(describeConfigError(language, file,
                              {.problem = ConfigProblem::invalidValue, .detail = "x"}) ==
          "config.invalidValue: /folder/theme.json (x)");
}

TEST_CASE("A broken language file is described without texts", "[app][language]") {
    const Language empty;
    const juce::File file("/folder/en.json");

    CHECK(describeConfigError(empty, file,
                              {.problem = ConfigProblem::invalidJson, .detail = "3:5: error"}) ==
          "config.invalidJson: /folder/en.json (3:5: error)");
    CHECK(describeConfigError(empty, file, {.problem = ConfigProblem::cannotRead, .detail = {}}) ==
          "config.cannotRead: /folder/en.json");
}

TEST_CASE("The shipped language files are valid", "[app][language]") {
    const juce::File folder = juce::File(DAW_CONFIG_DIRECTORY).getChildFile("languages");
    const juce::Array<juce::File> files =
        folder.findChildFiles(juce::File::findFiles, false, "*.json");
    REQUIRE(!files.isEmpty());

    for (const juce::File& file : files) {
        Language language;
        const ConfigError error = language.load(file);
        INFO(file.getFullPathName() << ": " << error.detail);
        CHECK(error.problem == ConfigProblem::none);
    }
}

} // namespace daw::test
