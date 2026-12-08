// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "TestNodes.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "support/AudioComparison.h"
#include "support/ReferenceAudio.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace daw::test {

namespace {

// A change of a connection's target level at a sample position.
struct LevelChange {
    int position = 0;
    float target = 0.0f;
};

// The level of a connection at every sample, as ConnectionLevel ramps it: in a straight line over
// rampLength samples from wherever it is, starting at 0.
std::vector<float> levelCurve(const std::vector<LevelChange>& changes, int rampLength,
                              int numSamples) {
    std::vector<float> curve(static_cast<std::size_t>(numSamples));
    float current = 0.0f;
    float start = 0.0f;
    float target = 0.0f;
    float step = 0.0f;
    int done = rampLength;
    std::size_t next = 0;
    for (int sample = 0; sample < numSamples; ++sample) {
        if (next < changes.size() && changes[next].position == sample) {
            start = current;
            target = changes[next++].target;
            step = (target - start) / static_cast<float>(rampLength);
            done = 0;
        }
        if (done < rampLength) {
            ++done;
            current = done == rampLength ? target : start + (step * static_cast<float>(done));
        }
        curve[static_cast<std::size_t>(sample)] = current;
    }
    return curve;
}

// Adds input channel `from`, scaled by curve, to channel `to` of expected.
void addWithCurve(juce::AudioBuffer<float>& expected, int to, const juce::AudioBuffer<float>& input,
                  int from, const std::vector<float>& curve) {
    for (int sample = 0; sample < expected.getNumSamples(); ++sample) {
        expected.addSample(to, sample,
                           curve[static_cast<std::size_t>(sample)] * input.getSample(from, sample));
    }
}

// The graph of the level ramp render test and the level changes it makes while rendering.
class LevelRampScene {
public:
    static constexpr int numSamples = 12000; // 0.25 s at 48 kHz
    static constexpr int rampLength = 480;   // 10 ms

    explicit LevelRampScene(GraphRenderer& renderer)
        : graph({.hardwareInputs = 2,
                 .hardwareOutputs = 2,
                 .maxBlockSize = 256,
                 .rampLength = rampLength},
                renderer) {
        requireConnection(graph, in0, out0);
        requireConnection(graph, in1, out0);
        requireConnection(graph, in1, out1);
        REQUIRE(graph.setLevel(requireConnectionId(graph, in1, out0), 0.5f) == GraphResult::ok);
        fadingOut = requireConnectionId(graph, in1, out1);
        REQUIRE(graph.commit() == GraphResult::ok);
    }

    // Called before every block: lowers a level after a quarter, disconnects after half and
    // connects after three quarters.
    void change(int position) {
        graph.removeFadedOut();
        if (in0ToOut0.size() == 1 && position >= numSamples / 4)
            lowerLevel(position);
        else if (in1ToOut1.size() == 1 && position >= numSamples / 2)
            disconnect(position);
        else if (in0ToOut1.empty() && position >= 3 * numSamples / 4)
            connect(position);
    }

    // Whether every change was made and the faded-out connection is gone from the graph.
    [[nodiscard]] bool madeAllChanges() const {
        return in0ToOut1.size() == 1 && !graph.level(fadingOut).has_value();
    }

    [[nodiscard]] juce::AudioBuffer<float> expected(const juce::AudioBuffer<float>& input) const {
        juce::AudioBuffer<float> result(2, numSamples);
        result.clear();
        addWithCurve(result, 0, input, 0, levelCurve(in0ToOut0, rampLength, numSamples));
        addWithCurve(result, 0, input, 1, levelCurve(in1ToOut0, rampLength, numSamples));
        addWithCurve(result, 1, input, 1, levelCurve(in1ToOut1, rampLength, numSamples));
        addWithCurve(result, 1, input, 0, levelCurve(in0ToOut1, rampLength, numSamples));
        return result;
    }

private:
    void lowerLevel(int position) {
        REQUIRE(graph.setLevel(requireConnectionId(graph, in0, out0), 0.25f) == GraphResult::ok);
        in0ToOut0.push_back({.position = position, .target = 0.25f});
    }

    void disconnect(int position) {
        REQUIRE(graph.disconnect(in1, out1) == GraphResult::ok);
        REQUIRE(graph.commit() == GraphResult::ok);
        in1ToOut1.push_back({.position = position, .target = 0.0f});
    }

    void connect(int position) {
        requireConnection(graph, in0, out1);
        REQUIRE(graph.commit() == GraphResult::ok);
        in0ToOut1.push_back({.position = position, .target = 1.0f});
    }

    Graph graph;
    OutputChannel in0{.node = graph.hardwareInputNode(), .channel = 0};
    OutputChannel in1{.node = graph.hardwareInputNode(), .channel = 1};
    InputChannel out0{.node = graph.hardwareOutputNode(), .channel = 0};
    InputChannel out1{.node = graph.hardwareOutputNode(), .channel = 1};
    ConnectionId fadingOut;
    // The target changes of every connection, as the expectation needs them.
    std::vector<LevelChange> in0ToOut0{{.position = 0, .target = 1.0f}};
    std::vector<LevelChange> in1ToOut0{{.position = 0, .target = 0.5f}};
    std::vector<LevelChange> in1ToOut1{{.position = 0, .target = 1.0f}};
    std::vector<LevelChange> in0ToOut1;
};

} // namespace

