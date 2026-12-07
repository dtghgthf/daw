// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <compare>
#include <cstdint>
#include <map>
#include <memory>
#include <set>

namespace daw {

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

// Several connections into one input channel are summed.
struct Connection {
    OutputChannel source;
    InputChannel destination;

    friend auto operator<=>(const Connection&, const Connection&) = default;
};

struct GraphNode {
    int numInputs = 0;
    int numOutputs = 0;
    // Empty for the hardware nodes: the render plan copies their audio from and to the device.
    std::shared_ptr<Node> processor;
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
    std::set<Connection> connections;
    // The longest block the render plan prepares buffers for, at least 1.
    int maxBlockSize = 1;
};

} // namespace daw
