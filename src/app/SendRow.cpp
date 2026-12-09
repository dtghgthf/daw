// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/SendRow.h"

#include "app/MixerLabels.h"
#include "app/ThemeLook.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace daw {

SendRow::SendRow(Mixer& mixerToEdit, StripId sourceStrip, StripId bus, const Language& texts,
                 const Theme& look, const FaderBehaviour& fader, std::function<void()> changed)
    : mixer(&mixerToEdit), source(sourceStrip), target(bus), language(&texts), theme(&look),
      behaviour(fader), onChange(std::move(changed)) {}

bool SendRow::blocked() const {
    return std::isinf(mixer->sendDecibels(source, target)) && !mixer->canFeed(source, target);
}

double SendRow::position() const {
    return faderPosition(behaviour, mixer->sendDecibels(source, target));
}

void SendRow::setPosition(double newPosition) {
    mixer->setSend(source, target, faderDecibels(behaviour, std::clamp(newPosition, 0.0, 1.0)));
    repaint();
    onChange();
}

void SendRow::paint(juce::Graphics& g) {
    const ThemeColours& colours = theme->colours;
    const ThemeType& type = theme->type;
    const int inset = theme->grid.spacing.at(0);
    const int line = static_cast<int>(theme->grid.lineWidth);
    const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel());
    const Bus* bus = mixer->bus(target);
    if (look == nullptr || bus == nullptr)
        return;

    const double decibels = mixer->sendDecibels(source, target);
    const bool silent = std::isinf(decibels);
    // A send that can't be raised keeps its texts in the secondary colour and its line faint.
    const bool isBlocked = blocked();
    const juce::Colour lineColour = isBlocked ? colours.lineFaint : colours.line;
    juce::Rectangle<int> area = getLocalBounds().reduced(inset, inset / 2);
    const juce::Rectangle<int> text = area.removeFromTop(theme->grid.stripControlHeight);

    const juce::String value = levelText(*language, decibels);
    g.setFont(look->valueFont(type.labelSize));
    const int valueWidth = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), value);
    g.setColour(silent || isBlocked ? colours.secondaryText : colours.text);
    g.drawText(value, text.withTrimmedLeft(text.getWidth() - valueWidth),
               juce::Justification::centredRight, false);
    g.setColour(colours.secondaryText);
    g.setFont(look->textFont(type.labelSize, type.textWeight));
    g.drawText(bus->name, text.withTrimmedRight(valueWidth + inset),
               juce::Justification::centredLeft, true);

    // The line, filled up to the level, with a mark at the fader's 0 dB.
    const int top = area.getCentreY();
    const int width = area.getWidth();
    g.setColour(lineColour);
    g.fillRect(area.getX(), top, width, 2 * line);
    g.setColour(colours.text);
    g.fillRect(area.getX(), top, juce::roundToInt(position() * width), 2 * line);
    g.setColour(isBlocked ? lineColour : colours.secondaryText);
    g.fillRect(area.getX() + juce::roundToInt(behaviour.unityPosition * width), top - (2 * line),
               line, 6 * line);
}

void SendRow::mouseDown(const juce::MouseEvent& event) {
    anchorPosition = position();
    anchorX = event.x;
    anchorFine = event.mods.isShiftDown();
}

void SendRow::mouseDrag(const juce::MouseEvent& event) {
    const int travel = getWidth() - (2 * theme->grid.spacing.at(0));
    if (blocked() || travel <= 0)
        return;
    const bool fine = event.mods.isShiftDown();
    if (fine != anchorFine) {
        anchorPosition = position();
        anchorX = event.x;
        anchorFine = fine;
    }
    const double divisor = fine ? behaviour.fineDivisor : 1.0;
    setPosition(anchorPosition +
                (static_cast<double>(event.x - anchorX) / static_cast<double>(travel) / divisor));
}

void SendRow::mouseDoubleClick([[maybe_unused]] const juce::MouseEvent& event) {
    if (!blocked())
        setPosition(faderPosition(behaviour, behaviour.doubleClickDecibels));
}

juce::String SendRow::getTooltip() {
    const Bus* bus = mixer->bus(target);
    if (bus == nullptr)
        return {};
    if (blocked()) {
        const MixerStrip* strip = mixer->strip(source);
        const bool output = strip != nullptr && strip->output == target;
        return language->text(output ? "mixer.sendToOutput" : "mixer.sendBlocked")
            .replace("{bus}", bus->name);
    }
    const char* const key = bus->sendTap == SendTap::preFader ? "mixer.sendPre" : "mixer.sendPost";
    return language->text(key).replace("{bus}", bus->name);
}

} // namespace daw
