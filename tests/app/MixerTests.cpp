// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Mixer.h"
#include "app/MixerConfig.h"
#include "engine/EngineLimits.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <optional>
#include <set>
#include <type_traits>

namespace daw::test {

namespace {

constexpr MixerConfig config{.trackFaderDecibels = -10.0,
                             .trackPan = 0.5,
                             .trackMuted = true,
                             .masterFaderDecibels = -3.0,
                             .soloMode = SoloMode::postFader,
                             .soloLevelDecibels = -6.0,
                             .soloBusVisible = false};

// A mixer on a graph with four hardware inputs.
struct MixerScene {
    GraphRenderer renderer;
    Graph graph{{.hardwareInputs = 4, .hardwareOutputs = 2, .maxBlockSize = 64}, renderer};
    Mixer mixer{graph, loudestPanCentre, config};
};

bool inputFeeds(const MixerScene& scene, int input, const Track& track, int channel) {
    return scene.graph.isConnected({.node = scene.graph.hardwareInputNode(), .channel = input},
                                   {.node = track.mix.node, .channel = channel});
}

bool feedsMaster(const MixerScene& scene, const Track& track) {
    const MixerStrip& master = *scene.mixer.strip(masterStrip);
    for (int side = 0; side < 2; ++side) {
        if (!scene.graph.isConnected(
                {.node = track.mix.node, .channel = track.mix.strip->postFaderOutput(side)},
                {.node = master.node, .channel = side})) {
            return false;
        }
    }
    return true;
}

// Whether the master's tap after the fader feeds the solo bus.
bool soloPlaysMaster(const MixerScene& scene) {
    const MixerStrip& master = *scene.mixer.strip(masterStrip);
    return scene.graph.isConnected(
        {.node = master.node, .channel = master.strip->postFaderOutput(0)},
        {.node = scene.mixer.soloNode(), .channel = 0});
}

StripId addTrack(MixerScene& scene, int firstInput, int channels) {
    const std::optional<StripId> id = scene.mixer.addTrack("In", firstInput, channels);
    REQUIRE(id.has_value());
    return id.value_or(masterStrip);
}

} // namespace

// A copy would edit the same strips.
static_assert(!std::is_copy_constructible_v<Mixer> && !std::is_copy_assignable_v<Mixer>);

TEST_CASE("A new mixer has a master and a solo bus that plays it", "[app][mixer]") {
    const MixerScene scene;

    CHECK(scene.mixer.tracks().empty());
    const MixerStrip& master = *scene.mixer.strip(masterStrip);
    CHECK(master.strip->numInputChannels() == 2);
    CHECK(master.faderDecibels == Catch::Approx(-3.0));
    CHECK(soloPlaysMaster(scene));
    CHECK(scene.mixer.soloMode() == SoloMode::postFader);
    CHECK(scene.mixer.soloLevelDecibels() == Catch::Approx(-6.0));
}

TEST_CASE("A new track takes its inputs and feeds the master", "[app][mixer]") {
    MixerScene scene;
    const StripId mono = addTrack(scene, 3, 1);
    const StripId stereo = addTrack(scene, 0, 2);

    REQUIRE(scene.mixer.tracks().size() == 2);
    CHECK(scene.mixer.tracks().front().id == mono);
    CHECK(scene.mixer.tracks().back().id == stereo);
    CHECK(mono != stereo);
    CHECK(mono != masterStrip);

    const Track& monoTrack = *scene.mixer.track(mono);
    CHECK(monoTrack.name == "In");
    CHECK(monoTrack.mix.strip->numInputChannels() == 1);
    CHECK(inputFeeds(scene, 3, monoTrack, 0));
    CHECK(feedsMaster(scene, monoTrack));
    CHECK(monoTrack.mix.faderDecibels == Catch::Approx(-10.0));
    CHECK(monoTrack.mix.pan == Catch::Approx(0.5));
    CHECK(monoTrack.mix.muted);

    const Track& stereoTrack = *scene.mixer.track(stereo);
    CHECK(stereoTrack.mix.strip->numInputChannels() == 2);
    CHECK(inputFeeds(scene, 0, stereoTrack, 0));
    CHECK(inputFeeds(scene, 1, stereoTrack, 1));
    CHECK(feedsMaster(scene, stereoTrack));
}

TEST_CASE("A track needs inputs that exist", "[app][mixer]") {
    MixerScene scene;
    int firstInput = 0;
    int channels = 1;

    SECTION("Before the first input") { firstInput = -1; }
    SECTION("After the last input") { firstInput = 4; }
    SECTION("A stereo pair past the last input") {
        firstInput = 3;
        channels = 2;
    }
    SECTION("No channels") { channels = 0; }
    SECTION("More than stereo") { channels = 3; }

    CHECK(!scene.mixer.addTrack("In", firstInput, channels).has_value());
    CHECK(scene.mixer.tracks().empty());

    const StripId id = addTrack(scene, 0, 1);
    CHECK(!scene.mixer.setInput(id, firstInput, channels));
    CHECK(inputFeeds(scene, 0, *scene.mixer.track(id), 0));
}

TEST_CASE("Removing a soloed track lets the solo bus play the master again", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    const NodeId node = scene.mixer.track(id)->mix.node;
    scene.mixer.setSoloed(id, true);
    CHECK(scene.mixer.isSoloed(id));
    CHECK(!soloPlaysMaster(scene));

    scene.mixer.removeTrack(id);

    CHECK(scene.mixer.tracks().empty());
    CHECK(scene.mixer.track(id) == nullptr);
    CHECK(!scene.mixer.hasSolo());
    CHECK(soloPlaysMaster(scene));
    CHECK(scene.graph.connect({.node = scene.graph.hardwareInputNode(), .channel = 0},
                              {.node = node, .channel = 0}) == GraphResult::unknownNode);
}

TEST_CASE("A track is renamed", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);

