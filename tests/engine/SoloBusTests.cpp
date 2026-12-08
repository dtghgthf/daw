// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "engine/ChannelStrip.h"
#include "engine/EngineLimits.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "engine/SoloBus.h"
#include "support/ReferenceAudio.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <vector>

namespace daw::test {

namespace {

// A mono and a stereo strip beside a solo bus, without connections to the hardware. The bus
// starts before the fader.
struct SoloScene {
    GraphRenderer renderer;
    Graph graph{{.hardwareInputs = 0, .hardwareOutputs = 0, .maxBlockSize = 64}, renderer};
    std::shared_ptr<ChannelStrip> mono = std::make_shared<ChannelStrip>(1, loudestPanCentre);
    std::shared_ptr<ChannelStrip> stereo = std::make_shared<ChannelStrip>(2, loudestPanCentre);
    NodeId monoNode = graph.addNode(mono);
    NodeId stereoNode = graph.addNode(stereo);
    SoloBus soloBus{graph, loudestPanCentre, SoloMode::preFader};
};

// Whether output channel `channel` of the strip feeds input `side` of the bus.
bool feeds(const SoloScene& scene, NodeId strip, int channel, int side) {
    return scene.graph.isConnected({.node = strip, .channel = channel},
                                   {.node = scene.soloBus.node(), .channel = side});
}

} // namespace

// A copy would edit the same bus.
static_assert(!std::is_copy_constructible_v<SoloBus> && !std::is_copy_assignable_v<SoloBus>);

TEST_CASE("The solo bus is a stereo channel strip", "[engine][solo]") {
    SoloScene scene;
    CHECK(scene.soloBus.strip().numInputChannels() == 2);
    CHECK(scene.soloBus.mode() == SoloMode::preFader);
}

TEST_CASE("A solo before the fader feeds the bus from the tap before the fader", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);

    CHECK(scene.soloBus.isSoloed(scene.monoNode));
    CHECK(scene.soloBus.isSoloed(scene.stereoNode));
    // A mono strip feeds both sides.
    CHECK(feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 0));
    CHECK(feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 1));
    CHECK(!feeds(scene, scene.monoNode, scene.mono->postFaderOutput(0), 0));
    CHECK(feeds(scene, scene.stereoNode, ChannelStrip::preFaderOutput(0), 0));
    CHECK(feeds(scene, scene.stereoNode, ChannelStrip::preFaderOutput(1), 1));
    CHECK(!feeds(scene, scene.stereoNode, ChannelStrip::preFaderOutput(0), 1));
}

TEST_CASE("A solo after the fader feeds the bus from the tap after the fader", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);

    CHECK(feeds(scene, scene.monoNode, scene.mono->postFaderOutput(0), 0));
    CHECK(feeds(scene, scene.monoNode, scene.mono->postFaderOutput(1), 1));
    CHECK(!feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 0));
    CHECK(feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(0), 0));
    CHECK(feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(1), 1));
}

TEST_CASE("Soloing a soloed strip and unsoloing an unsoloed one change nothing", "[engine][solo]") {
    SoloScene scene;
    CHECK(scene.soloBus.unsolo(scene.monoNode) == GraphResult::ok);
    CHECK(!scene.soloBus.isSoloed(scene.monoNode));

    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    CHECK(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    CHECK(scene.soloBus.isSoloed(scene.monoNode));
}

TEST_CASE("Unsoloing disconnects the strip from the bus", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);

    REQUIRE(scene.soloBus.unsolo(scene.monoNode) == GraphResult::ok);
    CHECK(!scene.soloBus.isSoloed(scene.monoNode));
    CHECK(!feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 0));
    CHECK(!feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 1));
    CHECK(scene.soloBus.isSoloed(scene.stereoNode));

    // A solo that is still fading out comes back.
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    CHECK(feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 1));
}

TEST_CASE("Switching the mode moves every solo to the other tap", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);

    REQUIRE(scene.soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
    CHECK(scene.soloBus.mode() == SoloMode::postFader);
    CHECK(scene.soloBus.isSoloed(scene.monoNode));
    CHECK(scene.soloBus.isSoloed(scene.stereoNode));
    CHECK(!feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 0));
    CHECK(feeds(scene, scene.monoNode, scene.mono->postFaderOutput(1), 1));
    CHECK(!feeds(scene, scene.stereoNode, ChannelStrip::preFaderOutput(1), 1));
    CHECK(feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(0), 0));

    REQUIRE(scene.soloBus.setMode(SoloMode::preFader) == GraphResult::ok);
    CHECK(feeds(scene, scene.stereoNode, ChannelStrip::preFaderOutput(1), 1));
    CHECK(!feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(0), 0));
}

