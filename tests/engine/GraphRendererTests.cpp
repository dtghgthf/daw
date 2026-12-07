// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "TestNodes.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>

namespace daw::test {

namespace {

constexpr int numSamples = 64;
constexpr std::array blockSizes{64};
constexpr GraphSettings mono{.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 64};

void renderOneBlock(GraphRenderer& renderer) {
    (void)renderInBlocks(renderer, makeTestSignal(1, numSamples), 1, blockSizes);
}

// Adds a CountedNode between the hardware input and output.
NodeId addCountedNode(Graph& graph, int& destructions) {
    const NodeId node = graph.addNode(std::make_unique<CountedNode>(destructions));
    requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = 0},
                      {.node = node, .channel = 0});
    requireConnection(graph, {.node = node, .channel = 0},
                      {.node = graph.hardwareOutputNode(), .channel = 0});
    return node;
}

} // namespace

TEST_CASE("Without a plan the outputs are silent", "[engine][renderer]") {
    GraphRenderer renderer;
    juce::AudioBuffer<float> silence(1, numSamples);
    silence.clear();

    checkAudio(silence, renderInBlocks(renderer, makeTestSignal(1, numSamples), 1, blockSizes));
}

TEST_CASE("A plan the audio thread never took is deleted when the next one arrives",
          "[engine][renderer]") {
    int destructions = 0;
    GraphRenderer renderer;
    Graph graph(mono, renderer);
    const NodeId node = addCountedNode(graph, destructions);
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.removeNode(node) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    CHECK(destructions == 1);
}

TEST_CASE("A removed node lives until the audio thread no longer uses it", "[engine][renderer]") {
    int destructions = 0;
    GraphRenderer renderer;
    Graph graph(mono, renderer);
    const NodeId node = addCountedNode(graph, destructions);
    REQUIRE(graph.commit() == GraphResult::ok);
    renderOneBlock(renderer);

    REQUIRE(graph.removeNode(node) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    CHECK(destructions == 0); // the audio thread still renders the old plan

    renderOneBlock(renderer);
    CHECK(destructions == 0); // the old plan is retired but not yet collected

    renderer.collectRetiredPlan();
    CHECK(destructions == 1);
}

} // namespace daw::test
