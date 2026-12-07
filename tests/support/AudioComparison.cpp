// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioComparison.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>

namespace daw::test {

namespace {

float toDecibels(float gain) {
    // Far below the default tolerance, so that tiny differences still show a readable value.
    constexpr float floorDb = -300.0f;
    return gain > 0.0f ? std::max(20.0f * std::log10(gain), floorDb) : floorDb;
}

} // namespace

AudioComparison compareAudio(const juce::AudioBuffer<float>& expected,
                             const juce::AudioBuffer<float>& actual, float tolerance) {
    AudioComparison result;

    if (expected.getNumChannels() != actual.getNumChannels()) {
        result.description = std::format("expected {} channels, got {}", expected.getNumChannels(),
                                         actual.getNumChannels());
        return result;
    }

    if (expected.getNumSamples() != actual.getNumSamples()) {
        result.description = std::format("expected {} samples, got {}", expected.getNumSamples(),
                                         actual.getNumSamples());
        return result;
    }

    for (int channel = 0; channel < expected.getNumChannels(); ++channel) {
        const float* expectedSamples = expected.getReadPointer(channel);
        const float* actualSamples = actual.getReadPointer(channel);

        for (int sample = 0; sample < expected.getNumSamples(); ++sample) {
            const float difference = std::abs(actualSamples[sample] - expectedSamples[sample]);

            // NaN fails every comparison, so without this check it would never count as the
            // largest difference and the buffers would match.
            if (!std::isfinite(difference)) {
                result.channel = channel;
                result.sample = sample;
                result.largestDifference = std::numeric_limits<float>::infinity();
                result.description =
                    std::format("channel {}, sample {}: expected {}, got {} (not a finite value)",
                                channel, sample, expectedSamples[sample], actualSamples[sample]);
                return result;
            }

            if (difference > result.largestDifference) {
                result.channel = channel;
                result.sample = sample;
                result.largestDifference = difference;
            }
        }
    }

    result.matches = result.largestDifference <= tolerance;

    if (result.matches) {
        result.description =
            std::format("largest difference {:.1f} dBFS", toDecibels(result.largestDifference));
    } else {
        result.description = std::format(
            "channel {}, sample {}: expected {}, got {} (difference {:.1f} dBFS, tolerance "
            "{:.1f} dBFS)",
            result.channel, result.sample, expected.getSample(result.channel, result.sample),
            actual.getSample(result.channel, result.sample), toDecibels(result.largestDifference),
            toDecibels(tolerance));
    }

    return result;
}

} // namespace daw::test
