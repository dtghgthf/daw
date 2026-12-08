// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// A grid with one switch per pair of hardware input (row) and hardware output (column), drawn as
// in docs/style-guide.md, section Controls. A click connects or disconnects the pair at once; a
// connection carries a square mark. The row and the column under the pointer are highlighted, and
// the tooltip of a cell names both channels and the level of the connection. A right-click on a
// connected cell opens a fader for its level.
class RoutingMatrix final : public juce::Component,
                            public juce::TooltipClient,
                            private juce::ChangeListener {
public:
    RoutingMatrix(AudioEngine& audioEngine, const Language& texts, const Theme& look,
                  const FaderBehaviour& fader);
    ~RoutingMatrix() override;

    RoutingMatrix(const RoutingMatrix&) = delete;
    RoutingMatrix& operator=(const RoutingMatrix&) = delete;
    RoutingMatrix(RoutingMatrix&&) = delete;
    RoutingMatrix& operator=(RoutingMatrix&&) = delete;

    // Takes the sizes of the current theme.
    void updateLayout();

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    juce::String getTooltip() override;

private:
    struct Cell {
        int input = -1;
        int output = -1;
    };

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void showLevelFader(Cell cell);
    [[nodiscard]] juce::String levelText(double decibels) const;
    [[nodiscard]] juce::Font font(float size, int weight) const;
    // Draws the label of a group of rows, or with upwards set, of a group of columns.
    void drawGroupLabel(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area,
                        bool upwards) const;
    [[nodiscard]] int cellSize() const;
    // The top of the first row of cells.
    [[nodiscard]] int rowsTop() const;
    [[nodiscard]] juce::Rectangle<int> cellBounds(Cell cell) const;
    // A cell with input and output -1 if position isn't on a cell.
    [[nodiscard]] Cell cellAt(juce::Point<int> position) const;

    AudioEngine* engine;
    const Language* language;
    const Theme* theme;
    const FaderBehaviour* faderBehaviour;
    juce::StringArray inputNames;
    juce::StringArray outputNames;
    Cell hovered;
};

} // namespace daw
