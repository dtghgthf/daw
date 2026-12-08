// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/LevelRamp.h"

#include "engine/SampleOperations.h"

#include <algorithm>

namespace daw {

void LevelRamp::setTarget(float level) {
    target.store(level, std::memory_order_relaxed);
    // Release: the audio thread that sees the new count sees the new target too.
    requested.fetch_add(1, std::memory_order_release);
}

bool LevelRamp::hasReachedTarget() const {
    return reached.load(std::memory_order_acquire) == requested.load(std::memory_order_relaxed);
}

std::uint32_t LevelRamp::followTarget(int rampLength) noexcept [[clang::nonblocking]] {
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
    return count;
}

float LevelRamp::rampLevel(int i) const noexcept [[clang::nonblocking]] {
    // Computed from the start rather than summed up, so that rounding errors don't add up.
    return i == remaining - 1 ? rampTarget
                              : rampStart + (step * static_cast<float>(rampPosition + 1 + i));
}

void LevelRamp::addScaled(float* destination, const float* source, int numSamples,
                          int rampLength) noexcept [[clang::nonblocking]] {
    const std::uint32_t count = followTarget(rampLength);

    const int rampSamples = std::min(numSamples, remaining);
    for (int i = 0; i < rampSamples; ++i)
        destination[i] += rampLevel(i) * source[i];
    if (rampSamples > 0) {
        current = rampLevel(rampSamples - 1);
        rampPosition += rampSamples;
        remaining -= rampSamples;
    }

    addScaledSamples(destination + rampSamples, source + rampSamples, current,
                     numSamples - rampSamples);

    if (remaining == 0)
        reached.store(count, std::memory_order_release);
}

void LevelRamp::scale(std::span<float* const> channels, int numSamples, int rampLength) noexcept
    [[clang::nonblocking]] {
    const std::uint32_t count = followTarget(rampLength);

    const int rampSamples = std::min(numSamples, remaining);
    const float end = rampSamples > 0 ? rampLevel(rampSamples - 1) : current;
    for (float* const channel : channels) {
        if (channel == nullptr)
            continue;
        for (int i = 0; i < rampSamples; ++i)
            channel[i] *= rampLevel(i);
        multiplySamples(channel + rampSamples, end, numSamples - rampSamples);
    }
    current = end;
    rampPosition += rampSamples;
    remaining -= rampSamples;

    if (remaining == 0)
        reached.store(count, std::memory_order_release);
}

} // namespace daw
