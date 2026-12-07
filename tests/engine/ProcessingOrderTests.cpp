// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/ProcessingOrder.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

namespace daw {

namespace {

// A model with nodes 1 to numNodes and no connections. Channel counts don't matter for the order.
GraphModel modelWithNodes(int numNodes) {
    GraphModel model;
    for (int id = 1; id <= numNodes; ++id)
        model.nodes[NodeId{static_cast<std::uint64_t>(id)}] = {
            .numInputs = 2, .numOutputs = 2, .processor = nullptr};
    return model;
}

void connect(GraphModel& model, std::uint64_t source, std::uint64_t destination, int channel = 0) {
    model.connections.insert({.source = {.node = NodeId{source}, .channel = channel},
                              .destination = {.node = NodeId{destination}, .channel = channel}});
}

// The node ids in processing order, or none if there is no order.
std::vector<std::uint64_t> orderedIds(const GraphModel& model) {
    std::vector<std::uint64_t> ids;
    if (const auto order = processingOrder(model))
        std::ranges::transform(*order, std::back_inserter(ids), &NodeId::value);
    return ids;
}

} // namespace

TEST_CASE("A chain is ordered from source to destination", "[engine][order]") {
    GraphModel model = modelWithNodes(3);
    connect(model, 3, 1);
    connect(model, 1, 2);

    CHECK(orderedIds(model) == std::vector<std::uint64_t>{3, 1, 2});
}

TEST_CASE("A node fed by two branches comes after both", "[engine][order]") {
    GraphModel model = modelWithNodes(4);
    connect(model, 4, 2);
    connect(model, 4, 3);
    connect(model, 2, 1);
    connect(model, 3, 1);

    CHECK(orderedIds(model) == std::vector<std::uint64_t>{4, 2, 3, 1});
}

TEST_CASE("Independent nodes are ordered by id", "[engine][order]") {
    CHECK(orderedIds(modelWithNodes(3)) == std::vector<std::uint64_t>{1, 2, 3});
}

TEST_CASE("Two connections between the same nodes still give an order", "[engine][order]") {
    GraphModel model = modelWithNodes(2);
    connect(model, 2, 1, 0);
    connect(model, 2, 1, 1);

    CHECK(orderedIds(model) == std::vector<std::uint64_t>{2, 1});
}

TEST_CASE("A cycle has no order", "[engine][order]") {
    GraphModel model = modelWithNodes(3);
    connect(model, 1, 2);
    connect(model, 2, 3);
    connect(model, 3, 1);

    CHECK_FALSE(processingOrder(model).has_value());
}

TEST_CASE("A node connected to itself is a cycle", "[engine][order]") {
    GraphModel model = modelWithNodes(1);
    connect(model, 1, 1);

    CHECK_FALSE(processingOrder(model).has_value());
}

} // namespace daw
