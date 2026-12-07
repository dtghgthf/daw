// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/RenderPlan.h"

#include "engine/Node.h"
#include "engine/SampleOperations.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>

namespace daw {

namespace {

// Only hardware channels can be missing: the channel counts of other nodes never change.
bool channelsExist(const GraphModel& model, const Connection& connection) {
    return connection.source.channel < model.nodes.at(connection.source.node).numOutputs &&
           connection.destination.channel < model.nodes.at(connection.destination.node).numInputs;
}

// The sources of every connected input channel, in the order of GraphModel::connections.
std::map<InputChannel, std::vector<OutputChannel>> sourcesByInput(const GraphModel& model) {
    std::map<InputChannel, std::vector<OutputChannel>> sources;
    for (const Connection& connection : model.connections) {
        if (channelsExist(model, connection))
            sources[connection.destination].push_back(connection.source);
    }
    return sources;
}

// One for silence, one per output channel and one per input channel with several sources.
std::size_t countBuffers(const GraphModel& model,
                         const std::map<InputChannel, std::vector<OutputChannel>>& sourcesOf) {
    std::size_t count = 1;
    for (const auto& [id, node] : model.nodes)
        count += static_cast<std::size_t>(node.numOutputs);
    for (const auto& [input, sources] : sourcesOf) {
        if (sources.size() > 1)
            ++count;
    }
    return count;
}

} // namespace

RenderPlan::RenderPlan(const GraphModel& model, std::span<const NodeId> order)
    : maxBlockSize(model.maxBlockSize) {
    const auto sourcesOf = sourcesByInput(model);
    memory.assign(countBuffers(model, sourcesOf) * static_cast<std::size_t>(maxBlockSize), 0.0f);

    float* unusedMemory = memory.data();
    const auto newBuffer = [&unusedMemory, this] {
        float* buffer = unusedMemory;
        unusedMemory += maxBlockSize;
        return buffer;
    };

    const float* const silence = newBuffer();

    std::map<OutputChannel, float*> outputBuffers;
    for (const auto& [id, node] : model.nodes) {
        for (int channel = 0; channel < node.numOutputs; ++channel)
            outputBuffers[{.node = id, .channel = channel}] = newBuffer();
    }

    // The buffer an input channel reads. A channel with several sources adds its Sum to sums.
    const auto inputBuffer = [&](InputChannel input, std::vector<Sum>& sums) -> const float* {
        const auto found = sourcesOf.find(input);
        if (found == sourcesOf.end())
            return silence;

        if (found->second.size() == 1)
            return outputBuffers.at(found->second.front());

        Sum sum{.destination = newBuffer(), .sources = {}};
        for (const OutputChannel& source : found->second)
            sum.sources.push_back(outputBuffers.at(source));
        sums.push_back(std::move(sum));
        return sums.back().destination;
    };

    for (int channel = 0; channel < model.nodes.at(model.hardwareInput).numOutputs; ++channel) {
        hardwareInputBuffers.push_back(
            outputBuffers.at({.node = model.hardwareInput, .channel = channel}));
    }

    for (const NodeId id : order) {
        const GraphNode& node = model.nodes.at(id);
        if (node.processor == nullptr)
            continue; // a hardware node, handled before and after the steps

        Step step{.node = node.processor.get(), .sums = {}, .inputs = {}, .outputs = {}};
        for (int channel = 0; channel < node.numInputs; ++channel)
            step.inputs.push_back(inputBuffer({.node = id, .channel = channel}, step.sums));
        for (int channel = 0; channel < node.numOutputs; ++channel)
            step.outputs.push_back(outputBuffers.at({.node = id, .channel = channel}));

        steps.push_back(std::move(step));
        nodes.push_back(node.processor);
    }

    for (int channel = 0; channel < model.nodes.at(model.hardwareOutput).numInputs; ++channel) {
        hardwareOutputSources.push_back(
            inputBuffer({.node = model.hardwareOutput, .channel = channel}, hardwareOutputSums));
    }
}

void RenderPlan::render(std::span<const float* const> hardwareInputs,
                        std::span<float* const> hardwareOutputs, int numSamples) noexcept
    [[clang::nonblocking]] {
    for (int offset = 0; offset < numSamples; offset += maxBlockSize) {
        renderPart(hardwareInputs, hardwareOutputs, offset,
                   std::min(maxBlockSize, numSamples - offset));
    }
}

void RenderPlan::computeSums(const std::vector<Sum>& sums, int numSamples) noexcept
    [[clang::nonblocking]] {
    for (const Sum& sum : sums) {
        copySamples(sum.destination, sum.sources.front(), numSamples);
        for (const float* source : std::span(sum.sources).subspan(1))
            addSamples(sum.destination, source, numSamples);
    }
}

void RenderPlan::renderPart(std::span<const float* const> hardwareInputs,
                            std::span<float* const> hardwareOutputs, int offset,
                            int numSamples) noexcept [[clang::nonblocking]] {
    for (std::size_t channel = 0; channel < hardwareInputBuffers.size(); ++channel) {
        float* const destination = hardwareInputBuffers[channel];
        if (channel < hardwareInputs.size() && hardwareInputs[channel] != nullptr)
            copySamples(destination, hardwareInputs[channel] + offset, numSamples);
        else
            clearSamples(destination, numSamples);
    }

    for (const Step& step : steps) {
        computeSums(step.sums, numSamples);
        step.node->process(step.inputs, step.outputs, numSamples);
    }

    computeSums(hardwareOutputSums, numSamples);

    for (std::size_t channel = 0; channel < hardwareOutputs.size(); ++channel) {
        if (hardwareOutputs[channel] == nullptr)
            continue;

        float* const destination = hardwareOutputs[channel] + offset;
        if (channel < hardwareOutputSources.size())
            copySamples(destination, hardwareOutputSources[channel], numSamples);
        else
            clearSamples(destination, numSamples);
    }
}

} // namespace daw
