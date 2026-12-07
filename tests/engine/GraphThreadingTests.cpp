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
        }

        stop = true;
        audioThread.join();
    }

    CHECK(destructions == numChanges);
}

} // namespace daw::test
