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

namespace daw::test {

namespace {

constexpr int numSamples = 1000;
// Includes a single sample, the maximum block size and a block longer than the maximum.
constexpr std::array blockSizes{64, 1, 256, 100, 300, 37};
constexpr GraphSettings stereo{.hardwareInputs = 2, .hardwareOutputs = 2, .maxBlockSize = 256};

juce::AudioBuffer<float> silence(int numChannels) {
    juce::AudioBuffer<float> buffer(numChannels, numSamples);
    buffer.clear();
    return buffer;
}

} // namespace

TEST_CASE("One output can feed several inputs", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 1});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    auto expected = silence(2);
    expected.copyFrom(0, 0, input, 0, 0, numSamples);
    expected.copyFrom(1, 0, input, 0, 0, numSamples);

    checkAudio(expected, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("Connections into one input are summed", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    auto expected = silence(2);
    expected.copyFrom(0, 0, input, 0, 0, numSamples);
    expected.addFrom(0, 0, input, 1, 0, numSamples);

    checkAudio(expected, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("Connections into a node input are summed", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    const NodeId gain = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    requireConnection(graph, {.node = in, .channel = 0}, {.node = gain, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = gain, .channel = 0});
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    auto expected = silence(2);
    expected.addFrom(0, 0, input, 0, 0, numSamples, 0.5f);
    expected.addFrom(0, 0, input, 1, 0, numSamples, 0.5f);

    checkAudio(expected, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("Nodes without connections are processed", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    int calls = 0;
    (void)graph.addNode(std::make_unique<ProcessCountingNode>(calls));
    REQUIRE(graph.commit() == GraphResult::ok);

    constexpr std::array blocksOf100{100};
    (void)renderInBlocks(renderer, makeTestSignal(2, numSamples), 2, blocksOf100);

    CHECK(calls == numSamples / 100);
}

TEST_CASE("A maximum block size below 1 is raised to 1", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 0}, renderer);
    requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = 0},
                      {.node = graph.hardwareOutputNode(), .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(1, numSamples);

    checkAudio(input, renderInBlocks(renderer, input, 1, blockSizes));
}

TEST_CASE("A maximum block size above the limit is lowered to it", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = blockSizeLimit + 1},
                renderer);
    int calls = 0;
    (void)graph.addNode(std::make_unique<ProcessCountingNode>(calls));
    REQUIRE(graph.commit() == GraphResult::ok);

    // One block one sample longer than the limit is rendered in two parts.
    constexpr std::array oneBlock{blockSizeLimit + 1};
    (void)renderInBlocks(renderer, makeTestSignal(1, blockSizeLimit + 1), 1, oneBlock);

    CHECK(calls == 2);
}

TEST_CASE("A changed maximum block size takes effect with commit", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    int calls = 0;
    (void)graph.addNode(std::make_unique<ProcessCountingNode>(calls));
    REQUIRE(graph.commit() == GraphResult::ok);
    constexpr std::array blocksOf200{200};
    const auto input = makeTestSignal(2, 200);

    (void)renderInBlocks(renderer, input, 2, blocksOf200);
    CHECK(calls == 1);

    graph.changeSettings({.hardwareInputs = 2, .hardwareOutputs = 2, .maxBlockSize = 100});
    REQUIRE(graph.commit() == GraphResult::ok);
    (void)renderInBlocks(renderer, input, 2, blocksOf200);
    CHECK(calls == 3);
}

TEST_CASE("An input without a connection is silent", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    const NodeId gain = graph.addNode(std::make_unique<GainNode>(2, 0.5f));
    requireConnection(graph, {.node = in, .channel = 0}, {.node = gain, .channel = 0});
    requireConnection(graph, {.node = gain, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = gain, .channel = 1}, {.node = out, .channel = 1});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    auto expected = silence(2);
    expected.addFrom(0, 0, input, 0, 0, numSamples, 0.5f);

    checkAudio(expected, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("Channels can be swapped", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 1});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    auto expected = silence(2);
    expected.copyFrom(0, 0, input, 1, 0, numSamples);
    expected.copyFrom(1, 0, input, 0, 0, numSamples);

    checkAudio(expected, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("Nodes run in processing order, not in the order they were added", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    const NodeId second = graph.addNode(std::make_unique<GainNode>(1, 0.5f));
    const NodeId first = graph.addNode(std::make_unique<GainNode>(1, 0.25f));
    requireConnection(graph, {.node = in, .channel = 0}, {.node = first, .channel = 0});
    requireConnection(graph, {.node = first, .channel = 0}, {.node = second, .channel = 0});
    requireConnection(graph, {.node = second, .channel = 0}, {.node = out, .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    auto expected = silence(2);
    expected.addFrom(0, 0, input, 0, 0, numSamples, 0.125f);

    checkAudio(expected, renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("Missing device channels are silent and extra ones are cleared", "[engine][render]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 1});
    REQUIRE(graph.commit() == GraphResult::ok);

    // The device has one input instead of two and three outputs instead of two.
    const auto input = makeTestSignal(1, numSamples);
    auto expected = silence(3);
    expected.copyFrom(0, 0, input, 0, 0, numSamples);

    checkAudio(expected, renderInBlocks(renderer, input, 3, blockSizes));
}

TEST_CASE("A null input from the device is silent and a null output is skipped",
          "[engine][render]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 2, .hardwareOutputs = 3, .maxBlockSize = 256}, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 0}, {.node = out, .channel = 2});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 1}, {.node = out, .channel = 1});
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    juce::AudioBuffer<float> output(3, numSamples);
    output.clear();
    const std::array<const float*, 2> inputs{nullptr, input.getReadPointer(1)};
    const std::array<float*, 3> outputs{output.getWritePointer(0), nullptr,
                                        output.getWritePointer(2)};
    // A value the renderer must overwrite.
    output.setSample(2, 0, 1.0f);

    renderer.process(inputs, outputs, numSamples);

    auto expected = silence(3);
    expected.copyFrom(0, 0, input, 1, 0, numSamples);
    checkAudio(expected, output);
}

} // namespace daw::test
