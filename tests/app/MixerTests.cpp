// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Mixer.h"
#include "app/MixerConfig.h"
#include "engine/EngineLimits.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "engine/GraphTestHelpers.h"
#include "support/TestSignals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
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
                             .busFaderDecibels = -4.0,
                             .busSendTap = SendTap::preFader,
                             .busFeedsMaster = false,
                             .masterFaderDecibels = -3.0,
                             .soloMode = SoloMode::postFader,
                             .soloLevelDecibels = -6.0,
                             .soloBusVisible = false,
                             .busesAtRight = false};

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

// Whether both sides of the tap after the fader of source feed destination.
bool outputFeeds(const MixerScene& scene, const MixerStrip& source, const MixerStrip& destination) {
    for (int side = 0; side < 2; ++side) {
        if (!scene.graph.isConnected(
                {.node = source.node, .channel = source.strip->postFaderOutput(side)},
                {.node = destination.node, .channel = side})) {
            return false;
        }
    }
    return true;
}

bool feedsMaster(const MixerScene& scene, const Track& track) {
    return outputFeeds(scene, track.mix, *scene.mixer.strip(masterStrip));
}

// Whether any output channel of source feeds the strip, through a connection that doesn't fade
// out.
bool anyConnection(const MixerScene& scene, const MixerStrip& source, const MixerStrip& strip) {
    for (int channel = 0; channel < source.strip->numOutputChannels(); ++channel) {
        for (int side = 0; side < strip.strip->numInputChannels(); ++side) {
            if (scene.graph.isConnected({.node = source.node, .channel = channel},
                                        {.node = strip.node, .channel = side})) {
                return true;
            }
        }
    }
    return false;
}

// The level of the connection, which must exist.
float levelOf(const MixerScene& scene, OutputChannel source, InputChannel destination) {
    const std::optional<ConnectionId> connection = scene.graph.connectionId(source, destination);
    REQUIRE(connection.has_value());
    const std::optional<float> level = scene.graph.level(connection.value_or(ConnectionId{}));
    REQUIRE(level.has_value());
    return level.value_or(0.0f);
}

constexpr double silence = -std::numeric_limits<double>::infinity();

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

const MixerStrip& busStrip(const MixerScene& scene, StripId id) {
    const Bus* bus = scene.mixer.bus(id);
    REQUIRE(bus != nullptr);
    return bus->mix;
}

} // namespace

// A copy would edit the same strips.
static_assert(!std::is_copy_constructible_v<Mixer> && !std::is_copy_assignable_v<Mixer>);

