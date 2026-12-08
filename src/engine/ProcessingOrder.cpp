// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/ProcessingOrder.h"

#include <map>
#include <set>

namespace daw {

// Kahn's algorithm: a node becomes ready once every connection into it comes from a node that is
// already ordered. Nodes left over at the end feed each other in a cycle.
std::optional<std::vector<NodeId>> processingOrder(const GraphModel& model) {
    std::map<NodeId, int> unorderedSources;
    std::map<NodeId, std::vector<NodeId>> destinations;

    for (const auto& [id, node] : model.nodes)
        unorderedSources[id] = 0;

    for (const auto& [connection, state] : model.connections) {
        ++unorderedSources[connection.destination.node];
        destinations[connection.source.node].push_back(connection.destination.node);
    }

    std::set<NodeId> ready;
    for (const auto& [id, count] : unorderedSources) {
        if (count == 0)
            ready.insert(id);
    }

    std::vector<NodeId> order;
    order.reserve(model.nodes.size());

    while (!ready.empty()) {
        const NodeId next = ready.extract(ready.begin()).value();
        order.push_back(next);

        for (const NodeId destination : destinations[next]) {
            if (--unorderedSources[destination] == 0)
                ready.insert(destination);
        }
    }

    if (order.size() != model.nodes.size())
        return std::nullopt;

    return order;
}

} // namespace daw
