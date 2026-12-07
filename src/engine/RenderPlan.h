// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/GraphModel.h"

#include <memory>
#include <span>
#include <vector>

namespace daw {

class Node;

// The graph prepared for the audio thread: the nodes in processing order and, for every channel,
// the buffer it reads or writes. A plan is built and destroyed on the control thread and doesn't
// change while the audio thread renders it.
//
// Every output channel has a buffer of its own. An input channel with one connection reads the
// source's buffer directly; one with several connections gets a buffer of its own that holds their
// sum; one without a connection reads silence. Connections to hardware channels the device doesn't
// have are left out.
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
    // An input channel with several connections: the sum of the sources goes into destination.
    struct Sum {
        float* destination = nullptr;
        std::vector<const float*> sources;
    };

    struct Step {
        Node* node = nullptr;
        // Computed before the node runs.
        std::vector<Sum> sums;
        std::vector<const float*> inputs;
        std::vector<float*> outputs;
    };

    static void computeSums(const std::vector<Sum>& sums, int numSamples) noexcept
        [[clang::nonblocking]];

    void renderPart(std::span<const float* const> hardwareInputs,
                    std::span<float* const> hardwareOutputs, int offset, int numSamples) noexcept
        [[clang::nonblocking]];

    int maxBlockSize;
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
};

} // namespace daw
