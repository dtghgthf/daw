// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/GraphRenderer.h"

#include "engine/SampleOperations.h"

namespace daw {

GraphRenderer::~GraphRenderer() {
    collectRetiredPlans();
    const std::unique_ptr<RenderPlan> pendingPlan(pending.load());
    const std::unique_ptr<RenderPlan> currentPlan(current);
}

void GraphRenderer::submit(std::unique_ptr<RenderPlan> plan) {
    // Release: the audio thread sees the plan completely built. Acquire: the next collection sees
    // every plan the audio thread retired before its last exchange of `pending`.
    const std::unique_ptr<RenderPlan> neverRendered(
        pending.exchange(plan.release(), std::memory_order_acq_rel));
}

void GraphRenderer::collectRetiredPlans() {
    // Acquire: everything the audio thread did with a plan happens before it is deleted.
    for (std::atomic<RenderPlan*>& slot : retired) {
        const std::unique_ptr<RenderPlan> finished(
            slot.exchange(nullptr, std::memory_order_acquire));
    }
}

void GraphRenderer::process(std::span<const float* const> hardwareInputs,
                            std::span<float* const> hardwareOutputs, int numSamples) noexcept
    [[clang::nonblocking]] {
    for (std::atomic<RenderPlan*>& slot : retired) {
        if (slot.load(std::memory_order_acquire) == nullptr) {
            // Acquire pairs with submit(). Release passes the plans retired in earlier blocks on to
            // the next submit(), so the collection after it can't miss them.
            if (RenderPlan* const next = pending.exchange(nullptr, std::memory_order_acq_rel);
                next != nullptr) {
                slot.store(current, std::memory_order_release);
                current = next;
            }
            break;
        }
    }

    if (current == nullptr) {
        for (float* const output : hardwareOutputs) {
            if (output != nullptr)
                clearSamples(output, numSamples);
        }
        return;
    }

    current->render(hardwareInputs, hardwareOutputs, numSamples);
}

} // namespace daw
