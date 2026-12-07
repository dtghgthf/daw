// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioComparison.h"
#include "TestSignals.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>

namespace daw::test {

TEST_CASE("Identical buffers match exactly", "[audio-comparison]") {
    const auto signal = makeTestSignal(2, 512);

    const auto result = compareAudio(signal, signal, 0.0f);

    CHECK(result.matches);
    CHECK(juce::exactlyEqual(result.largestDifference, 0.0f));
}

TEST_CASE("A difference within the tolerance matches", "[audio-comparison]") {
    const auto expected = makeTestSignal(2, 512);
    auto actual = expected;
    actual.setSample(0, 10, actual.getSample(0, 10) + 0.5f * defaultTolerance);

    CHECK(compareAudio(expected, actual, defaultTolerance).matches);
}

TEST_CASE("The largest difference above the tolerance is reported with its position",
          "[audio-comparison]") {
    const auto expected = makeTestSignal(2, 512);
    auto actual = expected;
    actual.setSample(0, 20, actual.getSample(0, 20) + 2.0f * defaultTolerance);
    actual.setSample(1, 300, actual.getSample(1, 300) + 4.0f * defaultTolerance);

    const auto result = compareAudio(expected, actual, defaultTolerance);

    CHECK_FALSE(result.matches);
    CHECK(result.channel == 1);
    CHECK(result.sample == 300);
}

TEST_CASE("Buffers with different channel counts do not match", "[audio-comparison]") {
    const auto result =
        compareAudio(makeTestSignal(2, 64), makeTestSignal(1, 64), defaultTolerance);

    CHECK_FALSE(result.matches);
    CHECK(result.channel == -1);
}

TEST_CASE("Buffers with different lengths do not match", "[audio-comparison]") {
    const auto result =
        compareAudio(makeTestSignal(2, 64), makeTestSignal(2, 65), defaultTolerance);

    CHECK_FALSE(result.matches);
    CHECK(result.sample == -1);
}

TEST_CASE("A NaN sample never matches, whatever the tolerance", "[audio-comparison]") {
    const auto expected = makeTestSignal(2, 64);
    auto actual = expected;
    actual.setSample(1, 5, std::numeric_limits<float>::quiet_NaN());

    const auto result = compareAudio(expected, actual, 1.0f);

    CHECK_FALSE(result.matches);
    CHECK(result.channel == 1);
    CHECK(result.sample == 5);
}

} // namespace daw::test
