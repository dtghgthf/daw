// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "TestNodes.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <memory>
#include <thread>

namespace daw::test {

namespace {

// Connects hardware input 0 to output 0 if needed, sets a level and disconnects every third time.
void changeLevelOrConnection(Graph& graph, int change) {
    const OutputChannel source{.node = graph.hardwareInputNode(), .channel = 0};
    const InputChannel destination{.node = graph.hardwareOutputNode(), .channel = 0};
    if (!graph.isConnected(source, destination)) {
        REQUIRE(graph.connect(source, destination) == GraphResult::ok);
        REQUIRE(graph.commit() == GraphResult::ok);
    }
    REQUIRE(graph.setLevel(requireConnectionId(graph, source, destination),
                           static_cast<float>(change % 4) * 0.5f) == GraphResult::ok);
    if (change % 3 == 0) {
        REQUIRE(graph.disconnect(source, destination) == GraphResult::ok);
        REQUIRE(graph.commit() == GraphResult::ok);
    }
    graph.removeFadedOut();
}

} // namespace

// Meant for the tsan and asan presets: they report data races and use of freed memory between the
// control thread and the audio thread.
TEST_CASE("The graph can change while the audio thread renders", "[engine][threads]") {
    constexpr int numChanges = 2000;
    constexpr int blockSize = 64;
    int destructions = 0;

    {
        GraphRenderer renderer;
        Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = blockSize},
                    renderer);
        std::atomic<bool> stop{false};

        std::thread audioThread([&renderer, &stop] {
            std::array<float, blockSize> input{};
            std::array<float, blockSize> output{};
            const std::array<const float*, 1> inputs{input.data()};
            const std::array<float*, 1> outputs{output.data()};

            while (!stop.load())
                renderer.process(inputs, outputs, blockSize);
        });

        for (int change = 0; change < numChanges; ++change) {
            const NodeId node = graph.addNode(std::make_unique<CountedNode>(destructions));
            requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = 0},
                              {.node = node, .channel = 0});
            requireConnection(graph, {.node = node, .channel = 0},
                              {.node = graph.hardwareOutputNode(), .channel = 0});
            REQUIRE(graph.commit() == GraphResult::ok);

            REQUIRE(graph.removeNode(node) == GraphResult::ok);
            REQUIRE(graph.commit() == GraphResult::ok);
            graph.removeFadedOut();
        }

        stop = true;
        audioThread.join();
    }

    CHECK(destructions == numChanges);
}

// Meant for the tsan and asan presets, like the test above.
TEST_CASE("The settings can change while the audio thread renders", "[engine][threads]") {
    constexpr int numChanges = 2000;
    constexpr int blockSize = 64;
    constexpr GraphSettings mono{.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 16};
    constexpr GraphSettings stereo{
        .hardwareInputs = 2, .hardwareOutputs = 2, .maxBlockSize = blockSize};

    GraphRenderer renderer;
    Graph graph(stereo, renderer);
    for (int channel = 0; channel < 2; ++channel) {
        requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = channel},
                          {.node = graph.hardwareOutputNode(), .channel = channel});
    }
    REQUIRE(graph.commit() == GraphResult::ok);
    std::atomic<bool> stop{false};

    std::thread audioThread([&renderer, &stop] {
        std::array<std::array<float, blockSize>, 2> inputs{};
        std::array<std::array<float, blockSize>, 2> outputs{};
        const std::array<const float*, 2> inputPointers{inputs[0].data(), inputs[1].data()};
        const std::array<float*, 2> outputPointers{outputs[0].data(), outputs[1].data()};

        while (!stop.load())
            renderer.process(inputPointers, outputPointers, blockSize);
    });

    for (int change = 0; change < numChanges; ++change) {
        graph.changeSettings(change % 2 == 0 ? mono : stereo);
        REQUIRE(graph.commit() == GraphResult::ok);
    }

    stop = true;
    audioThread.join();
}

// Meant for the tsan and asan presets, like the tests above.
TEST_CASE("Levels and fades can change while the audio thread renders", "[engine][threads]") {
    constexpr int numChanges = 2000;
    constexpr int blockSize = 64;

    GraphRenderer renderer;
    Graph graph(
        {.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = blockSize, .rampLength = 32},
        renderer);
    std::atomic<bool> stop{false};

    std::thread audioThread([&renderer, &stop] {
        std::array<float, blockSize> input{};
        std::array<float, blockSize> output{};
        const std::array<const float*, 1> inputs{input.data()};
        const std::array<float*, 1> outputs{output.data()};

        while (!stop.load())
            renderer.process(inputs, outputs, blockSize);
    });

    for (int change = 0; change < numChanges; ++change)
        changeLevelOrConnection(graph, change);

    stop = true;
    audioThread.join();
}

} // namespace daw::test
