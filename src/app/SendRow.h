// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"
#include "app/Language.h"
#include "app/Mixer.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {

// The send of a strip to one bus, as docs/style-guide.md, section Controls, draws it: the bus name,
// the level and a line that follows the fader's taper. A drag to the right raises the level, Shift
// makes the drag finer and a double-click sets the fader's double-click level. A send the mixer
// can't make, because the bus feeds the strip or is its output, shows −∞ faintly and takes no
// drag.
class SendRow final : public juce::Component, public juce::TooltipClient {
public:
    // The row keeps references to everything passed in. changed runs after every change of the
    // level.
    SendRow(Mixer& mixerToEdit, StripId sourceStrip, StripId bus, const Language& texts,
            const Theme& look, const FaderBehaviour& fader, std::function<void()> changed);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;
    juce::String getTooltip() override;

private:
    [[nodiscard]] bool blocked() const;
    [[nodiscard]] double position() const;
    void setPosition(double newPosition);

    Mixer* mixer;
    StripId source;
    StripId target;
    const Language* language;
    const Theme* theme;
    FaderBehaviour behaviour;
    std::function<void()> onChange;
    // Where the current drag, or its part since Shift was pressed or released, started.
    double anchorPosition = 0.0;
    int anchorX = 0;
    bool anchorFine = false;
};

} // namespace daw
