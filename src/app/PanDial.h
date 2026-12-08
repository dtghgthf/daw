// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// A dial for pan, from −1 (left) to 1 (right) in hundredths. A drag up or down moves it relative
// to where it was, over the whole range in `travel` pixels; Shift makes the drag finer by the
// fader's divisor, and a double-click sets the centre.
class PanDial final : public juce::Slider {
public:
    PanDial(const FaderBehaviour& fader, int travel);

    // The arc of the dial in degrees, centred on the top.
    void setArc(float degrees);
    void setTravel(int pixels);

    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;

private:
    double fineDivisor;
    int travelPixels;
    // Where the current drag, or its part since Shift was pressed or released, started.
    double anchorValue = 0.0;
    int anchorY = 0;
    bool anchorFine = false;
};

} // namespace daw