    scene.mixer.renameTrack(id, "Vocals");

    CHECK(scene.mixer.track(id)->name == "Vocals");
}

TEST_CASE("The used inputs are those of every track", "[app][mixer]") {
    MixerScene scene;
    CHECK(scene.mixer.hardwareInputs() == 4);
    CHECK(scene.mixer.usedInputs().empty());

    addTrack(scene, 0, 2);
    addTrack(scene, 3, 1);
    addTrack(scene, 3, 1);

    CHECK(scene.mixer.usedInputs() == std::set<int>{0, 1, 3});
}

TEST_CASE("Another input of the same width keeps the strip", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    const NodeId node = scene.mixer.track(id)->mix.node;

    REQUIRE(scene.mixer.setInput(id, 2, 1));

    const Track& track = *scene.mixer.track(id);
    CHECK(track.mix.node == node);
    CHECK(track.firstInput == 2);
    CHECK(inputFeeds(scene, 2, track, 0));
    CHECK(!inputFeeds(scene, 0, track, 0));
}

TEST_CASE("A track that turns stereo keeps its values and its solo", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    scene.mixer.setFader(id, 3.0);
    scene.mixer.setPan(id, -0.25);
    scene.mixer.setMuted(id, false);
    scene.mixer.setSoloed(id, true);
    const NodeId oldNode = scene.mixer.track(id)->mix.node;

    REQUIRE(scene.mixer.setInput(id, 2, 2));

    const Track& track = *scene.mixer.track(id);
    CHECK(track.channels == 2);
    CHECK(track.mix.strip->numInputChannels() == 2);
    CHECK(track.mix.node != oldNode);
    CHECK(inputFeeds(scene, 2, track, 0));
    CHECK(inputFeeds(scene, 3, track, 1));
    CHECK(feedsMaster(scene, track));
    CHECK(track.mix.faderDecibels == Catch::Approx(3.0));
    CHECK(track.mix.pan == Catch::Approx(-0.25));
    CHECK(!track.mix.muted);
    CHECK(scene.mixer.isSoloed(id));
    CHECK(!soloPlaysMaster(scene));
}

TEST_CASE("The master and the tracks keep the values set on them", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    StripId strip = id;

    SECTION("A track") { strip = id; }
    SECTION("The master") { strip = masterStrip; }

    scene.mixer.setFader(strip, -std::numeric_limits<double>::infinity());
    scene.mixer.setPan(strip, 2.0);
    scene.mixer.setMuted(strip, true);

    const MixerStrip& mix = *scene.mixer.strip(strip);
    CHECK(std::isinf(mix.faderDecibels));
    CHECK(mix.faderDecibels < 0.0);
    CHECK(mix.pan == Catch::Approx(1.0));
    CHECK(mix.muted);
}

TEST_CASE("Clearing the solos lets the solo bus play the master", "[app][mixer]") {
    MixerScene scene;
    const StripId first = addTrack(scene, 0, 1);
    const StripId second = addTrack(scene, 1, 1);
    scene.mixer.setSoloed(first, true);
    scene.mixer.setSoloed(second, true);
    scene.mixer.setSoloMode(SoloMode::preFader);

    scene.mixer.clearSolo();

    CHECK(!scene.mixer.isSoloed(first));
    CHECK(!scene.mixer.isSoloed(second));
    CHECK(soloPlaysMaster(scene));
    CHECK(scene.mixer.soloMode() == SoloMode::preFader);
}

TEST_CASE("The solo level is the fader of the solo bus", "[app][mixer]") {
    MixerScene scene;

    scene.mixer.setSoloLevel(-12.0);

    CHECK(scene.mixer.soloLevelDecibels() == Catch::Approx(-12.0));
}

TEST_CASE("The master and the solo bus offer both sides after the fader", "[app][mixer]") {
    MixerScene scene;
    const MixerStrip& master = *scene.mixer.strip(masterStrip);

    for (int side = 0; side < 2; ++side) {
        CHECK(scene.mixer.masterOutput(side) ==
              OutputChannel{.node = master.node, .channel = master.strip->postFaderOutput(side)});
        CHECK(scene.mixer.soloOutput(side) ==
              OutputChannel{.node = scene.mixer.soloNode(),
                            .channel = scene.mixer.soloStrip().postFaderOutput(side)});
    }
}

} // namespace daw::test
