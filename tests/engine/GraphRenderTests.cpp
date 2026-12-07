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
#include <memory>

namespace daw::test {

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

} // namespace daw::test
