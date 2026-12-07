// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/GraphRenderer.h"

#include "engine/SampleOperations.h"

namespace daw {

GraphRenderer::~GraphRenderer() {
    const std::unique_ptr<RenderPlan> pendingPlan(pending.load());
    const std::unique_ptr<RenderPlan> retiredPlan(retired.load());
    const std::unique_ptr<RenderPlan> currentPlan(current);
}

void GraphRenderer::submit(std::unique_ptr<RenderPlan> plan) {
    // Release: the audio thread sees the plan completely built.
    const std::unique_ptr<RenderPlan> neverRendered(
        pending.exchange(plan.release(), std::memory_order_release));
}

void GraphRenderer::collectRetiredPlan() {
    // Acquire: everything the audio thread did with the plan happens before it is deleted.
    const std::unique_ptr<RenderPlan> finished(
        retired.exchange(nullptr, std::memory_order_acquire));
}

void GraphRenderer::process(std::span<const float* const> hardwareInputs,
                            std::span<float* const> hardwareOutputs, int numSamples) noexcept
    [[clang::nonblocking]] {
    if (retired.load(std::memory_order_acquire) == nullptr) {
        if (RenderPlan* const next = pending.exchange(nullptr, std::memory_order_acquire);
            next != nullptr) {
            retired.store(current, std::memory_order_release);
            current = next;
        }
    }

    if (current == nullptr) {
        for (float* const output : hardwareOutputs)
            clearSamples(output, numSamples);
        return;
    }

    current->render(hardwareInputs, hardwareOutputs, numSamples);
}

} // namespace daw
