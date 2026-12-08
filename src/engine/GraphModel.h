// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <compare>
#include <cstdint>
#include <map>
#include <memory>

namespace daw {

class ConnectionLevel;
class Node;

// Identifies a node within a project. Ids are never reused, so that automation and saved projects
// can refer to a node across sessions.
struct NodeId {
    std::uint64_t value = 0;

    friend auto operator<=>(const NodeId&, const NodeId&) = default;
};

struct OutputChannel {
    NodeId node;
    int channel = 0;

    friend auto operator<=>(const OutputChannel&, const OutputChannel&) = default;
};

struct InputChannel {
    NodeId node;
    int channel = 0;

    friend auto operator<=>(const InputChannel&, const InputChannel&) = default;
};

// Identifies a connection within a project, so that automation and saved projects can refer to its
// level across sessions. Ids are never reused.
struct ConnectionId {
    std::uint64_t value = 0;

    friend auto operator<=>(const ConnectionId&, const ConnectionId&) = default;
};

// Several connections into one input channel are summed.
struct Connection {
    OutputChannel source;
    InputChannel destination;

    friend auto operator<=>(const Connection&, const Connection&) = default;
};

struct ConnectionState {
    ConnectionId id;
    // The level the user set, as a linear factor between 0 and connectionLevelLimit.
    float level = 1.0f;
    // Disconnected and fading out. The graph removes the connection once it is silent.
    bool fadingOut = false;
    // Shared with the render plans. Its target is level, or 0 while the connection fades out.
    std::shared_ptr<ConnectionLevel> ramp;
};

struct GraphNode {
    int numInputs = 0;
    int numOutputs = 0;
    // Empty for the hardware nodes: the render plan copies their audio from and to the device.
    std::shared_ptr<Node> processor;
    // Removed, and kept until its connections have faded out. No new connection can reach it.
    bool removed = false;
};

// The graph as plain data. Connections only refer to nodes that exist, and to channels that exist
// except on the hardware nodes: a connection to a hardware channel the device doesn't have stays
// in the model and is silent until the channel exists again.
struct GraphModel {
    // Its output channels are the hardware inputs.
    NodeId hardwareInput;
    // Its input channels are the hardware outputs.
    NodeId hardwareOutput;
    std::map<NodeId, GraphNode> nodes;
    // Ordered by source first, so that the sources of an input channel are always summed in the
    // same order, however the connections were made.
    std::map<Connection, ConnectionState> connections;
    // The longest block the render plan prepares buffers for, at least 1.
    int maxBlockSize = 1;
    // The length of every level ramp in samples, between 0 (no ramp) and rampLengthLimit.
    int rampLength = 0;
};

// Whether both channels of the connection exist. Only hardware channels can be missing: the
// channel counts of other nodes never change.
inline bool channelsExist(const GraphModel& model, const Connection& connection) {
    return connection.source.channel < model.nodes.at(connection.source.node).numOutputs &&
           connection.destination.channel < model.nodes.at(connection.destination.node).numInputs;
}

} // namespace daw
