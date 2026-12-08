// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GraphTestHelpers.h"
#include "TestNodes.h"
#include "engine/Graph.h"
#include "engine/GraphModel.h"
#include "engine/GraphRenderer.h"
#include "engine/ProcessingOrder.h"
#include "engine/RenderPlan.h"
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

// A plan that leads hardware input 0 through a GainNode to hardware output 0.
std::unique_ptr<RenderPlan> planWithGain(float gain) {
    GraphModel model;
    model.hardwareInput = NodeId{1};
    model.hardwareOutput = NodeId{2};
    model.maxBlockSize = numSamples;
    const NodeId gainNode{3};
    model.nodes[model.hardwareInput] = {.numInputs = 0, .numOutputs = 1, .processor = nullptr};
    model.nodes[model.hardwareOutput] = {.numInputs = 1, .numOutputs = 0, .processor = nullptr};
    model.nodes[gainNode] = {
        .numInputs = 1, .numOutputs = 1, .processor = std::make_shared<GainNode>(1, gain)};
    model.connections = {
        {{.source = {.node = model.hardwareInput, .channel = 0},
          .destination = {.node = gainNode, .channel = 0}},
         fullLevel()},
        {{.source = {.node = gainNode, .channel = 0},
          .destination = {.node = model.hardwareOutput, .channel = 0}},
         fullLevel()},
    };

    std::unique_ptr<RenderPlan> plan;
    if (const auto order = processingOrder(model))
        plan = std::make_unique<RenderPlan>(model, *order);
    REQUIRE(plan != nullptr);
    return plan;
}

void checkRendersGain(GraphRenderer& renderer, float gain) {
    const juce::AudioBuffer<float> input = makeTestSignal(1, numSamples);
    juce::AudioBuffer<float> expected(input);
    expected.applyGain(gain);

    checkAudio(expected, renderInBlocks(renderer, input, 1, blockSizes));
}

} // namespace

TEST_CASE("Without a plan the outputs are silent", "[engine][renderer]") {
    GraphRenderer renderer;
    juce::AudioBuffer<float> silence(1, numSamples);
    silence.clear();

    checkAudio(silence, renderInBlocks(renderer, makeTestSignal(1, numSamples), 1, blockSizes));
}

TEST_CASE("Without a plan a null output is skipped", "[engine][renderer]") {
    GraphRenderer renderer;
    juce::AudioBuffer<float> output(2, numSamples);
    output.clear();
    output.setSample(1, 0, 1.0f);
    const std::array<const float*, 0> inputs{};
    const std::array<float*, 2> outputs{nullptr, output.getWritePointer(1)};

    renderer.process(inputs, outputs, numSamples);

    juce::AudioBuffer<float> silence(2, numSamples);
    silence.clear();
    checkAudio(silence, output);
}

// A node without connections leaves the graph at once when it is removed, without a fade.
TEST_CASE("A plan the audio thread never took is deleted when the next one arrives",
          "[engine][renderer]") {
    int destructions = 0;
    GraphRenderer renderer;
    Graph graph(mono, renderer);
    const NodeId node = graph.addNode(std::make_unique<CountedNode>(destructions));
    REQUIRE(graph.commit() == GraphResult::ok);

    REQUIRE(graph.removeNode(node) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);

    CHECK(destructions == 1);
}

TEST_CASE("A removed node lives until the audio thread no longer uses it", "[engine][renderer]") {
    int destructions = 0;
    GraphRenderer renderer;
    Graph graph(mono, renderer);
    const NodeId node = graph.addNode(std::make_unique<CountedNode>(destructions));
    REQUIRE(graph.commit() == GraphResult::ok);
    renderOneBlock(renderer);

    REQUIRE(graph.removeNode(node) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    CHECK(destructions == 0); // the audio thread still renders the old plan

    renderOneBlock(renderer);
    CHECK(destructions == 0); // the old plan is retired but not yet collected

    renderer.collectRetiredPlans();
    CHECK(destructions == 1);
}

TEST_CASE("A removed node with connections stays until they have faded out", "[engine][renderer]") {
    int destructions = 0;
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = 64, .rampLength = 16},
                renderer);
    const NodeId node = addCountedNode(graph, destructions);
    REQUIRE(graph.commit() == GraphResult::ok);
    renderOneBlock(renderer);

    REQUIRE(graph.removeNode(node) == GraphResult::ok);
    REQUIRE(graph.commit() == GraphResult::ok);
    graph.removeFadedOut();
    renderOneBlock(renderer); // fades the connections out
    renderer.collectRetiredPlans();
    CHECK(destructions == 0); // the fade wasn't rendered when removeFadedOut() looked

    graph.removeFadedOut();
    renderOneBlock(renderer);
    renderer.collectRetiredPlans();
    CHECK(destructions == 1);
}

// A block that is still running while a commit collects the retired plans can retire a plan after
// the collection. The new plan of that commit must still go live.
TEST_CASE("A new plan goes live while a retired plan waits to be collected", "[engine][renderer]") {
    GraphRenderer renderer;
    renderer.submit(planWithGain(1.0f));
    renderOneBlock(renderer);
    renderer.submit(planWithGain(2.0f));
    renderOneBlock(renderer); // retires the plan with gain 1

    renderer.submit(planWithGain(3.0f));
    checkRendersGain(renderer, 3.0f);
}

} // namespace daw::test
