// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <atomic>
#include <cstdint>

namespace daw {

// The level of one connection, as a linear factor, and its ramp. The graph and every render plan
// that contains the connection share it, so that a ramp carries on when a new plan takes over.
//
// The control thread sets a target; the audio thread moves towards it in a straight line over
// rampLength samples, starting from wherever it is. A new target during a ramp starts a new ramp
// from the current value.
class ConnectionLevel {
public:
    // Control thread. The ramp starts at 0, so a new connection fades in.
    ConnectionLevel() = default;

    ConnectionLevel(const ConnectionLevel&) = delete;
    ConnectionLevel& operator=(const ConnectionLevel&) = delete;
    ConnectionLevel(ConnectionLevel&&) = delete;
    ConnectionLevel& operator=(ConnectionLevel&&) = delete;
    ~ConnectionLevel() = default;

    // Control thread.
    void setTarget(float level);
    // Control thread. Whether the audio thread has reached the last target set.
    [[nodiscard]] bool hasReachedTarget() const;

    // Audio thread. Adds source, scaled by the level, to destination.
    void addScaled(float* destination, const float* source, int numSamples, int rampLength) noexcept
        [[clang::nonblocking]];

private:
    static_assert(std::atomic<float>::is_always_lock_free);
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

    // Written by the control thread: target first, then requested is counted up.
    std::atomic<float> target{0.0f};
    std::atomic<std::uint32_t> requested{0};
    // Written by the audio thread: the last value of requested whose target it has reached.
    std::atomic<std::uint32_t> reached{0};

    // Used by the audio thread only. started is the value of requested the ramp started with.
    std::uint32_t started = 0;
    float current = 0.0f;
    float rampStart = 0.0f;
    float rampTarget = 0.0f;
    float step = 0.0f;
    // Samples since the ramp started, and samples until it ends.
    int rampPosition = 0;
    int remaining = 0;
};

} // namespace daw
