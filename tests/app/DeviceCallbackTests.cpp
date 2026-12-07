// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/DeviceCallback.h"
#include "engine/EngineLimits.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "engine/GraphTestHelpers.h"
#include "support/TestSignals.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

namespace daw::test {

namespace {

constexpr int numSamples = 64;

juce::BigInteger bits(std::initializer_list<int> positions) {
    juce::BigInteger result;
    for (const int position : positions)
        result.setBit(position);
    return result;
}

// Calls the device callback with the given channels of input, packed one after the other as JUCE
// passes them, and returns what arrives at numOutputs packed outputs. Outputs start as NaN.
juce::AudioBuffer<float> callBack(DeviceCallback& callback, const juce::AudioBuffer<float>& input,
                                  std::initializer_list<int> inputChannels, int numOutputs) {
    std::vector<const float*> inputs;
    for (const int channel : inputChannels)
        inputs.push_back(input.getReadPointer(channel));

    juce::AudioBuffer<float> output(numOutputs, numSamples);
    std::vector<float*> outputs;
    for (int channel = 0; channel < numOutputs; ++channel) {
        juce::FloatVectorOperations::fill(output.getWritePointer(channel),
                                          std::numeric_limits<float>::quiet_NaN(), numSamples);
        outputs.push_back(output.getWritePointer(channel));
    }

    callback.audioDeviceIOCallbackWithContext(inputs.data(), static_cast<int>(inputs.size()),
                                              outputs.data(), numOutputs, numSamples, {});
    return output;
}

} // namespace

TEST_CASE("Active channels reach the graph at their physical position", "[app][device]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 4, .hardwareOutputs = 4, .maxBlockSize = numSamples}, renderer);
    const NodeId in = graph.hardwareInputNode();
    const NodeId out = graph.hardwareOutputNode();
    requireConnection(graph, {.node = in, .channel = 2}, {.node = out, .channel = 0});
    requireConnection(graph, {.node = in, .channel = 3}, {.node = out, .channel = 3});
    REQUIRE(graph.commit() == GraphResult::ok);

    DeviceCallback callback(renderer);
    const auto input = makeTestSignal(4, numSamples);
    juce::AudioBuffer<float> expected(2, numSamples);
    expected.copyFrom(0, 0, input, 2, 0, numSamples);
    expected.copyFrom(1, 0, input, 3, 0, numSamples);

    // Physical inputs 2 and 3 and outputs 0 and 3 are active.
    callback.setChannels(4, bits({2, 3}), 4, bits({0, 3}));
    checkAudio(expected, callBack(callback, input, {2, 3}, 2));

    // Switching input 0 on moves the packed channels, but not the routing.
    callback.setChannels(4, bits({0, 2, 3}), 4, bits({0, 3}));
    checkAudio(expected, callBack(callback, input, {0, 2, 3}, 2));
}

TEST_CASE("Outputs beyond the active channels are cleared", "[app][device]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = 1, .hardwareOutputs = 1, .maxBlockSize = numSamples}, renderer);
    requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = 0},
                      {.node = graph.hardwareOutputNode(), .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    DeviceCallback callback(renderer);
    callback.setChannels(1, bits({0}), 1, bits({0}));
    const auto input = makeTestSignal(1, numSamples);

    juce::AudioBuffer<float> expected(2, numSamples);
    expected.clear();
    expected.copyFrom(0, 0, input, 0, 0, numSamples);
    checkAudio(expected, callBack(callback, input, {0}, 2));
}

TEST_CASE("Channels at or above the limit are left out", "[app][device]") {
    GraphRenderer renderer;
    Graph graph({.hardwareInputs = channelLimit, .hardwareOutputs = 1, .maxBlockSize = numSamples},
                renderer);
    requireConnection(graph, {.node = graph.hardwareInputNode(), .channel = channelLimit - 1},
                      {.node = graph.hardwareOutputNode(), .channel = 0});
    REQUIRE(graph.commit() == GraphResult::ok);

    DeviceCallback callback(renderer);
    juce::BigInteger inputs;
    inputs.setRange(channelLimit - 1, 2, true);
    callback.setChannels(channelLimit + 1, inputs, 1, bits({0}));
    const auto input = makeTestSignal(2, numSamples);

    juce::AudioBuffer<float> expected(1, numSamples);
    expected.copyFrom(0, 0, input, 0, 0, numSamples);
    checkAudio(expected, callBack(callback, input, {0, 1}, 1));
}

} // namespace daw::test
