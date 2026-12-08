// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/PanDial.h"

#include <algorithm>

namespace daw {

PanDial::PanDial(const FaderBehaviour& fader, int travel)
    : juce::Slider(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox),
      fineDivisor(fader.fineDivisor), travelPixels(travel) {
    setRange(-1.0, 1.0, 0.01);
    setDoubleClickReturnValue(true, 0.0);
}

void PanDial::setArc(float degrees) {
    const float half = juce::degreesToRadians(std::clamp(degrees, 0.0f, 360.0f)) / 2.0f;
    setRotaryParameters(juce::MathConstants<float>::twoPi - half,
                        juce::MathConstants<float>::twoPi + half, true);
}

void PanDial::setTravel(int pixels) { travelPixels = pixels; }

void PanDial::mouseDown(const juce::MouseEvent& event) {
    juce::Slider::mouseDown(event);
    anchorValue = getValue();
    anchorY = event.y;
    anchorFine = event.mods.isShiftDown();
}

void PanDial::mouseDrag(const juce::MouseEvent& event) {
    if (!isEnabled() || travelPixels <= 0)
        return;

    const bool fine = event.mods.isShiftDown();
    if (fine != anchorFine) {
        anchorValue = getValue();
        anchorY = event.y;
        anchorFine = fine;
    }
    const double range = getMaximum() - getMinimum();
    const double divisor = fine ? fineDivisor : 1.0;
    setValue(anchorValue + (static_cast<double>(anchorY - event.y) * range /
                            static_cast<double>(travelPixels) / divisor));
}

} // namespace daw
