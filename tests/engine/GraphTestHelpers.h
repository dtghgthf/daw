// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/Graph.h"
#include "engine/GraphRenderer.h"
#include "engine/LevelRamp.h"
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
    auto ramp = std::make_shared<LevelRamp>();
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

// A change of a level's target at a sample position.
struct LevelChange {
    int position = 0;
    float target = 0.0f;
};

// A level at every sample, as LevelRamp ramps it: in a straight line over
// rampLength samples from wherever it is, starting at 0.
inline std::vector<float> levelCurve(const std::vector<LevelChange>& changes, int rampLength,
                                     int numSamples) {
    std::vector<float> curve(static_cast<std::size_t>(numSamples));
    float current = 0.0f;
    float start = 0.0f;
    float target = 0.0f;
    float step = 0.0f;
    int done = rampLength;
    std::size_t next = 0;
    for (int sample = 0; sample < numSamples; ++sample) {
        if (next < changes.size() && changes[next].position == sample) {
            start = current;
            target = changes[next++].target;
            step = (target - start) / static_cast<float>(rampLength);
            done = 0;
        }
        if (done < rampLength) {
            ++done;
            current = done == rampLength ? target : start + (step * static_cast<float>(done));
        }
        curve[static_cast<std::size_t>(sample)] = current;
    }
    return curve;
}

// Adds input channel `from`, scaled by curve, to channel `to` of expected.
inline void addWithCurve(juce::AudioBuffer<float>& expected, int to,
                         const juce::AudioBuffer<float>& input, int from,
                         const std::vector<float>& curve) {
    for (int sample = 0; sample < expected.getNumSamples(); ++sample) {
        expected.addSample(to, sample,
                           curve[static_cast<std::size_t>(sample)] * input.getSample(from, sample));
    }
}

inline void checkAudio(const juce::AudioBuffer<float>& expected,
                       const juce::AudioBuffer<float>& actual) {
    const AudioComparison comparison = compareAudio(expected, actual, defaultTolerance);
    INFO(comparison.description);
    CHECK(comparison.matches);
}

} // namespace daw::test
