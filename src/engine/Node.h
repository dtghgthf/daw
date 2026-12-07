// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <algorithm>
#include <span>

namespace daw {

// A node of the audio graph that processes audio, such as a track, a plugin or a bus.
class Node {
public:
    // Negative channel counts are raised to 0.
    Node(int inputChannels, int outputChannels)
        : numInputs(std::max(0, inputChannels)), numOutputs(std::max(0, outputChannels)) {}
    virtual ~Node() = default;

    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;
    Node(Node&&) = delete;
    Node& operator=(Node&&) = delete;

    [[nodiscard]] int numInputChannels() const { return numInputs; }
    [[nodiscard]] int numOutputChannels() const { return numOutputs; }

    // Runs on the audio thread. inputs and outputs hold one pointer per channel, each to
    // numSamples samples. An input never shares memory with an output. Every output channel has to
    // be written completely.
    virtual void process(std::span<const float* const> inputs, std::span<float* const> outputs,
                         int numSamples) noexcept [[clang::nonblocking]] = 0;

private:
    int numInputs;
    int numOutputs;
};

} // namespace daw
