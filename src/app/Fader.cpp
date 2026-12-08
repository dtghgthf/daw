// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Fader.h"

namespace daw {

Fader::Fader(const FaderBehaviour& faderBehaviour)
    : juce::Slider(juce::Slider::LinearVertical, juce::Slider::TextBoxBelow),
      behaviour(faderBehaviour) {
    setRange(0.0, 1.0);
    setSliderSnapsToMousePosition(false);
    setDoubleClickReturnValue(true, faderPosition(behaviour, behaviour.doubleClickDecibels));
}

void Fader::mouseDown(const juce::MouseEvent& event) {
    juce::Slider::mouseDown(event);
    anchorValue = getValue();
    anchorY = event.y;
    anchorFine = event.mods.isShiftDown();
}

void Fader::mouseDrag(const juce::MouseEvent& event) {
    const auto travel = static_cast<double>(getPositionOfValue(0.0) - getPositionOfValue(1.0));
    if (!isEnabled() || travel <= 0.0)
        return;

    const bool fine = event.mods.isShiftDown();
    if (fine != anchorFine) {
        anchorValue = getValue();
        anchorY = event.y;
        anchorFine = fine;
    }
    const double divisor = fine ? behaviour.fineDivisor : 1.0;
    setValue(anchorValue + static_cast<double>(anchorY - event.y) / travel / divisor);
}

} // namespace daw
