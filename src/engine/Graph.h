// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/GraphModel.h"

#include <cstdint>
#include <memory>

namespace daw {

class GraphRenderer;
class Node;

// The graph keeps channel counts between 0 and channelLimit and maxBlockSize between 1 and
// blockSizeLimit (EngineLimits.h).
struct GraphSettings {
    int hardwareInputs = 0;
    int hardwareOutputs = 0;
    // The longest block the render plans prepare buffers for.
    int maxBlockSize = 1;
};

enum class GraphResult {
    ok,
    unknownNode,
    channelOutOfRange,
    alreadyConnected,
    notConnected,
    hardwareNodeCannotBeRemoved,
    cycle,
};

// The audio graph as the control thread edits it. Edits are collected and take effect together
// with commit(), in the same audio block. All methods run on the same control thread.
//
// The graph always contains a hardware input node, whose output channels are the device inputs,
// and a hardware output node, whose input channels are the device outputs.
class Graph {
public:
    // graphRenderer receives the render plans and must outlive the graph.
    Graph(const GraphSettings& settings, GraphRenderer& graphRenderer);

    // A copy would share the nodes and the renderer with the original.
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;
    Graph(Graph&&) = delete;
    Graph& operator=(Graph&&) = delete;
    ~Graph() = default;

    [[nodiscard]] NodeId hardwareInputNode() const;
    [[nodiscard]] NodeId hardwareOutputNode() const;

    // Changes the channel counts of the hardware nodes and the maximum block size, for example
    // after a change of audio device. Connections to hardware channels that no longer exist stay
    // and are silent until the channel exists again.
    void changeSettings(const GraphSettings& settings);

    // node must not be empty. Its id is valid once commit() succeeds.
    NodeId addNode(std::unique_ptr<Node> node);

    // Removes the node together with all of its connections.
    [[nodiscard]] GraphResult removeNode(NodeId node);

    [[nodiscard]] GraphResult connect(OutputChannel source, InputChannel destination);
    // Whether the edits so far connect source to destination.
    [[nodiscard]] bool isConnected(OutputChannel source, InputChannel destination) const;
    [[nodiscard]] GraphResult disconnect(OutputChannel source, InputChannel destination);

    // Checks the edits since the last commit and hands the result to the audio thread. If the
    // edits form a cycle, they are discarded and the audio thread keeps the last valid graph.
    [[nodiscard]] GraphResult commit();

private:
    [[nodiscard]] GraphResult checkChannels(OutputChannel source, InputChannel destination) const;

    GraphRenderer* renderer;
    std::uint64_t nextId = 1;
    GraphModel committed;
    GraphModel edited;
};

} // namespace daw
