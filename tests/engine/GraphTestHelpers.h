// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/ConnectionLevel.h"
#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "support/AudioComparison.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace daw::test {

// Renders input through the renderer in blocks whose sizes cycle through blockSizes, as an audio
// device would, and returns what arrives at numOutputs hardware outputs. beforeBlock is called
// with the position of every block before it is rendered.
//
// The outputs start as NaN, so a sample the renderer doesn't write never matches an expectation.
inline juce::AudioBuffer<float> renderInBlocks(GraphRenderer& renderer,
                                               const juce::AudioBuffer<float>& input,
                                               int numOutputs, std::span<const int> blockSizes,
                                               const std::function<void(int)>& beforeBlock = {}) {
    const int length = input.getNumSamples();
    juce::AudioBuffer<float> output(numOutputs, length);
    for (int channel = 0; channel < numOutputs; ++channel) {
        juce::FloatVectorOperations::fill(output.getWritePointer(channel),
                                          std::numeric_limits<float>::quiet_NaN(), length);
    }

    std::vector<const float*> inputs(static_cast<std::size_t>(input.getNumChannels()));
    std::vector<float*> outputs(static_cast<std::size_t>(numOutputs));

    int position = 0;
    for (std::size_t block = 0; position < length; ++block) {
        const int numSamples = std::min(blockSizes[block % blockSizes.size()], length - position);
        if (beforeBlock)
            beforeBlock(position);

        for (std::size_t channel = 0; channel < inputs.size(); ++channel)
            inputs[channel] = input.getReadPointer(static_cast<int>(channel), position);
        for (std::size_t channel = 0; channel < outputs.size(); ++channel)
            outputs[channel] = output.getWritePointer(static_cast<int>(channel), position);

        renderer.process(inputs, outputs, numSamples);
        position += numSamples;
    }

    return output;
}

// A connection at level 1 for a model built by hand. With a ramp length of 0 it plays at full
// level from the first sample.
inline ConnectionState fullLevel() {
    auto ramp = std::make_shared<ConnectionLevel>();
    ramp->setTarget(1.0f);
    return {.id = {}, .level = 1.0f, .fadingOut = false, .ramp = std::move(ramp)};
}

inline void requireConnection(Graph& graph, OutputChannel source, InputChannel destination) {
    REQUIRE(graph.connect(source, destination) == GraphResult::ok);
}

// The id of the connection from source to destination, which must exist.
inline ConnectionId requireConnectionId(const Graph& graph, OutputChannel source,
                                        InputChannel destination) {
    const std::optional<ConnectionId> id = graph.connectionId(source, destination);
    REQUIRE(id.has_value());
    return id.value_or(ConnectionId{});
}

inline void checkAudio(const juce::AudioBuffer<float>& expected,
                       const juce::AudioBuffer<float>& actual) {
    const AudioComparison comparison = compareAudio(expected, actual, defaultTolerance);
    INFO(comparison.description);
    CHECK(comparison.matches);
}

} // namespace daw::test
