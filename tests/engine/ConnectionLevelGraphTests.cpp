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
#include <limits>
#include <memory>
#include <tuple>

namespace daw::test {

namespace {

constexpr int numSamples = 256;
constexpr std::array blockSizes{64};
constexpr GraphSettings stereo{
    .hardwareInputs = 2, .hardwareOutputs = 2, .maxBlockSize = 64, .rampLength = 0};

// Hardware input 0 to hardware output `output`.
struct HardwareConnection {
    OutputChannel source;
    InputChannel destination;
};

HardwareConnection firstInputTo(const Graph& graph, int output) {
    return {.source = {.node = graph.hardwareInputNode(), .channel = 0},
            .destination = {.node = graph.hardwareOutputNode(), .channel = output}};
}

ConnectionId requireId(const Graph& graph, HardwareConnection connection) {
    return requireConnectionId(graph, connection.source, connection.destination);
}

// What the outputs carry when input 0 reaches output 0 at level, and nothing else is connected.
juce::AudioBuffer<float> firstInputOnFirstOutput(const juce::AudioBuffer<float>& input,
                                                 float level) {
    juce::AudioBuffer<float> expected(2, numSamples);
    expected.clear();
    expected.addFrom(0, 0, input, 0, 0, numSamples, level);
    return expected;
}

void render(GraphRenderer& renderer) {
    std::ignore = renderInBlocks(renderer, makeTestSignal(2, numSamples), 2, blockSizes);
}

} // namespace

TEST_CASE("A connection has an id and level 1", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection first = firstInputTo(graph, 0);
    const HardwareConnection second = firstInputTo(graph, 1);

    CHECK_FALSE(graph.connectionId(first.source, first.destination).has_value());
    requireConnection(graph, first.source, first.destination);
    requireConnection(graph, second.source, second.destination);

    const ConnectionId firstId = requireId(graph, first);
    CHECK(firstId != requireId(graph, second));
    CHECK(graph.level(firstId) == 1.0f);
}

TEST_CASE("Connection ids are never reused", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);

    requireConnection(graph, connection.source, connection.destination);
    REQUIRE(graph.commit() == GraphResult::ok);
    const ConnectionId first = requireId(graph, connection);
    REQUIRE(graph.disconnect(connection.source, connection.destination) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    render(renderer);
    graph.removeSilentConnections();

    requireConnection(graph, connection.source, connection.destination);
    CHECK(requireId(graph, connection) != first);
    CHECK_FALSE(graph.level(first).has_value());
}

TEST_CASE("Setting a level keeps it within the limits", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    const ConnectionId id = requireId(graph, connection);

    CHECK(graph.setLevel(id, 0.5f) == GraphResult::ok);
    CHECK(graph.level(id) == 0.5f);
    CHECK(graph.setLevel(id, -1.0f) == GraphResult::ok);
    CHECK(graph.level(id) == 0.0f);
    CHECK(graph.setLevel(id, 100.0f) == GraphResult::ok);
    CHECK(graph.level(id) == connectionLevelLimit);
    CHECK(graph.setLevel(id, std::numeric_limits<float>::quiet_NaN()) == GraphResult::ok);
    CHECK(graph.level(id) == 0.0f);
    CHECK(graph.setLevel(ConnectionId{1000}, 1.0f) == GraphResult::unknownConnection);
}

TEST_CASE("A level takes effect without a commit", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.setLevel(requireId(graph, connection), 0.25f) == GraphResult::ok);
    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input, 0.25f),
               renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A level stays when a commit fails", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    REQUIRE(graph.commit() == GraphResult::ok);
    const ConnectionId id = requireId(graph, connection);

    const NodeId loop = graph.addNode(std::make_unique<GainNode>(1, 1.0f));
    requireConnection(graph, {.node = loop, .channel = 0}, {.node = loop, .channel = 0});
    REQUIRE(graph.setLevel(id, 0.25f) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::cycle);

    CHECK(graph.level(id) == 0.25f);
    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input, 0.25f),
               renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A disconnected connection stays until it is silent", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    const ConnectionId id = requireId(graph, connection);
    REQUIRE(graph.commit() == GraphResult::ok);
    render(renderer);

    REQUIRE(graph.disconnect(connection.source, connection.destination) == GraphResult::ok);
    CHECK_FALSE(graph.isConnected(connection.source, connection.destination));
    CHECK(graph.disconnect(connection.source, connection.destination) == GraphResult::notConnected);
    REQUIRE(graph.commit() == GraphResult::ok);

    // The audio thread hasn't faded it out yet.
    graph.removeSilentConnections();
    CHECK(graph.level(id).has_value());

    render(renderer);
    graph.removeSilentConnections();
    CHECK_FALSE(graph.level(id).has_value());
}

TEST_CASE("Setting a level during the fade-out doesn't stop it", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    const ConnectionId id = requireId(graph, connection);
    REQUIRE(graph.commit() == GraphResult::ok);
    REQUIRE(graph.disconnect(connection.source, connection.destination) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.setLevel(id, 0.5f) == GraphResult::ok);
    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input, 0.0f),
               renderInBlocks(renderer, input, 2, blockSizes));

    graph.removeSilentConnections();
    CHECK_FALSE(graph.level(id).has_value());
}

TEST_CASE("Connecting during the fade-out keeps id and level", "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    const ConnectionId id = requireId(graph, connection);
    REQUIRE(graph.setLevel(id, 0.5f) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.disconnect(connection.source, connection.destination) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    REQUIRE(graph.connect(connection.source, connection.destination) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    CHECK(requireId(graph, connection) == id);
    CHECK(graph.level(id) == 0.5f);
    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input, 0.5f),
               renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A connection made again after its fade-out fades in with the next commit",
          "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 0);
    requireConnection(graph, connection.source, connection.destination);
    const ConnectionId id = requireId(graph, connection);
    REQUIRE(graph.commit() == GraphResult::ok);
    REQUIRE(graph.disconnect(connection.source, connection.destination) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    render(renderer);

    // Connected again but not committed while the silent connection is removed.
    REQUIRE(graph.connect(connection.source, connection.destination) == GraphResult::ok);
    graph.removeSilentConnections();
    CHECK(requireId(graph, connection) == id);
    REQUIRE(graph.commit() == GraphResult::ok);

    const auto input = makeTestSignal(2, numSamples);
    checkAudio(firstInputOnFirstOutput(input, 1.0f),
               renderInBlocks(renderer, input, 2, blockSizes));
}

TEST_CASE("A disconnected connection to a missing hardware channel is removed at once",
          "[engine][level]") {
    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    const HardwareConnection connection = firstInputTo(graph, 1);
    requireConnection(graph, connection.source, connection.destination);
    const ConnectionId id = requireId(graph, connection);
    REQUIRE(graph.commit() == GraphResult::ok);
    graph.changeSettings({.hardwareInputs = 2, .hardwareOutputs = 1, .maxBlockSize = 64});
    REQUIRE(graph.disconnect(connection.source, connection.destination) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    graph.removeSilentConnections();
    CHECK_FALSE(graph.level(id).has_value());
}

} // namespace daw::test
