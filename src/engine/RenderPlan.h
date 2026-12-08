// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/GraphModel.h"

#include <memory>
#include <span>
#include <vector>

namespace daw {

class ConnectionLevel;
class Node;

// The graph prepared for the audio thread: the nodes in processing order and, for every channel,
// the buffer it reads or writes. A plan is built and destroyed on the control thread and doesn't
// change while the audio thread renders it.
//
// Every output channel has a buffer of its own. An input channel with connections gets a buffer of
// its own that holds the sum of its sources, each scaled by the level of its connection; one
// without a connection reads silence. Connections to hardware channels the device doesn't have are
// left out.
class RenderPlan {
public:
    // order comes from processingOrder(model).
    RenderPlan(const GraphModel& model, std::span<const NodeId> order);

    // Runs on the audio thread. Blocks longer than the model's maxBlockSize are rendered in parts.
    // If the device has more channels than the hardware nodes, the extra inputs are ignored and the
    // extra outputs are cleared; if it has fewer, the missing inputs are silent. A null input is
    // silent, and a null output is skipped.
    void render(std::span<const float* const> hardwareInputs,
                std::span<float* const> hardwareOutputs, int numSamples) noexcept
        [[clang::nonblocking]];

private:
    struct Source {
        const float* buffer = nullptr;
        ConnectionLevel* level = nullptr;
    };

    // A connected input channel: the sum of the scaled sources goes into destination.
    struct Sum {
        float* destination = nullptr;
        std::vector<Source> sources;
    };

    struct Step {
        Node* node = nullptr;
        // Computed before the node runs.
        std::vector<Sum> sums;
        std::vector<const float*> inputs;
        std::vector<float*> outputs;
    };

    void computeSums(const std::vector<Sum>& sums, int numSamples) const noexcept
        [[clang::nonblocking]];

    void renderPart(std::span<const float* const> hardwareInputs,
                    std::span<float* const> hardwareOutputs, int offset, int numSamples) noexcept
        [[clang::nonblocking]];

    int maxBlockSize;
    int rampLength;
    // All buffers of the plan, one after the other, maxBlockSize samples each.
    std::vector<float> memory;
    // The output buffers of the hardware input node.
    std::vector<float*> hardwareInputBuffers;
    std::vector<Step> steps;
    // What the hardware output node receives, computed after the last step.
    std::vector<Sum> hardwareOutputSums;
    std::vector<const float*> hardwareOutputSources;
    // Keeps the nodes alive while the plan exists, also after they were removed from the graph.
    std::vector<std::shared_ptr<Node>> nodes;
    // Keeps the levels alive in the same way.
    std::vector<std::shared_ptr<ConnectionLevel>> levels;
};

} // namespace daw
