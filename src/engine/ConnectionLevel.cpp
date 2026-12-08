// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/ConnectionLevel.h"

#include "engine/SampleOperations.h"

namespace daw {

void ConnectionLevel::setTarget(float level) {
    target.store(level, std::memory_order_relaxed);
    // Release: the audio thread that sees the new count sees the new target too.
    requested.fetch_add(1, std::memory_order_release);
}

bool ConnectionLevel::hasReachedTarget() const {
    return reached.load(std::memory_order_acquire) == requested.load(std::memory_order_relaxed);
}

void ConnectionLevel::addScaled(float* destination, const float* source, int numSamples,
                                int rampLength) noexcept [[clang::nonblocking]] {
    // The count is read before the target, so the target is at least as new as the count. A target
    // that arrives with a later count starts the ramp again, which ends at the same value.
    const std::uint32_t count = requested.load(std::memory_order_acquire);
    if (count != started) {
        started = count;
        rampStart = current;
        rampTarget = target.load(std::memory_order_relaxed);
        rampPosition = 0;
        remaining = rampLength;
        if (remaining == 0)
            current = rampTarget;
        else
            step = (rampTarget - rampStart) / static_cast<float>(remaining);
    }

    // Computed from the start rather than summed up, so that rounding errors don't add up.
    int i = 0;
    for (; i < numSamples && remaining > 0; ++i) {
        ++rampPosition;
        current =
            --remaining == 0 ? rampTarget : rampStart + (step * static_cast<float>(rampPosition));
        destination[i] += current * source[i];
    }

    addScaledSamples(destination + i, source + i, current, numSamples - i);

    if (remaining == 0)
        reached.store(count, std::memory_order_release);
}

} // namespace daw
