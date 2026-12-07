// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

ConfigError readText(const juce::String& text, juce::var& content) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(text));
    return readConfigFile(file.getFile(), 1, content);
}

} // namespace

TEST_CASE("A valid config file is read", "[app][config]") {
    juce::var content;
    const ConfigError error = readText(R"({ "version": 1, "value": 5 })", content);

    CHECK(error.problem == ConfigProblem::none);
    CHECK(static_cast<int>(content["value"]) == 5);
}

TEST_CASE("Config file problems are reported", "[app][config]") {
    juce::var content;

    SECTION("Missing file") {
        const juce::File missing = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                       .getNonexistentChildFile("daw", ".json");
        CHECK(readConfigFile(missing, 1, content).problem == ConfigProblem::cannotRead);
    }
    SECTION("Invalid JSON, with line and column") {
        const ConfigError error = readText("{\n  \"version\" 1\n}", content);
        CHECK(error.problem == ConfigProblem::invalidJson);
        CHECK(error.detail.startsWith("2:"));
    }
    SECTION("No object") {
        CHECK(readText("[1, 2]", content).problem == ConfigProblem::notAnObject);
    }
    SECTION("No version") {
        CHECK(readText(R"({ "value": 5 })", content).problem == ConfigProblem::invalidVersion);
    }
    SECTION("A version below 1") {
        CHECK(readText(R"({ "version": 0 })", content).problem == ConfigProblem::invalidVersion);
    }
    SECTION("A version that isn't a whole number") {
        CHECK(readText(R"({ "version": "1" })", content).problem == ConfigProblem::invalidVersion);
    }
    SECTION("A newer version") {
        const ConfigError error = readText(R"({ "version": 2 })", content);
        CHECK(error.problem == ConfigProblem::newerVersion);
        CHECK(error.detail == "2");
    }

    CHECK(content.isVoid());
}

} // namespace daw::test
