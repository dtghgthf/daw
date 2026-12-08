// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

// Sample loops for the audio thread. They are plain loops rather than JUCE's vector operations so
// that the compiler can check them for [[clang::nonblocking]] (see docs/realtime-rules.md). It
// vectorises them in optimised builds.

namespace daw {

inline void clearSamples(float* destination, int numSamples) noexcept [[clang::nonblocking]] {
    for (int i = 0; i < numSamples; ++i)
        destination[i] = 0.0f;
}

inline void copySamples(float* destination, const float* source, int numSamples) noexcept
    [[clang::nonblocking]] {
    for (int i = 0; i < numSamples; ++i)
        destination[i] = source[i];
}

inline void addSamples(float* destination, const float* source, int numSamples) noexcept
    [[clang::nonblocking]] {
    for (int i = 0; i < numSamples; ++i)
        destination[i] += source[i];
}

inline void addScaledSamples(float* destination, const float* source, float factor,
                             int numSamples) noexcept [[clang::nonblocking]] {
    for (int i = 0; i < numSamples; ++i)
        destination[i] += factor * source[i];
}

inline void multiplySamples(float* samples, float factor, int numSamples) noexcept
    [[clang::nonblocking]] {
    for (int i = 0; i < numSamples; ++i)
        samples[i] *= factor;
}

} // namespace daw
