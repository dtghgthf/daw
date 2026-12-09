// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "TestNodes.h"
#include "engine/EngineLimits.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <memory>
#include <type_traits>
#include <utility>

namespace daw::test {

namespace {

constexpr int numSamples = 256;
constexpr std::array blockSizes{64};
constexpr GraphSettings stereo{.hardwareInputs = 2, .hardwareOutputs = 2, .maxBlockSize = 64};

// What the hardware outputs carry when only input 0 is connected, to output 0.
juce::AudioBuffer<float> firstInputOnFirstOutput(const juce::AudioBuffer<float>& input) {
    juce::AudioBuffer<float> expected(2, numSamples);
    expected.clear();
    expected.copyFrom(0, 0, input, 0, 0, numSamples);
    return expected;
}

} // namespace

// A copy would share the nodes and the renderer with the original.
static_assert(!std::is_copy_constructible_v<Graph> && !std::is_copy_assignable_v<Graph>);

TEST_CASE("Connecting checks nodes and channels", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    const NodeId unknown{1000};

    CHECK(graph.connect({.node = unknown, .channel = 0}, {.node = out, .channel = 0}) ==
          GraphResult::unknownNode);
    CHECK(graph.connect({.node = in, .channel = 0}, {.node = unknown, .channel = 0}) ==
          GraphResult::unknownNode);
    CHECK(graph.connect({.node = in, .channel = 2}, {.node = out, .channel = 0}) ==
          GraphResult::channelOutOfRange);
    CHECK(graph.connect({.node = in, .channel = 0}, {.node = out, .channel = -1}) ==
          GraphResult::channelOutOfRange);
    CHECK(graph.connect({.node = out, .channel = 0}, {.node = in, .channel = 0}) ==
          GraphResult::channelOutOfRange);

    CHECK(graph.connect({.node = in, .channel = 0}, {.node = out, .channel = 0}) ==
          GraphResult::ok);
    CHECK(graph.connect({.node = in, .channel = 0}, {.node = out, .channel = 0}) ==
          GraphResult::alreadyConnected);
}

TEST_CASE("Negative channel counts are raised to 0", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = -2, .hardwareOutputs = -1, .maxBlockSize = 64}, renderer);
    auto node = std::make_unique<GainNode>(-1, 1.0f);
    CHECK(node->numInputChannels() == 0);
    CHECK(node->numOutputChannels() == 0);
    (void)graph.addNode(std::move(node));
    CHECK(graph.hardwareInputs() == 0);

    CHECK(graph.connect({.node = graph.hardwareInputNode(), .channel = 0},
                        {.node = graph.hardwareOutputNode(), .channel = 0}) ==
          GraphResult::channelOutOfRange);
    REQUIRE(graph.commit() == GraphResult::ok);

    // The device output has no hardware output channel, so it is cleared.
    juce::AudioBuffer<float> silence(1, numSamples);
    silence.clear();
    checkAudio(silence, renderInBlocks(renderer, makeTestSignal(1, numSamples), 1, blockSizes));
}

TEST_CASE("Channel counts above the limit are lowered to it", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = channelLimit + 1,
                 .hardwareOutputs = channelLimit + 1,
                 .maxBlockSize = 64},
                renderer);
    const auto node = std::make_unique<GainNode>(channelLimit + 1, 1.0f);
    CHECK(node->numInputChannels() == channelLimit);
    CHECK(node->numOutputChannels() == channelLimit);
    CHECK(graph.hardwareInputs() == channelLimit);

    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    CHECK(graph.connect({.node = in, .channel = channelLimit - 1},
                        {.node = out, .channel = channelLimit - 1}) == GraphResult::ok);
    CHECK(graph.connect({.node = in, .channel = channelLimit}, {.node = out, .channel = 0}) ==
          GraphResult::channelOutOfRange);
    CHECK(graph.connect({.node = in, .channel = 0}, {.node = out, .channel = channelLimit}) ==
          GraphResult::channelOutOfRange);
}

