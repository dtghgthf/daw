// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/RoutingMatrix.h"

#include "engine/EngineLimits.h"
#include "engine/Graph.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

namespace daw {

namespace {

// Layout of the development build, in pixels. The step that builds the design moves them into
// the theme.
constexpr int cellSize = 24;
constexpr int rowHeaderWidth = 200;
constexpr int headerHeight = 24;
constexpr int textInset = 4;
constexpr float dotDiameter = 8.0f;
constexpr int faderWidth = 60;
constexpr int faderHeight = 220;

// The level fader's lowest position in decibels, which is silence, and its step. Its highest
// position is the engine's connectionLevelLimit.
constexpr double faderMinimum = -60.0;
constexpr double faderStep = 0.1;

constexpr juce::juce_wchar minusSign = 0x2212;

double faderToDecibels(double value) {
    return value <= faderMinimum ? -std::numeric_limits<double>::infinity() : value;
}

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
                g.setColour(theme->colours.selectionSurface);
                g.fillRect(cell);
                g.setColour(theme->colours.selectionText);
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

    if (event.mods.isPopupMenu()) {
        if (engine->isConnected(cell.input, cell.output))
            showLevelFader(cell);
        return;
    }

    if (engine->setConnected(cell.input, cell.output,
                             !engine->isConnected(cell.input, cell.output)) == GraphResult::ok) {
        repaint(cellBounds(cell));
    }
}

juce::String RoutingMatrix::getTooltip() {
    const Cell cell = cellAt(getMouseXYRelative());
    if (cell.input < 0)
        return {};

    const std::optional<double> level = engine->levelDecibels(cell.input, cell.output);
    const char* id = "routing.connection";
    if (level)
        id = std::isinf(*level) ? "routing.connectedSilent" : "routing.connectedLevel";
    return language->text(id)
        .replace("{input}", inputNames[cell.input])
        .replace("{output}", outputNames[cell.output])
        .replace("{level}", level ? levelText(*level) : juce::String());
}

void RoutingMatrix::showLevelFader(Cell cell) {
    const double faderMaximum =
        juce::Decibels::gainToDecibels(static_cast<double>(connectionLevelLimit));
    auto fader =
        std::make_unique<juce::Slider>(juce::Slider::LinearVertical, juce::Slider::TextBoxBelow);
    fader->setRange(faderMinimum, faderMaximum, faderStep);
    fader->setDoubleClickReturnValue(true, 0.0);

    // JUCE's modal manager owns the call-out and may delete it after the matrix, so the fader's
    // functions check that the matrix still exists.
    const juce::Component::SafePointer<RoutingMatrix> matrix(this);
    fader->textFromValueFunction = [matrix](double value) {
        return matrix != nullptr ? matrix->levelText(faderToDecibels(value)) : juce::String();
    };
    // Text without a number, such as the text for silence, means silence rather than 0 dB.
    fader->valueFromTextFunction = [](const juce::String& text) {
        const juce::String number = text.replaceCharacter(minusSign, '-').trim();
        return number.containsAnyOf("0123456789") ? number.getDoubleValue() : faderMinimum;
    };
    fader->setValue(std::max(engine->levelDecibels(cell.input, cell.output)
                                 .value_or(-std::numeric_limits<double>::infinity()),
                             faderMinimum),
                    juce::dontSendNotification);
    fader->onValueChange = [matrix, cell, faderPointer = fader.get()] {
        if (matrix == nullptr)
            return;
        // The connection may have been removed while the fader is open.
        [[maybe_unused]] const GraphResult result = matrix->engine->setLevelDecibels(
            cell.input, cell.output, faderToDecibels(faderPointer->getValue()));
    };
    fader->setSize(faderWidth, faderHeight);

    juce::Component* const window = getTopLevelComponent();
    juce::CallOutBox::launchAsynchronously(std::move(fader),
                                           window->getLocalArea(this, cellBounds(cell)), window);
}

juce::String RoutingMatrix::levelText(double decibels) const {
    if (std::isinf(decibels))
        return language->text("routing.silent");

    // The style guide writes negative numbers with the minus sign.
    return language->text("routing.decibels")
        .replace("{level}", juce::String(decibels, 1).replaceCharacter('-', minusSign));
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
