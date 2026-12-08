// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/Node.h"
#include "engine/SampleOperations.h"

#include <cstddef>
#include <span>

namespace daw::test {

// Multiplies every channel by a fixed factor.
class GainNode final : public Node {
public:
    GainNode(int numChannels, float gainFactor)
        : Node(numChannels, numChannels), gain(gainFactor) {}

    void process(std::span<const float* const> inputs, std::span<float* const> outputs,
                 int numSamples, int /*rampLength*/) noexcept [[clang::nonblocking]] override {
        for (std::size_t channel = 0; channel < outputs.size(); ++channel) {
            for (int i = 0; i < numSamples; ++i)
                outputs[channel][i] = gain * inputs[channel][i];
        }
    }

private:
    float gain;
};

// Passes one channel through and counts its destruction, so that tests can see when the graph and
// its render plans let go of a node. The counter is a plain int on purpose: if a node were ever
// destroyed on the audio thread, ThreadSanitizer would report the access.
class CountedNode final : public Node {
public:
    explicit CountedNode(int& destructionCounter) : Node(1, 1), destructions(&destructionCounter) {}
    ~CountedNode() override { ++*destructions; }

    CountedNode(const CountedNode&) = delete;
    CountedNode& operator=(const CountedNode&) = delete;
    CountedNode(CountedNode&&) = delete;
    CountedNode& operator=(CountedNode&&) = delete;

    void process(std::span<const float* const> inputs, std::span<float* const> outputs,
                 int numSamples, int /*rampLength*/) noexcept [[clang::nonblocking]] override {
        copySamples(outputs.front(), inputs.front(), numSamples);
    }

private:
    int* destructions;
};

// Passes one channel through and counts its process() calls, so that tests can see whether the
// render plan processes it.
class ProcessCountingNode final : public Node {
public:
    explicit ProcessCountingNode(int& processCounter) : Node(1, 1), calls(&processCounter) {}

    void process(std::span<const float* const> inputs, std::span<float* const> outputs,
                 int numSamples, int /*rampLength*/) noexcept [[clang::nonblocking]] override {
        ++*calls;
        copySamples(outputs.front(), inputs.front(), numSamples);
    }

private:
    int* calls;
};

} // namespace daw::test
