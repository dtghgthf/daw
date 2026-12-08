// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/ControlsConfig.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

namespace daw::test {

namespace {

ConfigError loadText(ControlsConfig& config, const juce::String& fader) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(R"({ "version": 1, "fader": )" + fader + " }"));
    return loadControlsConfig(file.getFile(), config);
}

ControlsConfig shippedConfig() {
    ControlsConfig config;
    REQUIRE(loadControlsConfig(
                juce::File(DAW_CONFIG_DIRECTORY).getChildFile("controls/default.json"), config)
                .problem == ConfigProblem::none);
    return config;
}

} // namespace

TEST_CASE("The shipped controls config sets the fader of the design", "[app][controls]") {
    const FaderBehaviour fader = shippedConfig().fader;

    CHECK(fader.unityPosition == Catch::Approx(0.75));
    CHECK(fader.topDecibels == Catch::Approx(6.0));
    CHECK(fader.decadeDecibels == Catch::Approx(60.0));
    CHECK(fader.doubleClickDecibels == Catch::Approx(0.0));
    CHECK(fader.fineDivisor == Catch::Approx(10.0));
}

TEST_CASE("An invalid controls config leaves the settings unchanged", "[app][controls]") {
    ControlsConfig config;
    config.fader.fineDivisor = 3.0;
    juce::String fader;
    juce::String path;

    SECTION("Unity position 0") {
        fader = R"({ "unityPosition": 0, "topDecibels": 6, "decadeDecibels": 60,
                     "doubleClickDecibels": 0, "fineDivisor": 10 })";
        path = "fader.unityPosition";
    }
    SECTION("Unity position above the top") {
        fader = R"({ "unityPosition": 1.5, "topDecibels": 6, "decadeDecibels": 60,
                     "doubleClickDecibels": 0, "fineDivisor": 10 })";
        path = "fader.unityPosition";
    }
    SECTION("Top above the connection limit") {
        fader = R"({ "unityPosition": 0.75, "topDecibels": 12, "decadeDecibels": 60,
                     "doubleClickDecibels": 0, "fineDivisor": 10 })";
        path = "fader.topDecibels";
    }
    SECTION("Decade of 0 dB") {
        fader = R"({ "unityPosition": 0.75, "topDecibels": 6, "decadeDecibels": 0,
                     "doubleClickDecibels": 0, "fineDivisor": 10 })";
        path = "fader.decadeDecibels";
    }
    SECTION("Double-click above the top") {
        fader = R"({ "unityPosition": 0.75, "topDecibels": 6, "decadeDecibels": 60,
                     "doubleClickDecibels": 7, "fineDivisor": 10 })";
        path = "fader.doubleClickDecibels";
    }
    SECTION("Fine divisor below 1") {
        fader = R"({ "unityPosition": 0.75, "topDecibels": 6, "decadeDecibels": 60,
                     "doubleClickDecibels": 0, "fineDivisor": 0.5 })";
        path = "fader.fineDivisor";
    }
    SECTION("Missing value") {
        fader = R"({ "unityPosition": 0.75, "topDecibels": 6, "decadeDecibels": 60,
                     "doubleClickDecibels": 0 })";
        path = "fader.fineDivisor";
    }
    SECTION("Text instead of a number") {
        fader = R"({ "unityPosition": 0.75, "topDecibels": "6", "decadeDecibels": 60,
                     "doubleClickDecibels": 0, "fineDivisor": 10 })";
        path = "fader.topDecibels";
    }

    const ConfigError error = loadText(config, fader);

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == path);
    CHECK(config.fader.fineDivisor == Catch::Approx(3.0));
}

TEST_CASE("The fader taper puts 0 dB at three quarters and +6 dB at the top", "[app][controls]") {
    const FaderBehaviour fader = shippedConfig().fader;

    CHECK(faderPosition(fader, -std::numeric_limits<double>::infinity()) == Catch::Approx(0.0));
    CHECK(faderPosition(fader, -60.0) == Catch::Approx(0.075));
    CHECK(faderPosition(fader, 0.0) == Catch::Approx(0.75));
    CHECK(faderPosition(fader, 3.0) == Catch::Approx(0.875));
    CHECK(faderPosition(fader, 6.0) == Catch::Approx(1.0));
    CHECK(faderPosition(fader, 10.0) == Catch::Approx(1.0));

    CHECK(std::isinf(faderDecibels(fader, 0.0)));
    CHECK(faderDecibels(fader, 0.075) == Catch::Approx(-60.0));
    CHECK(faderDecibels(fader, 0.75) == Catch::Approx(0.0).margin(1e-12));
    CHECK(faderDecibels(fader, 0.875) == Catch::Approx(3.0));
    CHECK(faderDecibels(fader, 1.0) == Catch::Approx(6.0));
}

TEST_CASE("The fader taper turns positions into levels and back", "[app][controls]") {
    const FaderBehaviour fader = shippedConfig().fader;

    for (const double position : {0.01, 0.2, 0.5, 0.74, 0.76, 0.9, 0.99})
        CHECK(faderPosition(fader, faderDecibels(fader, position)) == Catch::Approx(position));
}

TEST_CASE("Without a controls config the fader position is the level factor", "[app][controls]") {
    const FaderBehaviour fader;

    CHECK(faderPosition(fader, -6.0206) == Catch::Approx(0.5).epsilon(1e-4));
    CHECK(faderPosition(fader, 6.0) == Catch::Approx(1.0));
    CHECK(faderDecibels(fader, 0.1) == Catch::Approx(-20.0));
}

} // namespace daw::test
