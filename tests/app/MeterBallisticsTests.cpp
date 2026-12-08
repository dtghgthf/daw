// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ControlsConfig.h"
#include "app/MeterBallistics.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

namespace daw::test {

namespace {

// The meter of the design: hold 1.5 s, fall 48 dB per second.
constexpr MeterBehaviour designMeter{.floorDecibels = -60.0,
                                     .highDecibels = -6.0,
                                     .holdSeconds = 1.5,
                                     .fallDecibelsPerSecond = 48.0};

constexpr float minus6Decibels = 0.501187f;

} // namespace

TEST_CASE("A meter starts silent", "[app][meter]") {
    const MeterBallistics meter;
    CHECK(std::isinf(meter.levelDecibels()));
    CHECK(std::isinf(meter.heldDecibels()));
}

TEST_CASE("A meter rises to a peak at once", "[app][meter]") {
    MeterBallistics meter;
    meter.update(minus6Decibels, 0.02, designMeter);
    CHECK(meter.levelDecibels() == Catch::Approx(-6.0).margin(1e-4));
    CHECK(meter.heldDecibels() == Catch::Approx(-6.0).margin(1e-4));
}

TEST_CASE("After a peak the level falls at the rate of the behaviour", "[app][meter]") {
    MeterBallistics meter;
    meter.update(1.0f, 0.02, designMeter);
    meter.update(0.0f, 0.25, designMeter);
    CHECK(meter.levelDecibels() == Catch::Approx(-12.0));

    // A peak below the falling level doesn't stop the fall.
    meter.update(0.001f, 0.25, designMeter);
    CHECK(meter.levelDecibels() == Catch::Approx(-24.0));
}

TEST_CASE("The highest level stays held for the hold time, then follows the level",
          "[app][meter]") {
    MeterBallistics meter;
    meter.update(1.0f, 0.02, designMeter);
    meter.update(0.0f, 1.0, designMeter);
    CHECK(meter.heldDecibels() == Catch::Approx(0.0).margin(1e-9));

    meter.update(0.0f, 0.4, designMeter);
    CHECK(meter.heldDecibels() == Catch::Approx(0.0).margin(1e-9));

    meter.update(0.0f, 0.2, designMeter);
    CHECK(meter.heldDecibels() == Catch::Approx(meter.levelDecibels()));
    CHECK(meter.levelDecibels() == Catch::Approx(-76.8));
}

TEST_CASE("A new peak above the held level holds again", "[app][meter]") {
    MeterBallistics meter;
    meter.update(minus6Decibels, 0.02, designMeter);
    meter.update(1.0f, 1.0, designMeter);
    CHECK(meter.heldDecibels() == Catch::Approx(0.0).margin(1e-9));
    meter.update(0.0f, 1.4, designMeter);
    CHECK(meter.heldDecibels() == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("Without a fall rate the level falls at once", "[app][meter]") {
    MeterBallistics meter;
    const MeterBehaviour behaviour;
    meter.update(1.0f, 0.02, behaviour);
    meter.update(0.0f, 0.02, behaviour);
    CHECK(std::isinf(meter.levelDecibels()));
    CHECK(std::isinf(meter.heldDecibels()));
}

} // namespace daw::test
