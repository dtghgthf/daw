// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <numbers>

namespace daw::test {

// A sine with a different frequency on each channel, so that swapped channels don't go unnoticed.
inline juce::AudioBuffer<float> makeTestSignal(int numChannels, int numSamples) {
    constexpr float sampleRate = 48000.0f;
    juce::AudioBuffer<float> buffer(numChannels, numSamples);

    for (int channel = 0; channel < numChannels; ++channel) {
        const float frequency = 440.0f * static_cast<float>(channel + 1);

        for (int sample = 0; sample < numSamples; ++sample) {
            const float phase = 2.0f * std::numbers::pi_v<float> * frequency *
                                static_cast<float>(sample) / sampleRate;
            buffer.setSample(channel, sample, 0.5f * std::sin(phase));
        }
    }

    return buffer;
}

} // namespace daw::test
