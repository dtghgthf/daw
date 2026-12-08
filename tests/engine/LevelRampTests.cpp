// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/LevelRamp.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <tuple>

namespace daw::test {

namespace {

constexpr int rampLength = 4;

// What the level adds to silence for a source of ones, numSamples samples long.
std::array<float, 8> scaledOnes(LevelRamp& level, int numSamples) {
    std::array<float, 8> destination{};
    std::array<float, 8> ones{};
    ones.fill(1.0f);
    level.addScaled(destination.data(), ones.data(), numSamples, rampLength);
    return destination;
}

} // namespace

TEST_CASE("A connection level ramps in a straight line to its target", "[engine][level]") {
    LevelRamp level;
    level.setTarget(1.0f);

    const auto samples = scaledOnes(level, 6);

    CHECK(samples[0] == Catch::Approx(0.25f));
    CHECK(samples[1] == Catch::Approx(0.5f));
    CHECK(samples[2] == Catch::Approx(0.75f));
    CHECK(samples[3] == Catch::Approx(1.0f));
    CHECK(samples[4] == Catch::Approx(1.0f));
    CHECK(samples[5] == Catch::Approx(1.0f));
}

TEST_CASE("A ramp carries on across blocks", "[engine][level]") {
    LevelRamp level;
    level.setTarget(1.0f);

    CHECK(scaledOnes(level, 1)[0] == Catch::Approx(0.25f));
    const auto rest = scaledOnes(level, 4);
    CHECK(rest[0] == Catch::Approx(0.5f));
    CHECK(rest[2] == Catch::Approx(1.0f));
    CHECK(rest[3] == Catch::Approx(1.0f));
}

TEST_CASE("A new target during a ramp starts from the current value", "[engine][level]") {
    LevelRamp level;
    level.setTarget(1.0f);
    REQUIRE(scaledOnes(level, 2)[1] == Catch::Approx(0.5f));

    level.setTarget(0.0f);
    const auto samples = scaledOnes(level, 5);

    CHECK(samples[0] == Catch::Approx(0.375f));
    CHECK(samples[3] == Catch::Approx(0.0f));
    CHECK(samples[4] == Catch::Approx(0.0f));
}

TEST_CASE("A level reports when the audio thread has reached its target", "[engine][level]") {
    LevelRamp level;
    level.setTarget(1.0f);
    CHECK_FALSE(level.hasReachedTarget());
    std::ignore = scaledOnes(level, 8);
    CHECK(level.hasReachedTarget());

    level.setTarget(0.0f);
    CHECK_FALSE(level.hasReachedTarget());
    std::ignore = scaledOnes(level, 2);
    CHECK_FALSE(level.hasReachedTarget());
    std::ignore = scaledOnes(level, 2);
    CHECK(level.hasReachedTarget());
}

TEST_CASE("Without a ramp a level switches at once", "[engine][level]") {
    LevelRamp level;
    level.setTarget(0.5f);
    std::array<float, 2> destination{1.0f, 1.0f};
    const std::array<float, 2> source{1.0f, 2.0f};

    level.addScaled(destination.data(), source.data(), 2, 0);

    CHECK(destination[0] == Catch::Approx(1.5f));
    CHECK(destination[1] == Catch::Approx(2.0f));
    CHECK(level.hasReachedTarget());
}

TEST_CASE("Scaling gives every channel the same ramp and moves it on once", "[engine][level]") {
    LevelRamp level;
    level.setTarget(1.0f);
    std::array<float, 2> left{1.0f, 1.0f};
    std::array<float, 2> right{2.0f, 2.0f};
    const std::array<float*, 3> channels{left.data(), nullptr, right.data()};

    level.scale(channels, 2, rampLength);
    CHECK(left[0] == Catch::Approx(0.25f));
    CHECK(left[1] == Catch::Approx(0.5f));
    CHECK(right[0] == Catch::Approx(0.5f));
    CHECK(right[1] == Catch::Approx(1.0f));

    left.fill(1.0f);
    level.scale(channels, 2, rampLength);
    CHECK(left[0] == Catch::Approx(0.75f));
    CHECK(left[1] == Catch::Approx(1.0f));
    CHECK(level.hasReachedTarget());
}

TEST_CASE("Scaling after the ramp keeps the level", "[engine][level]") {
    LevelRamp level;
    level.setTarget(0.5f);
    std::array<float, 6> samples{};
    samples.fill(1.0f);
    const std::array<float*, 1> channels{samples.data()};

    level.scale(channels, 6, rampLength);

    CHECK(samples[3] == Catch::Approx(0.5f));
    CHECK(samples[5] == Catch::Approx(0.5f));
}

} // namespace daw::test
