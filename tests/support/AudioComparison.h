// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <string>

namespace daw::test {

// About -120 dBFS: inaudible, yet well above the rounding differences between debug, release and
// sanitizer builds.
inline constexpr float defaultTolerance = 1.0e-6f;

struct AudioComparison {
    bool matches = false;
    // Position and size of the largest difference. Channel and sample stay -1 if the buffers
    // differ in channel count or length.
    int channel = -1;
    int sample = -1;
    float largestDifference = 0.0f;
    std::string description;
};

AudioComparison compareAudio(const juce::AudioBuffer<float>& expected,
                             const juce::AudioBuffer<float>& actual, float tolerance);

} // namespace daw::test