TEST_CASE("Changed settings take effect with commit", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    CHECK(graph.connect({.node = in, .channel = 2}, {.node = out, .channel = 2}) ==
          GraphResult::channelOutOfRange);

    graph.changeSettings({.hardwareInputs = 3, .hardwareOutputs = 3, .maxBlockSize = 64});
    CHECK(graph.hardwareInputs() == 3);
    requireConnection(graph, {.node = in, .channel = 2}, {.node = out, .channel = 2});
    const auto input = makeTestSignal(3, numSamples);
    juce::AudioBuffer<float> silence(3, numSamples);
    silence.clear();
    checkAudio(silence, renderInBlocks(renderer, input, 3, blockSizes));

    REQUIRE(graph.commit() == GraphResult::ok);
    juce::AudioBuffer<float> expected(silence);
    expected.copyFrom(2, 0, input, 2, 0, numSamples);
    checkAudio(expected, renderInBlocks(renderer, input, 3, blockSizes));
}

TEST_CASE("A connection to a missing hardware channel is silent until the channel is back",
          "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 1});
    const auto input = makeTestSignal(2, numSamples);

    SECTION("Missing source") {
        graph.changeSettings({.hardwareInputs = 1, .hardwareOutputs = 2, .maxBlockSize = 64});
    }
    SECTION("Missing destination") {
        graph.changeSettings({.hardwareInputs = 2, .hardwareOutputs = 1, .maxBlockSize = 64});
    }
    REQUIRE(graph.commit() == GraphResult::ok);
    checkAudio(firstInputOnFirstOutput(input), renderInBlocks(renderer, input, 2, blockSizes));
    CHECK(graph.connect({.node = in, .channel = 1}, {.node = out, .channel = 1}) ==
          GraphResult::channelOutOfRange);

    graph.changeSettings(stereo);
    REQUIRE(graph.commit() == GraphResult::ok);
    checkAudio(input, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A connection to a missing hardware channel can be removed", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 1});
    graph.changeSettings({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 64});
    REQUIRE(graph.commit() == GraphResult::ok);

    CHECK(graph.disconnect({.node = in, .channel = 1}, {.node = out, .channel = 1}) ==
          GraphResult::ok);
    graph.changeSettings(stereo);
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input), renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A rejected commit discards changed settings too", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    graph.changeSettings({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 64});
    const NodeId gain = graph.addNode(std::make_unique<GainNode>(1, 1.0f));
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = gain, .channel = 0});

    REQUIRE(graph.commit() == GraphResult::cycle);

    CHECK(graph.connect({.node = graph.hardwareInputNode(), .channel = 1},
                        {.node = graph.hardwareOutputNode(), .channel = 1}) == GraphResult::ok);
}

TEST_CASE("The graph tells whether two channels are connected", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const OutputChannel source{.node = graph.hardwareInputNode(), .channel = 0};
    const InputChannel destination{.node = graph.hardwareOutputNode(), .channel = 1};
    CHECK_FALSE(graph.isConnected(source, destination));

    requireConnection(graph, source, destination);
    CHECK(graph.isConnected(source, destination));
    CHECK_FALSE(graph.isConnected(source, {.node = destination.node, .channel = 0}));

    REQUIRE(graph.disconnect(source, destination) == GraphResult::ok);
    CHECK_FALSE(graph.isConnected(source, destination));
}

TEST_CASE("The graph tells whether one node feeds another", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 64, .rampLength = 16},
                renderer);
    const NodeId first = graph.addNode(std::make_unique<GainNode>(1, 1.0f));
    const NodeId second = graph.addNode(std::make_unique<GainNode>(1, 1.0f));
    const NodeId third = graph.addNode(std::make_unique<GainNode>(1, 1.0f));
    requireConnection(graph, {.node = first, .channel = 0}, {.node = second, .channel = 0});
    requireConnection(graph, {.node = second, .channel = 0}, {.node = third, .channel = 0});

    CHECK(graph.feeds(first, third));
    CHECK(graph.feeds(second, second));
    CHECK_FALSE(graph.feeds(third, first));
    CHECK_FALSE(graph.feeds(graph.hardwareInputNode(), first));

    SECTION("A connection that fades out counts until it is removed") {
        REQUIRE(graph.commit() == GraphResult::ok);
        REQUIRE(graph.disconnect({.node = second, .channel = 0}, {.node = third, .channel = 0}) ==
                GraphResult::ok);
        REQUIRE(graph.commit() == GraphResult::ok);
        CHECK(graph.feeds(first, third));

        renderInBlocks(renderer, makeTestSignal(1, numSamples), 1, blockSizes);
        graph.removeFadedOut();
        CHECK_FALSE(graph.feeds(first, third));
        CHECK(graph.feeds(first, second));
    }
}

