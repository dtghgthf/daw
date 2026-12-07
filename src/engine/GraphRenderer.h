// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/RenderPlan.h"

#include <atomic>
#include <memory>
#include <span>

namespace daw {

// Hands render plans from the control thread to the audio thread and renders them there.
//
// Two slots connect the threads. The control thread puts a new plan into `pending`. At the start
// of a block the audio thread takes it, makes it the current plan and puts the previous plan into
// `retired`, where the control thread picks it up and deletes it. The audio thread switches only
// while `retired` is empty, so a slot never holds two plans. Neither thread waits for the other,
// and the audio thread never allocates or frees memory.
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

    // Control thread. Deletes the plan the audio thread no longer uses, if there is one.
    void collectRetiredPlan();

    // Audio thread. Without a plan, the hardware outputs are silent.
    void process(std::span<const float* const> hardwareInputs,
                 std::span<float* const> hardwareOutputs, int numSamples) noexcept
        [[clang::nonblocking]];

private:
    static_assert(std::atomic<RenderPlan*>::is_always_lock_free);

    // The slots hold plans released from a std::unique_ptr and are turned back into one to delete
    // them, on the control thread only.
    std::atomic<RenderPlan*> pending{nullptr};
    std::atomic<RenderPlan*> retired{nullptr};
    // Used by the audio thread only.
    RenderPlan* current = nullptr;
};

} // namespace daw