TEST_CASE("The mode can be switched without solos", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
    CHECK(scene.soloBus.mode() == SoloMode::postFader);

    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    CHECK(feeds(scene, scene.monoNode, scene.mono->postFaderOutput(0), 0));
}

TEST_CASE("A strip removed from the graph is no longer soloed", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);

    REQUIRE(scene.graph.removeNode(scene.monoNode) == GraphResult::ok);
    REQUIRE(scene.graph.commit() == GraphResult::ok);
    CHECK(!scene.soloBus.isSoloed(scene.monoNode));

    SECTION("Switching the mode leaves it out") {
        REQUIRE(scene.soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
        CHECK(!scene.soloBus.isSoloed(scene.monoNode));
        CHECK(scene.soloBus.isSoloed(scene.stereoNode));
    }

    SECTION("Unsoloing it changes nothing") {
        CHECK(scene.soloBus.unsolo(scene.monoNode) == GraphResult::ok);
        CHECK(scene.soloBus.isSoloed(scene.stereoNode));
    }

    SECTION("It can't be soloed again") {
        CHECK(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::unknownNode);
        CHECK(!scene.soloBus.isSoloed(scene.monoNode));
    }
}

TEST_CASE("A node the graph doesn't know can't be soloed", "[engine][solo]") {
    SoloScene scene;
    const ChannelStrip unknown(1, loudestPanCentre);

    CHECK(scene.soloBus.solo(NodeId{999}, unknown) == GraphResult::unknownNode);
    CHECK(!scene.soloBus.isSoloed(NodeId{999}));
}

TEST_CASE("Soloing the bus itself is rejected as a cycle", "[engine][solo]") {
    SoloScene scene;
    REQUIRE(scene.soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
    CHECK(scene.soloBus.solo(scene.soloBus.node(), scene.soloBus.strip()) == GraphResult::cycle);
    CHECK(!scene.soloBus.isSoloed(scene.soloBus.node()));
    CHECK(!feeds(scene, scene.soloBus.node(), scene.soloBus.strip().postFaderOutput(0), 0));
}

namespace {

// A solo scene with a stereo main strip whose mix the bus plays while nothing is soloed.
struct MainMixScene : SoloScene {
    std::shared_ptr<ChannelStrip> main = std::make_shared<ChannelStrip>(2, loudestPanCentre);
    NodeId mainNode = graph.addNode(main);
};

void playMainMix(MainMixScene& scene) {
    REQUIRE(scene.soloBus.playMainMix(scene.mainNode, *scene.main) == GraphResult::ok);
}

bool playsMainMix(const MainMixScene& scene) {
    return feeds(scene, scene.mainNode, scene.main->postFaderOutput(0), 0) &&
           feeds(scene, scene.mainNode, scene.main->postFaderOutput(1), 1);
}

bool feedsAnyMainMix(const MainMixScene& scene) {
    return feeds(scene, scene.mainNode, scene.main->postFaderOutput(0), 0) ||
           feeds(scene, scene.mainNode, scene.main->postFaderOutput(1), 1);
}

} // namespace

TEST_CASE("Without a solo the bus plays the main mix after its fader", "[engine][solo]") {
    MainMixScene scene;
    playMainMix(scene);
    CHECK(playsMainMix(scene));
    CHECK(!scene.soloBus.hasSolo());
    CHECK(!scene.soloBus.isSoloed(scene.mainNode));
}

TEST_CASE("The first solo replaces the main mix and the last unsolo brings it back",
          "[engine][solo]") {
    MainMixScene scene;
    playMainMix(scene);
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    CHECK(scene.soloBus.hasSolo());
    CHECK(!feedsAnyMainMix(scene));

    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);
    REQUIRE(scene.soloBus.unsolo(scene.monoNode) == GraphResult::ok);
    CHECK(!feedsAnyMainMix(scene));

    REQUIRE(scene.soloBus.unsolo(scene.stereoNode) == GraphResult::ok);
    CHECK(!scene.soloBus.hasSolo());
    CHECK(playsMainMix(scene));
}