// Two inputs, a node in between, fan-out and summing, then a routing change while rendering. The
// render is checked against a computed expectation first, so that a reference written with
// DAW_UPDATE_REFERENCES=1 is known to be right.
TEST_CASE("A routing change while rendering matches the reference", "[engine][render]") {
    constexpr double sampleRate = 48000.0;
    constexpr int numSamples = 12000; // 0.25 s
    // Includes a single sample, the maximum block size and a block longer than the maximum.
    constexpr std::array blockSizes{64, 1, 256, 100, 300, 37};

    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 2, .hardwareOutputs = 2, .maxBlockSize = 256}, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();

    // First half: input 0 at half level on both outputs, input 1 added to output 1.
    const NodeId gain = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    requireConnection(graph, {.node = in, .channel = 0}, {.node = gain, .channel = 0});
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = out, .channel = 1});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 1});
    REQUIRE(graph.commit() == GraphResult::ok);

    // Second half: the gain node is gone and the inputs reach the outputs swapped.
    int changePosition = -1;
    const auto changeRouting = [&](int position) {
        if (changePosition >= 0 || position < numSamples / 2)
            return;

        REQUIRE(graph.removeNode(gain) == GraphResult::ok);
        REQUIRE(graph.disconnect({.node = in, .channel = 1}, {.node = out, .channel = 1}) ==
                GraphResult::ok);
        requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 1});
        requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 0});
        REQUIRE(graph.commit() == GraphResult::ok);
        changePosition = position;
    };

    const auto input = makeTestSignal(2, numSamples);
    const auto rendered = renderInBlocks(renderer, input, 2, blockSizes, changeRouting);

    juce::AudioBuffer<float> expected(2, numSamples);
    expected.clear();
    expected.addFrom(0, 0, input, 0, 0, changePosition, 0.5f);
    expected.addFrom(1, 0, input, 0, 0, changePosition, 0.5f);
    expected.addFrom(1, 0, input, 1, 0, changePosition);
    const int rest = numSamples - changePosition;
    expected.addFrom(0, changePosition, input, 1, changePosition, rest);
    expected.addFrom(1, changePosition, input, 0, changePosition, rest);
    checkAudio(expected, rendered);

    const ReferenceCheck check = checkAgainstReference(
        rendered, sampleRate, "graph-routing-change", defaultReferenceDirectories(),
        defaultTolerance, referenceModeFromEnvironment());
    INFO(check.message);
    CHECK(check.passed);
}

// A node is removed while rendering. Its connections fade out with it, so its output reaches the
// hardware output scaled by both ramps: the one into the node and the one out of it. Like the
// routing change above, the render is checked against a computed expectation first.
TEST_CASE("A removed node fades out through its connections", "[engine][render]") {
    constexpr double sampleRate = 48000.0;
    constexpr int numSamples = 1024;
    constexpr int rampLength = 96;
    constexpr std::array blockSizes{64, 1, 256, 100, 300, 37};

    GraphRenderer renderer;
    Graph graph(
        {.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 256, .rampLength = rampLength},
        renderer);
    const NodeId node = graph.addNode(std::make_unique<GainNode>(1, 1.0f));
    requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = 0},
                      {.node = node, .channel = 0});
    requireConnection(graph, {.node = node, .channel = 0},
                      {.node = graph.hardwareOutputNode(), .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    int removal = -1;
    const auto remove = [&graph, node, &removal](int position) {
        graph.removeFadedOut();
        if (removal < 0 && position >= numSamples / 4) {
            REQUIRE(graph.removeNode(node) == GraphResult::ok);
            REQUIRE(graph.commit() == GraphResult::ok);
            removal = position;
        }
    };
    const auto input = makeTestSignal(1, numSamples);
    const auto rendered = renderInBlocks(renderer, input, 1, blockSizes, remove);

    std::vector<float> curve =
        levelCurve({{.position = 0, .target = 1.0f}, {.position = removal, .target = 0.0f}},
                   rampLength, numSamples);
    for (float& level : curve)
        level *= level;
    juce::AudioBuffer<float> expected(1, numSamples);
    expected.clear();
    addWithCurve(expected, 0, input, 0, curve);
    checkAudio(expected, rendered);

    const ReferenceCheck check = checkAgainstReference(
        rendered, sampleRate, "graph-node-removal", defaultReferenceDirectories(), defaultTolerance,
        referenceModeFromEnvironment());
    INFO(check.message);
    CHECK(check.passed);
}

// Levels and connections change while rendering, each with a ramp: connections fade in, a level
// changes, a connection fades out and is removed, another fades in. Like the routing change above,
// the render is checked against a computed expectation first.
TEST_CASE("Level ramps while rendering match the reference", "[engine][render][level]") {
    constexpr double sampleRate = 48000.0;
    constexpr std::array blockSizes{64, 1, 256, 100, 300, 37};

    GraphRenderer renderer;
    LevelRampScene scene(renderer);
    const auto input = makeTestSignal(2, LevelRampScene::numSamples);
    const auto rendered = renderInBlocks(renderer, input, 2, blockSizes,
                                         [&scene](int position) { scene.change(position); });

    CHECK(scene.madeAllChanges());
    checkAudio(scene.expected(input), rendered);

    const ReferenceCheck check = checkAgainstReference(
        rendered, sampleRate, "graph-level-ramps", defaultReferenceDirectories(), defaultTolerance,
        referenceModeFromEnvironment());
    INFO(check.message);
    CHECK(check.passed);
}

} // namespace daw::test
