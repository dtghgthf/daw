// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/GraphModel.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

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
    // The length of every level ramp in samples, between 0 (no ramp) and rampLengthLimit.
    int rampLength = 0;
};

enum class GraphResult {
    ok,
    unknownNode,
    channelOutOfRange,
    alreadyConnected,
    notConnected,
    unknownConnection,
    hardwareNodeCannotBeRemoved,
    cycle,
};

// The audio graph as the control thread edits it. Edits are collected and take effect together
// with commit(), in the same audio block. All methods run on the same control thread.
//
// The graph always contains a hardware input node, whose output channels are the device inputs,
// and a hardware output node, whose input channels are the device outputs.
//
// Every connection has a level, which ramps to every new value over rampLength samples. A new
// connection fades in from 0. A disconnected connection fades out first and stays in the render
// plan until it is silent; removeFadedOut() then removes it. A removed node fades out the same
// way, through its connections.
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
    // The number of hardware inputs as the edits so far set it, so that a caller can check its
    // connections before it makes the first.
    [[nodiscard]] int hardwareInputs() const;

    // Changes the channel counts of the hardware nodes and the maximum block size, for example
    // after a change of audio device. Connections to hardware channels that no longer exist stay
    // and are silent until the channel exists again.
    void changeSettings(const GraphSettings& settings);

    // node must not be empty. A node belongs to one graph and is added once: the render plan would
    // otherwise process it twice per block. Its id is valid once commit() succeeds.
    NodeId addNode(std::shared_ptr<Node> node);

    // Removes the node together with all of its connections. The connections fade out first, and
    // the node keeps processing until removeFadedOut() finds them silent. Its id is unknown to
    // all edits at once.
    [[nodiscard]] GraphResult removeNode(NodeId node);

    // The new connection has level 1 (0 dB). Connecting a connection that is still fading out
    // fades it back in with its id and level.
    [[nodiscard]] GraphResult connect(OutputChannel source, InputChannel destination);
    // Whether the edits so far connect source to destination. A connection that fades out isn't.
    [[nodiscard]] bool isConnected(OutputChannel source, InputChannel destination) const;
    // The id of the connection, if the edits so far connect source to destination.
    [[nodiscard]] std::optional<ConnectionId> connectionId(OutputChannel source,
                                                           InputChannel destination) const;
    [[nodiscard]] GraphResult disconnect(OutputChannel source, InputChannel destination);
    // Whether audio from source reaches destination through the edits so far, so that connecting
    // destination to source would form a cycle. A node reaches itself. Connections that fade out
    // count until they are removed, as they do for the cycle check of commit().
    [[nodiscard]] bool feeds(NodeId source, NodeId destination) const;

    // Sets the level of a connection as a linear factor. Values outside 0 to levelLimit
    // are moved to the nearest limit, and NaN becomes 0. Unlike the other edits, a level takes
    // effect at once, without commit(), and stays when a commit fails.
    [[nodiscard]] GraphResult setLevel(ConnectionId connection, float level);
    // The level set for the connection, or nothing if no connection has this id.
    [[nodiscard]] std::optional<float> level(ConnectionId connection) const;

    // Checks the edits since the last commit and hands the result to the audio thread. If the
    // edits form a cycle, they are discarded and the audio thread keeps the last valid graph.
    [[nodiscard]] GraphResult commit();

    // Removes the connections that have faded out, together with those whose hardware channel
    // doesn't exist, then the removed nodes that have no connection left, and hands the result to
    // the audio thread. Call it regularly, for example with the collection of retired plans.
    // Uncommitted edits stay uncommitted.
    void removeFadedOut();

private:
    [[nodiscard]] GraphResult checkChannels(OutputChannel source, InputChannel destination) const;
    // The connection with this id in the edited model, or nullptr.
    [[nodiscard]] ConnectionState* findConnection(ConnectionId connection);
    void submitPlan(const GraphModel& model, const std::vector<NodeId>& order);

    GraphRenderer* renderer;
    std::uint64_t nextId = 1;
    std::uint64_t nextConnectionId = 1;
    GraphModel committed;
    GraphModel edited;
};

} // namespace daw