TEST_CASE("After the last soloed strip was removed, solos and clearing work again",
          "[engine][solo]") {
    MainMixScene scene;
    playMainMix(scene);
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.graph.removeNode(scene.monoNode) == GraphResult::ok);
    REQUIRE(scene.graph.commit() == GraphResult::ok);
    CHECK(!feedsAnyMainMix(scene));

    SECTION("The next solo and unsolo bring the main mix back") {
        REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);
        CHECK(scene.soloBus.isSoloed(scene.stereoNode));
        REQUIRE(scene.soloBus.unsolo(scene.stereoNode) == GraphResult::ok);
        CHECK(playsMainMix(scene));
    }

    SECTION("Clearing brings the main mix back") {
        REQUIRE(scene.soloBus.clear() == GraphResult::ok);
        CHECK(playsMainMix(scene));
    }
}

TEST_CASE("Clearing unsolos every strip in one commit", "[engine][solo]") {
    MainMixScene scene;
    playMainMix(scene);
    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.solo(scene.stereoNode, *scene.stereo) == GraphResult::ok);

    REQUIRE(scene.soloBus.clear() == GraphResult::ok);
    CHECK(!scene.soloBus.hasSolo());
    CHECK(!scene.soloBus.isSoloed(scene.monoNode));
    CHECK(!scene.soloBus.isSoloed(scene.stereoNode));
    CHECK(!feeds(scene, scene.monoNode, ChannelStrip::preFaderOutput(0), 0));
    CHECK(!feeds(scene, scene.stereoNode, ChannelStrip::preFaderOutput(1), 1));
    CHECK(playsMainMix(scene));

    SECTION("Clearing without a solo changes nothing") {
        CHECK(scene.soloBus.clear() == GraphResult::ok);
        CHECK(playsMainMix(scene));
    }
}

TEST_CASE("Switching the mode keeps the main mix while nothing is soloed", "[engine][solo]") {
    MainMixScene scene;
    playMainMix(scene);
    REQUIRE(scene.soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
    CHECK(playsMainMix(scene));

    REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
    REQUIRE(scene.soloBus.setMode(SoloMode::preFader) == GraphResult::ok);
    CHECK(!feedsAnyMainMix(scene));
}

TEST_CASE("Choosing another main strip replaces the main mix", "[engine][solo]") {
    MainMixScene scene;
    playMainMix(scene);
    REQUIRE(scene.soloBus.playMainMix(scene.stereoNode, *scene.stereo) == GraphResult::ok);
    CHECK(!feedsAnyMainMix(scene));
    CHECK(feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(0), 0));
    CHECK(feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(1), 1));

    SECTION("While a strip is soloed, the new main mix waits for the last unsolo") {
        REQUIRE(scene.soloBus.solo(scene.monoNode, *scene.mono) == GraphResult::ok);
        REQUIRE(scene.soloBus.playMainMix(scene.mainNode, *scene.main) == GraphResult::ok);
        CHECK(!feedsAnyMainMix(scene));
        REQUIRE(scene.soloBus.unsolo(scene.monoNode) == GraphResult::ok);
        CHECK(playsMainMix(scene));
        CHECK(!feeds(scene, scene.stereoNode, scene.stereo->postFaderOutput(0), 0));
    }
}

namespace {

// The graph of the solo render test and the changes it makes while rendering. Hardware input 0
// feeds a mono strip with its fader at −6 dB, panned hard left; inputs 1 and 2 feed a stereo strip
// with its fader at −12 dB. The solo bus plays on outputs 0 and 1. The mono strip is soloed before
// the fader from the start, the stereo strip joins after a quarter, both switch to after the fader
// after half, and the mono strip is unsoloed after three quarters.
class SoloRenderScene {
public:
    static constexpr int numSamples = 96000; // 2 s at 48 kHz, long enough to listen to each change
    static constexpr int rampLength = 480;   // 10 ms

    explicit SoloRenderScene(GraphRenderer& renderer)
        : graph({.hardwareInputs = 3,
                 .hardwareOutputs = 2,
                 .maxBlockSize = 256,
                 .rampLength = rampLength},
                renderer),
          soloBus(graph, loudestPanCentre, SoloMode::preFader) {
        const NodeId inputs = graph.hardwareInputNode();
        requireConnection(graph, {.node = inputs, .channel = 0}, {.node = monoNode, .channel = 0});
        for (int side = 0; side < 2; ++side) {
            requireConnection(graph, {.node = inputs, .channel = 1 + side},
                              {.node = stereoNode, .channel = side});
            requireConnection(
                graph, {.node = soloBus.node(), .channel = soloBus.strip().postFaderOutput(side)},
                {.node = graph.hardwareOutputNode(), .channel = side});
        }
        mono->setFader(0.5f);
        mono->setPan(-1.0f);
        stereo->setFader(0.25f);
        REQUIRE(graph.commit() == GraphResult::ok);
        REQUIRE(soloBus.solo(monoNode, *mono) == GraphResult::ok);
    }