TEST_CASE("A new mixer has a master and a solo bus that plays it", "[app][mixer]") {
    const MixerScene scene;

    CHECK(scene.mixer.tracks().empty());
    CHECK(scene.mixer.buses().empty());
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

    scene.mixer.removeStrip(id);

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

    scene.mixer.renameStrip(id, "Vocals");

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

TEST_CASE("A track that turns stereo keeps its output and its sends", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    const StripId group = scene.mixer.addBus("Drums");
    const StripId monitor = scene.mixer.addBus("Wedge");
    REQUIRE(scene.mixer.setOutput(id, group));
    REQUIRE(scene.mixer.setSend(id, monitor, -6.0));

    REQUIRE(scene.mixer.setInput(id, 2, 2));

    const Track& track = *scene.mixer.track(id);
    CHECK(track.mix.output == group);
    CHECK(outputFeeds(scene, track.mix, busStrip(scene, group)));
    CHECK(scene.mixer.sendDecibels(id, monitor) == Catch::Approx(-6.0));
    CHECK(levelOf(scene, {.node = track.mix.node, .channel = ChannelStrip::preFaderOutput(1)},
                  {.node = busStrip(scene, monitor).node, .channel = 1}) ==
          Catch::Approx(juce::Decibels::decibelsToGain(-6.0f)));
}

TEST_CASE("A new bus takes the start values of the config", "[app][mixer]") {
    MixerScene scene;
    const StripId first = scene.mixer.addBus("Wedge");
    const StripId second = scene.mixer.addBus("Drums");

    REQUIRE(scene.mixer.buses().size() == 2);
    CHECK(scene.mixer.buses().front().id == first);
    CHECK(first != second);
    CHECK(first != masterStrip);
    const Bus& bus = *scene.mixer.bus(first);
    CHECK(bus.name == "Wedge");
    CHECK(bus.sendTap == SendTap::preFader);
    CHECK(bus.mix.strip->numInputChannels() == 2);
    CHECK(bus.mix.faderDecibels == Catch::Approx(-4.0));
    CHECK(!bus.mix.output.has_value());
    CHECK(!anyConnection(scene, bus.mix, *scene.mixer.strip(masterStrip)));
    CHECK(scene.mixer.track(first) == nullptr);

    SECTION("A config can let a new bus feed the master") {
        MixerConfig feeding = config;
        feeding.busFeedsMaster = true;
        GraphRenderer renderer;
        Graph graph{{.hardwareInputs = 1, .hardwareOutputs = 2, .maxBlockSize = 64}, renderer};
        Mixer mixer{graph, loudestPanCentre, feeding};

        const StripId id = mixer.addBus("Drums");

        const MixerStrip& mix = mixer.bus(id)->mix;
        CHECK(mix.output == masterStrip);
        CHECK(graph.isConnected({.node = mix.node, .channel = mix.strip->postFaderOutput(1)},
                                {.node = mixer.strip(masterStrip)->node, .channel = 1}));
    }
}

TEST_CASE("A bus is renamed", "[app][mixer]") {
    MixerScene scene;
    const StripId id = scene.mixer.addBus("Bus 1");

    scene.mixer.renameStrip(id, "Wedge");

    CHECK(scene.mixer.bus(id)->name == "Wedge");
}

TEST_CASE("The output of a strip moves between the master, a bus and none", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    const StripId group = scene.mixer.addBus("Drums");
    const Track& track = *scene.mixer.track(id);
    const MixerStrip& bus = busStrip(scene, group);

    REQUIRE(scene.mixer.setOutput(id, group));
    CHECK(track.mix.output == group);
    CHECK(outputFeeds(scene, track.mix, bus));
    CHECK(!feedsMaster(scene, track));

    REQUIRE(scene.mixer.setOutput(id, std::nullopt));
    CHECK(!track.mix.output.has_value());
    CHECK(!anyConnection(scene, track.mix, bus));

    REQUIRE(scene.mixer.setOutput(group, masterStrip));
    CHECK(outputFeeds(scene, bus, *scene.mixer.strip(masterStrip)));

    CHECK(!scene.mixer.setOutput(id, 99));
    CHECK(!scene.mixer.setOutput(masterStrip, group));
}

namespace {

// A mono and a stereo track and a bus, which sendBoth() lets them send to.
struct SendScene : MixerScene {
    StripId mono = addTrack(*this, 0, 1);
    StripId stereo = addTrack(*this, 1, 2);
    StripId bus = mixer.addBus("Wedge");
    NodeId monoNode = mixer.track(mono)->mix.node;
    NodeId stereoNode = mixer.track(stereo)->mix.node;
    NodeId busNode = mixer.bus(bus)->mix.node;
    float level = juce::Decibels::decibelsToGain(-6.0f);
};

// Both tracks send to the bus before the fader at −6 dB.
void sendBoth(SendScene& scene) {
    REQUIRE(scene.mixer.setSend(scene.mono, scene.bus, -6.0));
    REQUIRE(scene.mixer.setSend(scene.stereo, scene.bus, -6.0));
}

} // namespace

TEST_CASE("A send takes the tap its bus chooses at the send level", "[app][mixer]") {
    SendScene scene;
    sendBoth(scene);

    CHECK(scene.mixer.sendDecibels(scene.mono, scene.bus) == Catch::Approx(-6.0));
    // A mono tap before the fader feeds both sides at the pan law's centre.
    for (int side = 0; side < 2; ++side) {
        CHECK(levelOf(scene, {.node = scene.monoNode, .channel = ChannelStrip::preFaderOutput(0)},
                      {.node = scene.busNode, .channel = side}) ==
              Catch::Approx(scene.level * loudestPanCentre));
        CHECK(levelOf(scene,
                      {.node = scene.stereoNode, .channel = ChannelStrip::preFaderOutput(side)},
                      {.node = scene.busNode, .channel = side}) == Catch::Approx(scene.level));
    }
}

TEST_CASE("A changed send level keeps the connections", "[app][mixer]") {
    SendScene scene;
    sendBoth(scene);

    REQUIRE(scene.mixer.setSend(scene.stereo, scene.bus, 0.0));

    CHECK(levelOf(scene, {.node = scene.stereoNode, .channel = ChannelStrip::preFaderOutput(0)},
                  {.node = scene.busNode, .channel = 0}) == Catch::Approx(1.0f));
}

TEST_CASE("Another tap fades every send to the bus over", "[app][mixer]") {
    SendScene scene;
    sendBoth(scene);
    const MixerStrip& monoMix = scene.mixer.track(scene.mono)->mix;

    scene.mixer.setSendTap(scene.bus, SendTap::postFader);

    CHECK(scene.mixer.bus(scene.bus)->sendTap == SendTap::postFader);
    CHECK(!scene.graph.isConnected(
        {.node = scene.monoNode, .channel = ChannelStrip::preFaderOutput(0)},
        {.node = scene.busNode, .channel = 0}));
    for (int side = 0; side < 2; ++side) {
        CHECK(levelOf(scene,
                      {.node = scene.monoNode, .channel = monoMix.strip->postFaderOutput(side)},
                      {.node = scene.busNode, .channel = side}) == Catch::Approx(scene.level));
    }
    CHECK(scene.mixer.sendDecibels(scene.stereo, scene.bus) == Catch::Approx(-6.0));
}

TEST_CASE("A send before the fader pans as its strip would", "[app][mixer]") {
    SendScene scene;
    sendBoth(scene);
    const OutputChannel monoTap{.node = scene.monoNode, .channel = ChannelStrip::preFaderOutput(0)};
    const OutputChannel stereoRight{.node = scene.stereoNode,
                                    .channel = ChannelStrip::preFaderOutput(1)};
    const InputChannel left{.node = scene.busNode, .channel = 0};
    const InputChannel right{.node = scene.busNode, .channel = 1};

    scene.mixer.setSendPan(scene.mono, scene.bus, -1.0);
    scene.mixer.setSendPan(scene.stereo, scene.bus, -1.0);

    CHECK(scene.mixer.sendPan(scene.mono, scene.bus) == Catch::Approx(-1.0));
    CHECK(levelOf(scene, monoTap, left) == Catch::Approx(scene.level));
    CHECK(levelOf(scene, monoTap, right) == Catch::Approx(0.0f).margin(1e-6));
    CHECK(levelOf(scene, stereoRight, right) == Catch::Approx(0.0f).margin(1e-6));
    // The strip's own pan stays as the config set it.
    CHECK(scene.mixer.track(scene.mono)->mix.pan == Catch::Approx(config.trackPan));

    SECTION("The pan stays while the send is at minus infinity") {
        REQUIRE(scene.mixer.setSend(scene.mono, scene.bus, silence));
        REQUIRE(scene.mixer.setSend(scene.mono, scene.bus, -6.0));
        CHECK(levelOf(scene, monoTap, right) == Catch::Approx(0.0f).margin(1e-6));
    }
    SECTION("A track that changes to stereo keeps the pan") {
        REQUIRE(scene.mixer.setInput(scene.mono, 2, 2));
        CHECK(scene.mixer.sendPan(scene.mono, scene.bus) == Catch::Approx(-1.0));
    }
    SECTION("Values outside are kept within −1 and 1") {
        scene.mixer.setSendPan(scene.mono, scene.bus, 4.0);
        CHECK(scene.mixer.sendPan(scene.mono, scene.bus) == Catch::Approx(1.0));
        scene.mixer.setSendPan(scene.mono, scene.bus, std::numeric_limits<double>::quiet_NaN());
        CHECK(scene.mixer.sendPan(scene.mono, scene.bus) == Catch::Approx(0.0));
    }
}

TEST_CASE("A send after the fader follows the strip's own pan", "[app][mixer]") {
    SendScene scene;
    sendBoth(scene);
    scene.mixer.setSendTap(scene.bus, SendTap::postFader);
    const MixerStrip& monoMix = scene.mixer.track(scene.mono)->mix;
    const OutputChannel postRight{.node = scene.monoNode,
                                  .channel = monoMix.strip->postFaderOutput(1)};
    const InputChannel right{.node = scene.busNode, .channel = 1};

    scene.mixer.setSendPan(scene.mono, scene.bus, -1.0);

    CHECK(levelOf(scene, postRight, right) == Catch::Approx(scene.level));

    SECTION("Taking the sends before the fader again brings the send's pan back") {
        scene.mixer.setSendTap(scene.bus, SendTap::preFader);
        CHECK(levelOf(scene, {.node = scene.monoNode, .channel = ChannelStrip::preFaderOutput(0)},
                      right) == Catch::Approx(0.0f).margin(1e-6));
    }
}

TEST_CASE("A send at minus infinity is removed", "[app][mixer]") {
    SendScene scene;
    sendBoth(scene);

    REQUIRE(scene.mixer.setSend(scene.mono, scene.bus, silence));

    CHECK(std::isinf(scene.mixer.sendDecibels(scene.mono, scene.bus)));
    const MixerStrip& bus = busStrip(scene, scene.bus);
    CHECK(!anyConnection(scene, scene.mixer.track(scene.mono)->mix, bus));
    CHECK(anyConnection(scene, scene.mixer.track(scene.stereo)->mix, bus));
}

TEST_CASE("No bus can feed itself", "[app][mixer]") {
    MixerScene scene;
    const StripId first = scene.mixer.addBus("Drums");
    const StripId second = scene.mixer.addBus("Wedge");
    const StripId third = scene.mixer.addBus("In-ear");
    REQUIRE(scene.mixer.setOutput(first, second));
    REQUIRE(scene.mixer.setSend(second, third, 0.0));

    CHECK(!scene.mixer.canFeed(first, first));
    CHECK(!scene.mixer.canFeed(third, first));
    CHECK(!scene.mixer.setSend(third, first, 0.0));
    CHECK(!scene.mixer.setOutput(third, first));
    CHECK(!scene.mixer.setSend(first, first, 0.0));
    CHECK(scene.mixer.canFeed(first, third));
    CHECK(scene.mixer.canFeed(third, masterStrip));
    CHECK(!scene.mixer.canFeed(masterStrip, first));
    CHECK(std::isinf(scene.mixer.sendDecibels(third, first)));

    SECTION("A send that fades out counts until it is removed") {
        REQUIRE(scene.mixer.setSend(second, third, silence));
        CHECK(!scene.mixer.canFeed(third, first));

        constexpr std::array blockSizes{64};
        renderInBlocks(scene.renderer, makeTestSignal(4, 64), 2, blockSizes);
        scene.graph.removeFadedOut();
        CHECK(scene.mixer.canFeed(third, first));
        CHECK(scene.mixer.setSend(third, first, 0.0));
    }
}

TEST_CASE("A strip reaches a bus either through its output or through a send", "[app][mixer]") {
    MixerScene scene;
    const StripId track = addTrack(scene, 0, 1);
    const StripId bus = scene.mixer.addBus("Wedge");
    const StripId other = scene.mixer.addBus("In-ear");

    SECTION("No send to the strip's output") {
        REQUIRE(scene.mixer.setOutput(track, bus));

        CHECK(!scene.mixer.canFeed(track, bus));
        CHECK(!scene.mixer.setSend(track, bus, -20.0));
        CHECK(std::isinf(scene.mixer.sendDecibels(track, bus)));
        CHECK(outputFeeds(scene, scene.mixer.track(track)->mix, busStrip(scene, bus)));
    }
    SECTION("No output to a bus the strip sends to") {
        REQUIRE(scene.mixer.setSend(track, bus, -20.0));

        CHECK(!scene.mixer.canFeed(track, bus));
        CHECK(!scene.mixer.setOutput(track, bus));
        CHECK(scene.mixer.track(track)->mix.output == masterStrip);
        CHECK(scene.mixer.sendDecibels(track, bus) == Catch::Approx(-20.0));
    }
    CHECK(scene.mixer.canFeed(track, other));
}

TEST_CASE("Removing a bus lets the strips that fed it feed the master", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    const StripId group = scene.mixer.addBus("Drums");
    const StripId monitor = scene.mixer.addBus("Wedge");
    REQUIRE(scene.mixer.setOutput(id, group));
    REQUIRE(scene.mixer.setOutput(group, masterStrip));
    REQUIRE(scene.mixer.setSend(id, monitor, 0.0));
    scene.mixer.setSendPan(id, monitor, 0.5);
    REQUIRE(scene.mixer.setSend(group, monitor, 0.0));
    scene.mixer.setSoloed(monitor, true);

    scene.mixer.removeStrip(monitor);
    scene.mixer.removeStrip(group);

    CHECK(scene.mixer.buses().empty());
    CHECK(!scene.mixer.hasSolo());
    const Track& track = *scene.mixer.track(id);
    CHECK(track.mix.output == masterStrip);
    CHECK(track.mix.sendDecibels.empty());
    CHECK(track.mix.sendPans.empty());
    CHECK(feedsMaster(scene, track));
}

TEST_CASE("Buses can be soloed, the master can't", "[app][mixer]") {
    MixerScene scene;
    const StripId id = scene.mixer.addBus("Wedge");

    scene.mixer.setSoloed(id, true);
    scene.mixer.setSoloed(masterStrip, true);

    CHECK(scene.mixer.isSoloed(id));
    CHECK(!scene.mixer.isSoloed(masterStrip));
    CHECK(!soloPlaysMaster(scene));
}

TEST_CASE("The master, the tracks and the buses keep the values set on them", "[app][mixer]") {
    MixerScene scene;
    const StripId id = addTrack(scene, 0, 1);
    StripId strip = id;

    SECTION("A track") { strip = id; }
    SECTION("A bus") { strip = scene.mixer.addBus("Wedge"); }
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

TEST_CASE("The master, the buses and the solo bus offer both sides after the fader",
          "[app][mixer]") {
    MixerScene scene;
    const MixerStrip& master = *scene.mixer.strip(masterStrip);
    const StripId id = scene.mixer.addBus("Wedge");
    const MixerStrip& bus = busStrip(scene, id);

    for (int side = 0; side < 2; ++side) {
        CHECK(scene.mixer.masterOutput(side) ==
              OutputChannel{.node = master.node, .channel = master.strip->postFaderOutput(side)});
        CHECK(scene.mixer.busOutput(id, side) ==
              OutputChannel{.node = bus.node, .channel = bus.strip->postFaderOutput(side)});
        CHECK(scene.mixer.soloOutput(side) ==
              OutputChannel{.node = scene.mixer.soloNode(),
                            .channel = scene.mixer.soloStrip().postFaderOutput(side)});
    }
}

} // namespace daw::test
