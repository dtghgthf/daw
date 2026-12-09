// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/Graph.h"

#include "engine/EngineLimits.h"
#include "engine/GraphRenderer.h"
#include "engine/LevelRamp.h"
#include "engine/Node.h"
#include "engine/ProcessingOrder.h"
#include "engine/RenderPlan.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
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

int Graph::hardwareInputs() const { return edited.nodes.at(edited.hardwareInput).numOutputs; }

void Graph::changeSettings(const GraphSettings& settings) {
    edited.nodes.at(edited.hardwareInput).numOutputs =
        std::clamp(settings.hardwareInputs, 0, channelLimit);
    edited.nodes.at(edited.hardwareOutput).numInputs =
        std::clamp(settings.hardwareOutputs, 0, channelLimit);
    edited.maxBlockSize = std::clamp(settings.maxBlockSize, 1, blockSizeLimit);
    edited.rampLength = std::clamp(settings.rampLength, 0, rampLengthLimit);
}

NodeId Graph::addNode(std::shared_ptr<Node> node) {
    const NodeId id{nextId++};
    edited.nodes[id] = {.numInputs = node->numInputChannels(),
                        .numOutputs = node->numOutputChannels(),
                        .processor = std::move(node)};
    return id;
}

GraphResult Graph::removeNode(NodeId node) {
    if (node == edited.hardwareInput || node == edited.hardwareOutput)
        return GraphResult::hardwareNodeCannotBeRemoved;

    const auto found = edited.nodes.find(node);
    if (found == edited.nodes.end() || found->second.removed)
        return GraphResult::unknownNode;

    // A connection that already fades out can still be heard until it is silent.
    bool connected = false;
    for (auto& [connection, state] : edited.connections) {
        if (connection.source.node == node || connection.destination.node == node) {
            connected = true;
            state.fadingOut = true;
        }
    }
    if (connected)
        found->second.removed = true;
    else
        edited.nodes.erase(found);
    return GraphResult::ok;
}

GraphResult Graph::connect(OutputChannel source, InputChannel destination) {
    if (const GraphResult result = checkChannels(source, destination); result != GraphResult::ok)
        return result;

    const Connection connection{.source = source, .destination = destination};
    if (const auto found = edited.connections.find(connection); found != edited.connections.end()) {
        if (!found->second.fadingOut)
            return GraphResult::alreadyConnected;

        found->second.fadingOut = false;
        return GraphResult::ok;
    }

    edited.connections[connection] = {.id = ConnectionId{nextConnectionId++},
                                      .level = 1.0f,
                                      .fadingOut = false,
                                      .ramp = std::make_shared<LevelRamp>()};
    return GraphResult::ok;
}

bool Graph::isConnected(OutputChannel source, InputChannel destination) const {
    return connectionId(source, destination).has_value();
}

std::optional<ConnectionId> Graph::connectionId(OutputChannel source,
                                                InputChannel destination) const {
    const auto found = edited.connections.find({.source = source, .destination = destination});
    if (found == edited.connections.end() || found->second.fadingOut)
        return std::nullopt;

    return found->second.id;
}

GraphResult Graph::disconnect(OutputChannel source, InputChannel destination) {
    const auto found = edited.connections.find({.source = source, .destination = destination});
    if (found == edited.connections.end() || found->second.fadingOut)
        return GraphResult::notConnected;

    found->second.fadingOut = true;
    return GraphResult::ok;
}

bool Graph::feeds(NodeId source, NodeId destination) const {
    std::set<NodeId> reached{source};
    std::vector<NodeId> unvisited{source};
    while (!unvisited.empty()) {
        const NodeId node = unvisited.back();
        unvisited.pop_back();
        if (node == destination)
            return true;
        // The connections are ordered by source, so those of one node are next to each other.
        for (auto it = edited.connections.lower_bound(
                 {.source = {.node = node, .channel = 0}, .destination = {}});
             it != edited.connections.end() && it->first.source.node == node; ++it) {
            if (reached.insert(it->first.destination.node).second)
                unvisited.push_back(it->first.destination.node);
        }
    }
    return false;
}

