// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/Graph.h"

#include "engine/EngineLimits.h"
#include "engine/GraphRenderer.h"
#include "engine/Node.h"
#include "engine/ProcessingOrder.h"
#include "engine/RenderPlan.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace daw {

Graph::Graph(const GraphSettings& settings, GraphRenderer& graphRenderer)
    : renderer(&graphRenderer) {
    edited.hardwareInput = NodeId{nextId++};
    edited.hardwareOutput = NodeId{nextId++};
    edited.nodes[edited.hardwareInput] = {.numInputs = 0, .numOutputs = 0, .processor = nullptr};
    edited.nodes[edited.hardwareOutput] = {.numInputs = 0, .numOutputs = 0, .processor = nullptr};
    changeSettings(settings);
    committed = edited;
}

NodeId Graph::hardwareInputNode() const { return committed.hardwareInput; }

NodeId Graph::hardwareOutputNode() const { return committed.hardwareOutput; }

void Graph::changeSettings(const GraphSettings& settings) {
    edited.nodes.at(edited.hardwareInput).numOutputs =
        std::clamp(settings.hardwareInputs, 0, channelLimit);
    edited.nodes.at(edited.hardwareOutput).numInputs =
        std::clamp(settings.hardwareOutputs, 0, channelLimit);
    edited.maxBlockSize = std::clamp(settings.maxBlockSize, 1, blockSizeLimit);
}

NodeId Graph::addNode(std::unique_ptr<Node> node) {
    const NodeId id{nextId++};
    edited.nodes[id] = {.numInputs = node->numInputChannels(),
                        .numOutputs = node->numOutputChannels(),
                        .processor = std::move(node)};
    return id;
}

GraphResult Graph::removeNode(NodeId node) {
    if (node == edited.hardwareInput || node == edited.hardwareOutput)
        return GraphResult::hardwareNodeCannotBeRemoved;

    if (edited.nodes.erase(node) == 0)
        return GraphResult::unknownNode;

    std::erase_if(edited.connections, [node](const Connection& connection) {
        return connection.source.node == node || connection.destination.node == node;
    });
    return GraphResult::ok;
}

GraphResult Graph::connect(OutputChannel source, InputChannel destination) {
    if (const GraphResult result = checkChannels(source, destination); result != GraphResult::ok)
        return result;

    if (!edited.connections.insert({.source = source, .destination = destination}).second)
        return GraphResult::alreadyConnected;

    return GraphResult::ok;
}

bool Graph::isConnected(OutputChannel source, InputChannel destination) const {
    return edited.connections.contains({.source = source, .destination = destination});
}

GraphResult Graph::disconnect(OutputChannel source, InputChannel destination) {
    const Connection connection{.source = source, .destination = destination};
    if (edited.connections.erase(connection) == 0)
        return GraphResult::notConnected;

    return GraphResult::ok;
}

GraphResult Graph::commit() {
    const std::optional<std::vector<NodeId>> order = processingOrder(edited);
    if (!order) {
        edited = committed;
        return GraphResult::cycle;
    }

    // Collecting after submit() lets the new plan go live in the next block (see GraphRenderer).
    renderer->submit(std::make_unique<RenderPlan>(edited, *order));
    renderer->collectRetiredPlans();
    committed = edited;
    return GraphResult::ok;
}

GraphResult Graph::checkChannels(OutputChannel source, InputChannel destination) const {
    const auto sourceNode = edited.nodes.find(source.node);
    const auto destinationNode = edited.nodes.find(destination.node);
    if (sourceNode == edited.nodes.end() || destinationNode == edited.nodes.end())
        return GraphResult::unknownNode;

    const bool sourceExists = source.channel >= 0 && source.channel < sourceNode->second.numOutputs;
    const bool destinationExists =
        destination.channel >= 0 && destination.channel < destinationNode->second.numInputs;

    return sourceExists && destinationExists ? GraphResult::ok : GraphResult::channelOutOfRange;
}

} // namespace daw
