// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ControlsConfig.h"
#include "app/Fader.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

// Values that differ from the shipped controls file, so that the tests show which ones the fader
// uses.
FaderBehaviour testBehaviour() {
    return {.unityPosition = 0.75,
            .topDecibels = 6.0,
            .decadeDecibels = 60.0,
            .doubleClickDecibels = -10.0,
            .fineDivisor = 4.0};
}

juce::MouseEvent mouseAt(Fader& fader, int y, juce::ModifierKeys modifiers, int clicks = 1) {
    const juce::Point<float> position{static_cast<float>(fader.getWidth()) / 2.0f,
                                      static_cast<float>(y)};
    const juce::Time now = juce::Time::getCurrentTime();
    return {juce::Desktop::getInstance().getMainMouseSource(),
            position,
            modifiers,
            juce::MouseInputSource::defaultPressure,
            juce::MouseInputSource::defaultOrientation,
            juce::MouseInputSource::defaultRotation,
            juce::MouseInputSource::defaultTiltX,
            juce::MouseInputSource::defaultTiltY,
            &fader,
            &fader,
            now,
            position,
            now,
            clicks,
            false};
}

const juce::ModifierKeys left{juce::ModifierKeys::leftButtonModifier};
const juce::ModifierKeys leftWithShift{juce::ModifierKeys::leftButtonModifier |
                                       juce::ModifierKeys::shiftModifier};

// The pixels the thumb moved up since it was at value from.
float thumbRise(const Fader& fader, double from) {
    return fader.getPositionOfValue(from) - fader.getPositionOfValue(fader.getValue());
}

void placeHalfway(Fader& fader) {
    fader.setBounds(0, 0, 40, 240);
    fader.setValue(0.5, juce::dontSendNotification);
}

} // namespace

TEST_CASE("The fader thumb follows the pointer", "[app][fader]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Fader fader{testBehaviour()};
    placeHalfway(fader);
    fader.mouseDown(mouseAt(fader, 100, left));
    fader.mouseDrag(mouseAt(fader, 60, left));
    CHECK(thumbRise(fader, 0.5) == Catch::Approx(40.0f).margin(0.5f));
    fader.mouseDrag(mouseAt(fader, 120, left));
    CHECK(thumbRise(fader, 0.5) == Catch::Approx(-20.0f).margin(0.5f));
}

TEST_CASE("Shift makes a fader drag finer by the divisor", "[app][fader]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Fader fader{testBehaviour()};
    placeHalfway(fader);
    fader.mouseDown(mouseAt(fader, 100, leftWithShift));
    fader.mouseDrag(mouseAt(fader, 60, leftWithShift));
    CHECK(thumbRise(fader, 0.5) == Catch::Approx(10.0f).margin(0.1f));
}

TEST_CASE("Pressing or releasing Shift during a fader drag keeps the value", "[app][fader]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Fader fader{testBehaviour()};
    placeHalfway(fader);
    fader.mouseDown(mouseAt(fader, 100, left));
    fader.mouseDrag(mouseAt(fader, 60, left));
    fader.mouseDrag(mouseAt(fader, 60, leftWithShift));
    CHECK(thumbRise(fader, 0.5) == Catch::Approx(40.0f).margin(0.5f));
    fader.mouseDrag(mouseAt(fader, 20, leftWithShift));
    CHECK(thumbRise(fader, 0.5) == Catch::Approx(50.0f).margin(0.5f));
    fader.mouseDrag(mouseAt(fader, 20, left));
    fader.mouseDrag(mouseAt(fader, 10, left));
    CHECK(thumbRise(fader, 0.5) == Catch::Approx(60.0f).margin(0.5f));
}

TEST_CASE("A fader drag stops at the ends", "[app][fader]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Fader fader{testBehaviour()};
    placeHalfway(fader);
    fader.mouseDown(mouseAt(fader, 100, left));
    fader.mouseDrag(mouseAt(fader, -1000, left));
    CHECK(fader.getValue() == Catch::Approx(1.0));
    fader.mouseDrag(mouseAt(fader, 1000, left));
    CHECK(fader.getValue() == Catch::Approx(0.0));
}

TEST_CASE("A double-click sets the fader to the level of the controls file", "[app][fader]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Fader fader{testBehaviour()};
    placeHalfway(fader);
    fader.setValue(0.2, juce::dontSendNotification);
    fader.mouseDoubleClick(mouseAt(fader, 100, left, 2));
    CHECK(faderDecibels(testBehaviour(), fader.getValue()) == Catch::Approx(-10.0).margin(1e-9));
}

TEST_CASE("A disabled fader ignores drags", "[app][fader]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Fader fader{testBehaviour()};
    placeHalfway(fader);
    fader.setEnabled(false);
    fader.mouseDown(mouseAt(fader, 100, left));
    fader.mouseDrag(mouseAt(fader, 60, left));
    CHECK(fader.getValue() == Catch::Approx(0.5));
}

} // namespace daw::test
