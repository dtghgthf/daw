// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Language.h"
#include "app/Mixer.h"
#include "app/Theme.h"
#include "engine/GraphModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace daw {

// A grid with one switch per pair of source (row) and hardware output (column), drawn as in
// docs/style-guide.md, section Controls. The sources come in two groups: the mixer, with the left
// and right side of the master, every bus and the solo bus, then the hardware inputs. A click
// connects or disconnects the pair at once; a connection carries a square mark. The row and the
// column under the pointer are highlighted, and the tooltip of a cell names both channels and the
// level of the connection. A right-click on a connected cell opens a fader for its level.
class RoutingMatrix final : public juce::Component,
                            public juce::TooltipClient,
                            private juce::ChangeListener {
public:
    // The matrix keeps references to everything passed in.
    RoutingMatrix(AudioEngine& audioEngine, const Mixer& mixerStrips, const Language& texts,
                  const Theme& look, const FaderBehaviour& fader);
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
    struct Row {
        juce::String name;
        OutputChannel source;
    };

    struct Group {
        juce::String label;
        std::vector<Row> rows;
    };

    // A row counts through all groups.
    struct Cell {
        int row = -1;
        int output = -1;
    };

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void showLevelFader(Cell cell);
    [[nodiscard]] juce::String levelText(double decibels) const;
    [[nodiscard]] juce::Font font(float size, int weight) const;
    void fillGroups();
    [[nodiscard]] const Row& row(int index) const;
    [[nodiscard]] int rowCount() const;
    // Draws the label of a group of rows, or with upwards set, of a group of columns.
    void drawGroupLabel(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area,
                        bool upwards) const;
    [[nodiscard]] int cellSize() const;
    // The height of the label above each group of rows.
    [[nodiscard]] int groupLabelHeight() const;
    // The top of the first group of rows.
    [[nodiscard]] int rowsTop() const;
    // The top of a row, below the labels of its group and the groups before it.
    [[nodiscard]] int rowTop(int index) const;
    [[nodiscard]] juce::Rectangle<int> cellBounds(Cell cell) const;
    // A cell with row and output -1 if position isn't on a cell.
    [[nodiscard]] Cell cellAt(juce::Point<int> position) const;

    AudioEngine* engine;
    const Mixer* mixer;
    const Language* language;
    const Theme* theme;
    const FaderBehaviour* faderBehaviour;
    std::vector<Group> groups;
    juce::StringArray outputNames;
    Cell hovered;
};

} // namespace daw
