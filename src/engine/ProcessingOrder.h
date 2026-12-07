// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/GraphModel.h"

#include <optional>
#include <vector>

namespace daw {

// Orders all nodes so that every node comes after the nodes it receives audio from. Nodes that
// don't depend on each other are ordered by id, so the same graph always gives the same order.
// Returns no order if the connections form a cycle.
std::optional<std::vector<NodeId>> processingOrder(const GraphModel& model);

} // namespace daw
