// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/RenderPlan.h"

#include <array>
#include <atomic>
#include <memory>
#include <span>

namespace daw {

// Hands render plans from the control thread to the audio thread and renders them there.
//
// The control thread puts a new plan into `pending`. At the start of a block the audio thread takes
// it, makes it the current plan and puts the previous plan into a free `retired` slot, where the
// control thread picks it up and deletes it. The audio thread switches only while a slot is free,
// so no plan is overwritten. Neither thread waits for the other, and the audio thread never
// allocates or frees memory.
//
// The control thread calls collectRetiredPlans() after every submit(). Then the next block that
// starts after the collection renders the new plan: a block still running during the collection
// can fill at most one slot, so the other one is free for the switch.
class GraphRenderer {
public:
    GraphRenderer() = default;
    // Deletes all plans. The audio thread must have stopped calling process().
    ~GraphRenderer();

    GraphRenderer(const GraphRenderer&) = delete;
    GraphRenderer& operator=(const GraphRenderer&) = delete;
    GraphRenderer(GraphRenderer&&) = delete;
    GraphRenderer& operator=(GraphRenderer&&) = delete;

    // Control thread. A pending plan the audio thread hasn't taken yet is replaced and deleted.
    void submit(std::unique_ptr<RenderPlan> plan);

    // Control thread. Deletes the plans the audio thread no longer uses.
    void collectRetiredPlans();

    // Audio thread. Without a plan, the hardware outputs are silent. A null channel pointer is a
    // channel the device doesn't use: a null input is silent, a null output is skipped.
    void process(std::span<const float* const> hardwareInputs,
                 std::span<float* const> hardwareOutputs, int numSamples) noexcept
        [[clang::nonblocking]];

private:
    static_assert(std::atomic<RenderPlan*>::is_always_lock_free);

    // The slots hold plans released from a std::unique_ptr and are turned back into one to delete
    // them, on the control thread only.
    std::atomic<RenderPlan*> pending{nullptr};
    std::array<std::atomic<RenderPlan*>, 2> retired{};
    // Used by the audio thread only.
    RenderPlan* current = nullptr;
};

} // namespace daw
