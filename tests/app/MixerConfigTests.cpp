// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/MixerConfig.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

ConfigError loadText(MixerConfig& config, const juce::String& text) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(text));
    return loadMixerConfig(file.getFile(), config);
}

// A valid file with one value replaced: section.name set to value.
juce::String fileWith(const juce::String& path, const juce::String& value) {
    juce::String text = R"({ "version": 2,
        "newTrack": { "faderDecibels": -6, "pan": -0.5, "muted": true },
        "newBus": { "faderDecibels": -4, "sendTap": "post", "feedsMaster": true },
        "buses": { "atRight": true },
        "master": { "faderDecibels": -2 },
        "soloBus": { "mode": "afl", "levelDecibels": -10, "visible": true } })";
    if (path.isEmpty())
        return text;
    const juce::String section = path.upToFirstOccurrenceOf(".", false, false);
    const juce::String name = path.fromFirstOccurrenceOf(".", false, false);
    const int start = text.indexOf(text.indexOf("\"" + section + "\""), "\"" + name + "\"");
    const int end = text.indexOfAnyOf(",}", start);
    return text.substring(0, start) + "\"" + name + "\": " + value + text.substring(end);
}

} // namespace

TEST_CASE("A mixer config file sets the start values of a new setup", "[app][mixer-config]") {
    MixerConfig config;
    const ConfigError error = loadText(config, fileWith({}, {}));

    CHECK(error.problem == ConfigProblem::none);
    CHECK(config.trackFaderDecibels == Catch::Approx(-6.0));
    CHECK(config.trackPan == Catch::Approx(-0.5));
    CHECK(config.trackMuted);
    CHECK(config.busFaderDecibels == Catch::Approx(-4.0));
    CHECK(config.busSendTap == SendTap::postFader);
    CHECK(config.busFeedsMaster);
    CHECK(config.busesAtRight);
    CHECK(config.masterFaderDecibels == Catch::Approx(-2.0));
    CHECK(config.soloMode == SoloMode::postFader);
    CHECK(config.soloLevelDecibels == Catch::Approx(-10.0));
    CHECK(config.soloBusVisible);
}

TEST_CASE("An invalid value leaves the mixer config unchanged", "[app][mixer-config]") {
    MixerConfig config;
    juce::String path;
    juce::String value;

    SECTION("A fader above the level limit") {
        path = "newTrack.faderDecibels";
        value = "10.5";
    }
    SECTION("A fader below the quietest level") {
        path = "master.faderDecibels";
        value = "-145";
    }
    SECTION("Pan beyond the right") {
        path = "newTrack.pan";
        value = "1.5";
    }
    SECTION("Mute as a number") {
        path = "newTrack.muted";
        value = "1";
    }
    SECTION("An unknown solo mode") {
        path = "soloBus.mode";
        value = R"("solo")";
    }
    SECTION("An unknown send tap") {
        path = "newBus.sendTap";
        value = R"("both")";
    }
    SECTION("Visibility as text") {
        path = "soloBus.visible";
        value = R"("yes")";
    }

    const ConfigError error = loadText(config, fileWith(path, value));

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == path);
    CHECK(config.trackFaderDecibels == Catch::Approx(0.0));
    CHECK(config.soloMode == SoloMode::preFader);
    CHECK(!config.soloBusVisible);
}

TEST_CASE("A version 1 mixer config file keeps the values of a new bus", "[app][mixer-config]") {
    MixerConfig config;
    config.busFaderDecibels = -8.0;
    config.busSendTap = SendTap::postFader;
    const ConfigError error = loadText(config, R"({ "version": 1,
        "newTrack": { "faderDecibels": -6, "pan": -0.5, "muted": true },
        "master": { "faderDecibels": -2 },
        "soloBus": { "mode": "afl", "levelDecibels": -10, "visible": true } })");

    CHECK(error.problem == ConfigProblem::none);
    CHECK(config.trackFaderDecibels == Catch::Approx(-6.0));
    CHECK(config.busFaderDecibels == Catch::Approx(-8.0));
    CHECK(config.busSendTap == SendTap::postFader);
}

TEST_CASE("The shipped mixer config file loads", "[app][mixer-config]") {
    MixerConfig config;
    config.soloBusVisible = true;
    const ConfigError error = loadMixerConfig(
        juce::File(DAW_CONFIG_DIRECTORY).getChildFile("mixer/default.json"), config);

    CHECK(error.problem == ConfigProblem::none);
    CHECK(config.trackFaderDecibels == Catch::Approx(0.0));
    CHECK(config.busSendTap == SendTap::preFader);
    CHECK(!config.busesAtRight);
    CHECK(config.soloMode == SoloMode::preFader);
    CHECK(!config.soloBusVisible);
}

} // namespace daw::test