GraphResult Graph::setLevel(ConnectionId connection, float level) {
    ConnectionState* const state = findConnection(connection);
    if (state == nullptr)
        return GraphResult::unknownConnection;

    const float limited = std::isnan(level) ? 0.0f : std::clamp(level, 0.0f, levelLimit);
    state->level = limited;

    // A connection that isn't committed yet, or fades out, gets its target with the next commit.
    for (auto& [committedConnection, committedState] : committed.connections) {
        if (committedState.id == connection) {
            committedState.level = limited;
            if (!committedState.fadingOut)
                committedState.ramp->setTarget(limited);
            break;
        }
    }
    return GraphResult::ok;
}

std::optional<float> Graph::level(ConnectionId connection) const {
    for (const auto& [edge, state] : edited.connections) {
        if (state.id == connection)
            return state.level;
    }
    return std::nullopt;
}

GraphResult Graph::commit() {
    const std::optional<std::vector<NodeId>> order = processingOrder(edited);
    if (!order) {
        edited = committed;
        return GraphResult::cycle;
    }

    // Only new connections and those that start or stop fading out get a new target. setLevel()
    // has already set it for the others.
    for (const auto& [connection, state] : edited.connections) {
        const auto before = committed.connections.find(connection);
        if (before == committed.connections.end() || before->second.fadingOut != state.fadingOut)
            state.ramp->setTarget(state.fadingOut ? 0.0f : state.level);
    }

    submitPlan(edited, *order);
    committed = edited;
    return GraphResult::ok;
}

void Graph::removeFadedOut() {
    const auto silent = [this](const auto& entry) {
        const auto& [connection, state] = entry;
        return state.fadingOut &&
               (state.ramp->hasReachedTarget() || !channelsExist(committed, connection));
    };

    std::vector<Connection> removed;
    for (const auto& entry : committed.connections) {
        if (silent(entry))
            removed.push_back(entry.first);
    }

    for (const Connection& connection : removed) {
        committed.connections.erase(connection);
        // A connection connected again since is kept and fades in from silence with the next
        // commit.
        if (const auto found = edited.connections.find(connection);
            found != edited.connections.end() && found->second.fadingOut) {
            edited.connections.erase(found);
        }
    }

    const auto hasConnection = [](const GraphModel& model, NodeId node) {
        return std::ranges::any_of(model.connections, [node](const auto& entry) {
            const Connection& connection = entry.first;
            return connection.source.node == node || connection.destination.node == node;
        });
    };
    std::vector<NodeId> removedNodes;
    for (const auto& [id, node] : committed.nodes) {
        if (node.removed && !hasConnection(committed, id))
            removedNodes.push_back(id);
    }
    for (const NodeId id : removedNodes) {
        committed.nodes.erase(id);
        // The edits can't connect a removed node, so it has no connection there either.
        edited.nodes.erase(id);
    }

    if (removed.empty() && removedNodes.empty())
        return;

    // Removing connections can't form a cycle, so there is always an order.
    if (const std::optional<std::vector<NodeId>> order = processingOrder(committed))
        submitPlan(committed, *order);
}

void Graph::submitPlan(const GraphModel& model, const std::vector<NodeId>& order) {
    // Collecting after submit() lets the new plan go live in the next block (see GraphRenderer).
    renderer->submit(std::make_unique<RenderPlan>(model, order));
    renderer->collectRetiredPlans();
}

ConnectionState* Graph::findConnection(ConnectionId connection) {
    for (auto& [edge, state] : edited.connections) {
        if (state.id == connection)
            return &state;
    }
    return nullptr;
}

GraphResult Graph::checkChannels(OutputChannel source, InputChannel destination) const {
    const auto sourceNode = edited.nodes.find(source.node);
    const auto destinationNode = edited.nodes.find(destination.node);
    if (sourceNode == edited.nodes.end() || destinationNode == edited.nodes.end() ||
        sourceNode->second.removed || destinationNode->second.removed) {
        return GraphResult::unknownNode;
    }

    const bool sourceExists = source.channel >= 0 && source.channel < sourceNode->second.numOutputs;
    const bool destinationExists =
        destination.channel >= 0 && destination.channel < destinationNode->second.numInputs;

    return sourceExists && destinationExists ? GraphResult::ok : GraphResult::channelOutOfRange;
}

} // namespace daw
