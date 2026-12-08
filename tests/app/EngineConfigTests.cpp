// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/EngineConfig.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

ConfigError loadText(EngineConfig& config, const juce::String& text) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(text));
    return loadEngineConfig(file.getFile(), config);
}

} // namespace

TEST_CASE("An engine config file sets the ramp length and the pan law", "[app][engine-config]") {
    EngineConfig config;
    const ConfigError error =
        loadText(config, R"({ "version": 1, "rampMilliseconds": 2.5, "panLawDecibels": -4.5 })");

    CHECK(error.problem == ConfigProblem::none);
    CHECK(config.rampMilliseconds == 2.5);
    CHECK(config.panLawDecibels == Catch::Approx(-4.5));
}

TEST_CASE("An invalid ramp length leaves the engine config unchanged", "[app][engine-config]") {
    EngineConfig config{.rampMilliseconds = 10.0, .panLawDecibels = -3.0};
    juce::String ramp;

    SECTION("Negative") { ramp = "-1"; }
    SECTION("Above the limit") { ramp = "1001"; }
    SECTION("Not a number") { ramp = R"("10")"; }

    const ConfigError error = loadText(
        config, R"({ "version": 1, "panLawDecibels": -6, "rampMilliseconds": )" + ramp + " }");

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == "rampMilliseconds");
    CHECK(config.rampMilliseconds == 10.0);
    CHECK(config.panLawDecibels == Catch::Approx(-3.0));
}

TEST_CASE("An invalid pan law leaves the engine config unchanged", "[app][engine-config]") {
    EngineConfig config{.rampMilliseconds = 10.0, .panLawDecibels = -3.0};
    juce::String panLaw;

    SECTION("Missing") { panLaw = ""; }
    SECTION("Below −6 dB") { panLaw = R"(, "panLawDecibels": -6.5)"; }
    SECTION("Above −3 dB") { panLaw = R"(, "panLawDecibels": 0)"; }
    SECTION("Not a number") { panLaw = R"(, "panLawDecibels": "-3")"; }

    const ConfigError error =
        loadText(config, R"({ "version": 1, "rampMilliseconds": 2.5)" + panLaw + " }");

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == "panLawDecibels");
    CHECK(config.rampMilliseconds == 10.0);
    CHECK(config.panLawDecibels == Catch::Approx(-3.0));
}

TEST_CASE("The shipped engine config file loads", "[app][engine-config]") {
    EngineConfig config;
    const ConfigError error = loadEngineConfig(
        juce::File(DAW_CONFIG_DIRECTORY).getChildFile("engine/default.json"), config);

    CHECK(error.problem == ConfigProblem::none);
    CHECK(config.rampMilliseconds == 10.0);
    CHECK(config.panLawDecibels == Catch::Approx(-3.0));
}

} // namespace daw::test
