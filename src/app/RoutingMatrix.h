// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// A grid with one switch per pair of hardware input (row) and hardware output (column). A click
// connects or disconnects the pair at once. A connected cell is filled with the accent colour and
// carries a dot, so that its state doesn't rest on colour alone. The columns show output numbers;
// the tooltip of a cell names both channels and the level of the connection. A right-click on a
// connected cell opens a fader for its level.
class RoutingMatrix final : public juce::Component,
                            public juce::TooltipClient,
                            private juce::ChangeListener {
public:
    RoutingMatrix(AudioEngine& audioEngine, const Language& texts, const Theme& colours);
    ~RoutingMatrix() override;

    RoutingMatrix(const RoutingMatrix&) = delete;
    RoutingMatrix& operator=(const RoutingMatrix&) = delete;
    RoutingMatrix(RoutingMatrix&&) = delete;
    RoutingMatrix& operator=(RoutingMatrix&&) = delete;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    juce::String getTooltip() override;

private:
    struct Cell {
        int input = -1;
        int output = -1;
    };

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void updateChannels();
    void showLevelFader(Cell cell);
    [[nodiscard]] juce::String levelText(double decibels) const;
    [[nodiscard]] static juce::Rectangle<int> cellBounds(Cell cell);
    // A cell with input and output -1 if position isn't on a cell.
    [[nodiscard]] Cell cellAt(juce::Point<int> position) const;

    AudioEngine* engine;
    const Language* language;
    const Theme* theme;
    juce::StringArray inputNames;
    juce::StringArray outputNames;
};

} // namespace daw