TEST_CASE("Disconnecting needs an existing connection", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});

    CHECK(graph.disconnect({.node = in, .channel = 1}, {.node = out, .channel = 0}) ==
          GraphResult::notConnected);
    CHECK(graph.disconnect({.node = in, .channel = 0}, {.node = out, .channel = 0}) ==
          GraphResult::ok);
    CHECK(graph.disconnect({.node = in, .channel = 0}, {.node = out, .channel = 0}) ==
          GraphResult::notConnected);
}

TEST_CASE("Only nodes that exist and aren't hardware can be removed", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);

    CHECK(graph.removeNode(graph.hardwareInputNode()) == GraphResult::hardwareNodeCannotBeRemoved);
    CHECK(graph.removeNode(graph.hardwareOutputNode()) == GraphResult::hardwareNodeCannotBeRemoved);
    CHECK(graph.removeNode(NodeId{1000}) == GraphResult::unknownNode);

    const NodeId gain = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    CHECK(graph.removeNode(gain) == GraphResult::ok);
    CHECK(graph.removeNode(gain) == GraphResult::unknownNode);
}

TEST_CASE("A removed node can't be connected or removed again while it fades out",
          "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    const NodeId gain = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.removeNode(gain) == GraphResult::ok);
    CHECK(!graph.isConnected({.node = gain, .channel = 0}, {.node = out, .channel = 0}));
    CHECK(graph.connect({.node = in, .channel = 0}, {.node = gain, .channel = 0}) ==
          GraphResult::unknownNode);
    CHECK(graph.removeNode(gain) == GraphResult::unknownNode);
}

TEST_CASE("A removed node whose connections fade out stays until they are silent",
          "[engine][graph]") {
    int destructions = 0;
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 64, .rampLength = 16},
                renderer);
    const NodeId out = graph.hardwareOutputNode();
    const NodeId node = graph.addNode(std::make_unique<CountedNode>(destructions));
    requireConnection(graph, {.node = node, .channel = 0}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);
    REQUIRE(graph.disconnect({.node = node, .channel = 0}, {.node = out, .channel = 0}) ==
            GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.removeNode(node) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    graph.removeFadedOut();
    renderer.collectRetiredPlans();
    CHECK(destructions == 0);
}

TEST_CASE("Edits take effect with commit", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    REQUIRE(graph.commit() == GraphResult::ok);
    const auto input = makeTestSignal(2, numSamples);

    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    juce::AudioBuffer<float> silence(2, numSamples);
    silence.clear();
    checkAudio(silence, renderInBlocks(renderer, input, 2, blockSizes));

    REQUIRE(graph.commit() == GraphResult::ok);
    checkAudio(firstInputOnFirstOutput(input), renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A commit that creates a cycle is rejected and the last graph keeps playing",
          "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    const NodeId first = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    const NodeId second = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    requireConnection(graph, {.node = first, .channel = 0}, {.node = second, .channel = 0});
    requireConnection(graph, {.node = second, .channel = 0}, {.node = first, .channel = 0});
    requireConnection(graph, {.node = second, .channel = 0}, {.node = out, .channel = 1});

    CHECK(graph.commit() == GraphResult::cycle);

    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input), renderInBlocks(renderer, input, 2, blockSizes));
    // The rejected edits are gone, including the nodes they added.
    CHECK(graph.removeNode(first) == GraphResult::unknownNode);
}

TEST_CASE("Removing a node removes its connections", "[engine][graph]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    const NodeId gain = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = gain, .channel = 0});
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = out, .channel = 1});
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.removeNode(gain) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input), renderInBlocks(renderer, input, 2, blockSizes));
}

} // namespace daw::test
