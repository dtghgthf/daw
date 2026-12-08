// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"
#include "app/MeterBallistics.h"
#include "app/Theme.h"
#include "engine/ChannelStrip.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

namespace daw {

// The stereo meter of a channel strip after its fader, drawn as in the theme's meter section: two
// bars of segments from the floor of the meter behaviour up to 0 dBFS, each with a clipping
// indicator above. The highest level of the last moment stays lit. A click resets both clipping
// indicators.
class MeterView final : public juce::Component, public juce::TooltipClient {
public:
    // source names the strip to measure each time; it may change, as when a track turns from mono
    // to stereo, and nullptr leaves the meter silent. The meter keeps references to look and
    // meterBehaviour.
    MeterView(const Theme& look, const MeterBehaviour& meterBehaviour,
              std::function<ChannelStrip*()> source, juce::String tooltip);

    // The width of both bars.
    [[nodiscard]] static int width(const Theme& theme);

    // Takes the peaks the strip measured since the last update, seconds ago.
    void update(double seconds);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    juce::String getTooltip() override;

private:
    struct Bar {
        MeterBallistics ballistics;
        bool clipped = false;
    };

    [[nodiscard]] int segmentCount() const;
    // The number of segments lit by a level, from the bottom.
    [[nodiscard]] int segmentsBelow(double decibels) const;

    const Theme* theme;
    const MeterBehaviour* behaviour;
    std::function<ChannelStrip*()> strip;
    std::array<Bar, 2> bars;
    juce::String tooltipText;
};

} // namespace daw
