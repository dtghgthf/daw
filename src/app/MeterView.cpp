// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MeterView.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace daw {

MeterView::MeterView(const Theme& look, const MeterBehaviour& meterBehaviour,
                     std::function<ChannelStrip*()> source, juce::String tooltip)
    : theme(&look), behaviour(&meterBehaviour), strip(std::move(source)),
      tooltipText(std::move(tooltip)) {}

juce::String MeterView::getTooltip() { return tooltipText; }

int MeterView::width(const Theme& theme) {
    const ThemeMeter& meter = theme.controls.meter;
    return (2 * meter.barWidth) + meter.barGap;
}

void MeterView::update(double seconds) {
    ChannelStrip* const source = strip();
    bool changed = false;
    for (std::size_t side = 0; side < bars.size(); ++side) {
        Bar& bar = bars.at(side);
        const int lit = segmentsBelow(bar.ballistics.levelDecibels());
        const int held = segmentsBelow(bar.ballistics.heldDecibels());
        const bool clipped = bar.clipped;
        float peak = 0.0f;
        if (source != nullptr) {
            const int output = source->postFaderOutput(static_cast<int>(side));
            peak = source->takePeak(output);
            bar.clipped = source->hasClipped(output);
        }
        bar.ballistics.update(peak, seconds, *behaviour);
        changed = changed || lit != segmentsBelow(bar.ballistics.levelDecibels()) ||
                  held != segmentsBelow(bar.ballistics.heldDecibels()) || clipped != bar.clipped;
    }
    if (changed)
        repaint();
}

int MeterView::segmentCount() const {
    const ThemeMeter& meter = theme->controls.meter;
    const int pitch = meter.segment + meter.segmentGap;
    return pitch > 0 ? std::max(0, (getHeight() - meter.clipHeight) / pitch) : 0;
}

int MeterView::segmentsBelow(double decibels) const {
    const int count = segmentCount();
    const double floor = behaviour->floorDecibels;
    if (count == 0 || !(decibels > floor))
        return 0;
    const double step = -floor / count;
    return std::min(count, static_cast<int>(std::ceil((decibels - floor) / step)));
}

void MeterView::paint(juce::Graphics& g) {
    const ThemeMeter& meter = theme->controls.meter;
    const ThemeColours& colours = theme->colours;
    const int count = segmentCount();
    const int pitch = meter.segment + meter.segmentGap;
    const double floor = behaviour->floorDecibels;
    for (std::size_t side = 0; side < bars.size(); ++side) {
        const Bar& bar = bars.at(side);
        const int left = static_cast<int>(side) * (meter.barWidth + meter.barGap);
        g.setColour(bar.clipped ? colours.clipping : colours.meterOff);
        g.fillRect(left, 0, meter.barWidth, meter.clipHeight);

        const int lit = segmentsBelow(bar.ballistics.levelDecibels());
        const int held = segmentsBelow(bar.ballistics.heldDecibels());
        for (int segment = 0; segment < count; ++segment) {
            const double lower = floor - (floor * segment / count);
            juce::Colour colour = colours.meterOff;
            if (segment < lit || segment == held - 1)
                colour = lower >= behaviour->highDecibels ? colours.meterHigh : colours.meterLow;
            g.setColour(colour);
            g.fillRect(left, getHeight() - ((segment + 1) * pitch) + meter.segmentGap,
                       meter.barWidth, meter.segment);
        }
    }
}

void MeterView::mouseDown([[maybe_unused]] const juce::MouseEvent& event) {
    ChannelStrip* const source = strip();
    for (std::size_t side = 0; side < bars.size(); ++side) {
        bars.at(side).clipped = false;
        if (source != nullptr)
            source->resetClip(source->postFaderOutput(static_cast<int>(side)));
    }
    repaint();
}

} // namespace daw
