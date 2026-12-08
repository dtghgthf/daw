// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// A vertical fader whose value is its position, from 0 at the bottom to 1 at the top;
// faderDecibels() turns it into a level. A drag moves it relative to where it was, Shift makes
// the drag finer, and a double-click sets the level of FaderBehaviour.
class Fader final : public juce::Slider {
public:
    explicit Fader(const FaderBehaviour& faderBehaviour);

    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;

private:
    FaderBehaviour behaviour;
    // Where the current drag, or its part since Shift was pressed or released, started.
    double anchorValue = 0.0;
    int anchorY = 0;
    bool anchorFine = false;
};

} // namespace daw
