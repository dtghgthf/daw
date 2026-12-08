// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/RoutingMatrix.h"

#include "engine/Graph.h"

#include <algorithm>

namespace daw {

namespace {

// Layout of the development build, in pixels. The step that builds the design moves them into
// the theme.
constexpr int cellSize = 24;
constexpr int rowHeaderWidth = 200;
constexpr int headerHeight = 24;
constexpr int textInset = 4;
constexpr float dotDiameter = 8.0f;

} // namespace

RoutingMatrix::RoutingMatrix(AudioEngine& audioEngine, const Language& texts, const Theme& colours)
    : engine(&audioEngine), language(&texts), theme(&colours) {
    engine->deviceChanges().addChangeListener(this);
    updateChannels();
}

RoutingMatrix::~RoutingMatrix() { engine->deviceChanges().removeChangeListener(this); }

void RoutingMatrix::paint(juce::Graphics& g) {
    const juce::Colour text = findColour(juce::Label::textColourId);
    g.setColour(text);

    if (inputNames.isEmpty() || outputNames.isEmpty()) {
        g.drawFittedText(language->text("routing.noChannels"), getLocalBounds().reduced(textInset),
                         juce::Justification::topLeft, 3);
        return;
    }

    g.drawText(language->text("routing.outputs"),
               juce::Rectangle<int>(rowHeaderWidth, 0, getWidth() - rowHeaderWidth, headerHeight),
               juce::Justification::centredLeft);
    g.drawText(language->text("routing.inputs"),
               juce::Rectangle<int>(0, headerHeight, rowHeaderWidth, headerHeight)
                   .withTrimmedLeft(textInset),
               juce::Justification::centredLeft);

    for (int output = 0; output < outputNames.size(); ++output) {
        g.drawText(juce::String(output + 1),
                   cellBounds({.input = 0, .output = output}).translated(0, -headerHeight),
                   juce::Justification::centred);
    }

    for (int input = 0; input < inputNames.size(); ++input) {
        g.setColour(text);
        g.drawText(inputNames[input],
                   juce::Rectangle<int>(0, cellBounds({.input = input, .output = 0}).getY(),
                                        rowHeaderWidth, cellSize)
                       .withTrimmedLeft(textInset)
                       .withTrimmedRight(textInset),
                   juce::Justification::centredLeft, true);

        for (int output = 0; output < outputNames.size(); ++output) {
            const juce::Rectangle<float> cell =
                cellBounds({.input = input, .output = output}).reduced(1).toFloat();
            if (engine->isConnected(input, output)) {
                g.setColour(theme->accent);
                g.fillRect(cell);
                g.setColour(theme->textOnAccent);
                g.fillEllipse(
                    juce::Rectangle<float>(dotDiameter, dotDiameter).withCentre(cell.getCentre()));
            } else {
                g.setColour(findColour(juce::ComboBox::outlineColourId));
                g.drawRect(cell);
            }
        }
    }
}

void RoutingMatrix::mouseDown(const juce::MouseEvent& event) {
    const Cell cell = cellAt(event.getPosition());
    if (cell.input < 0)
        return;

    if (engine->setConnected(cell.input, cell.output,
                             !engine->isConnected(cell.input, cell.output)) == GraphResult::ok) {
        repaint(cellBounds(cell));
    }
}

juce::String RoutingMatrix::getTooltip() {
    const Cell cell = cellAt(getMouseXYRelative());
    if (cell.input < 0)
        return {};

    return language->text("routing.connection")
        .replace("{input}", inputNames[cell.input])
        .replace("{output}", outputNames[cell.output]);
}

void RoutingMatrix::changeListenerCallback([[maybe_unused]] juce::ChangeBroadcaster* source) {
    updateChannels();
}

void RoutingMatrix::updateChannels() {
    inputNames = engine->inputNames();
    outputNames = engine->outputNames();
    // The width leaves room for the text shown when there is nothing to connect.
    setSize(std::max(rowHeaderWidth + (outputNames.size() * cellSize), 2 * rowHeaderWidth),
            (2 * headerHeight) + (inputNames.size() * cellSize));
    repaint();
}

juce::Rectangle<int> RoutingMatrix::cellBounds(Cell cell) {
    return {rowHeaderWidth + (cell.output * cellSize), (2 * headerHeight) + (cell.input * cellSize),
            cellSize, cellSize};
}

RoutingMatrix::Cell RoutingMatrix::cellAt(juce::Point<int> position) const {
    const int column = (position.x - rowHeaderWidth) / cellSize;
    const int row = (position.y - (2 * headerHeight)) / cellSize;
    const bool inside = position.x >= rowHeaderWidth && position.y >= 2 * headerHeight &&
                        column < outputNames.size() && row < inputNames.size();
    return inside ? Cell{.input = row, .output = column} : Cell{};
}

} // namespace daw