    // Called before every block.
    void change(int position) {
        if (changes == 0 && position >= quarter) {
            REQUIRE(soloBus.solo(stereoNode, *stereo) == GraphResult::ok);
            positions.at(changes++) = position;
        } else if (changes == 1 && position >= 2 * quarter) {
            REQUIRE(soloBus.setMode(SoloMode::postFader) == GraphResult::ok);
            positions.at(changes++) = position;
        } else if (changes == 2 && position >= 3 * quarter) {
            REQUIRE(soloBus.unsolo(monoNode) == GraphResult::ok);
            positions.at(changes++) = position;
        }
    }

    [[nodiscard]] bool madeAllChanges() const { return changes == positions.size(); }

    [[nodiscard]] juce::AudioBuffer<float> expected(const juce::AudioBuffer<float>& input) const {
        const auto [stereoSolo, postFader, monoUnsolo] = positions;
        const auto curve = [](const std::vector<LevelChange>& levelChanges) {
            return levelCurve(levelChanges, rampLength, numSamples);
        };

        // Every path passes the connection from the input, the bus and the connection to the
        // output, which all fade in at the start.
        std::vector<float> start = curve({{.position = 0, .target = 1.0f}});
        for (float& level : start)
            level *= level * level;

        const std::vector<float> monoBefore =
            curve({{.position = 0, .target = 1.0f}, {.position = postFader, .target = 0.0f}});
        const std::vector<float> monoAfter =
            product(curve({{.position = 0, .target = 0.5f}}),
                    curve({{.position = postFader, .target = 1.0f},
                           {.position = monoUnsolo, .target = 0.0f}}));
        const std::vector<float> stereoBefore = curve(
            {{.position = stereoSolo, .target = 1.0f}, {.position = postFader, .target = 0.0f}});
        const std::vector<float> stereoAfter =
            product(curve({{.position = 0, .target = 0.25f}}),
                    curve({{.position = postFader, .target = 1.0f}}));

        juce::AudioBuffer<float> result(2, numSamples);
        result.clear();
        for (int side = 0; side < 2; ++side) {
            addWithCurve(result, side, input, 0, product(start, monoBefore));
            addWithCurve(result, side, input, 1 + side, product(start, stereoBefore));
            addWithCurve(result, side, input, 1 + side, product(start, stereoAfter));
        }
        // Panned hard left, the mono strip reaches the left side only.
        addWithCurve(result, 0, input, 0, product(start, monoAfter));
        return result;
    }

private:
    static constexpr int quarter = numSamples / 4;

    static std::vector<float> product(std::vector<float> first, const std::vector<float>& second) {
        for (std::size_t sample = 0; sample < first.size(); ++sample)
            first[sample] *= second[sample];
        return first;
    }

    Graph graph;
    std::shared_ptr<ChannelStrip> mono = std::make_shared<ChannelStrip>(1, loudestPanCentre);
    std::shared_ptr<ChannelStrip> stereo = std::make_shared<ChannelStrip>(2, loudestPanCentre);
    NodeId monoNode = graph.addNode(mono);
    NodeId stereoNode = graph.addNode(stereo);
    SoloBus soloBus;
    // Where each change was made, in the order of change().
    std::array<int, 3> positions{};
    std::size_t changes = 0;
};

} // namespace

// Like the other render tests, the render is checked against a computed expectation first.
TEST_CASE("Solos on the solo bus match the reference", "[engine][solo][render]") {
    constexpr double sampleRate = 48000.0;
    constexpr std::array blockSizes{64, 1, 256, 100, 300, 37};

    GraphRenderer renderer;
    SoloRenderScene scene(renderer);
    const auto input = makeTestSignal(3, SoloRenderScene::numSamples);
    const auto rendered = renderInBlocks(renderer, input, 2, blockSizes,
                                         [&scene](int position) { scene.change(position); });

    CHECK(scene.madeAllChanges());
    checkAudio(scene.expected(input), rendered);

    const ReferenceCheck check =
        checkAgainstReference(rendered, sampleRate, "solo-bus", defaultReferenceDirectories(),
                              defaultTolerance, referenceModeFromEnvironment());
    INFO(check.message);
    CHECK(check.passed);
}

} // namespace daw::test
