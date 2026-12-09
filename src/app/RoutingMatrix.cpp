// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/RoutingMatrix.h"

#include "app/Fader.h"
#include "app/ThemeLook.h"
#include "engine/Graph.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <utility>

namespace daw {

namespace {

constexpr juce::juce_wchar minusSign = 0x2212;
// The level fader in the call-out has no size in the theme yet (roadmap.md).
constexpr int levelFaderHeight = 220;

} // namespace

RoutingMatrix::RoutingMatrix(AudioEngine& audioEngine, const Mixer& mixerStrips,
                             const Language& texts, const Theme& look, const FaderBehaviour& fader)
    : engine(&audioEngine), mixer(&mixerStrips), language(&texts), theme(&look),
      faderBehaviour(&fader) {
    engine->deviceChanges().addChangeListener(this);
    mixer->busChanges().addChangeListener(this);
    updateLayout();
}

RoutingMatrix::~RoutingMatrix() {
    mixer->busChanges().removeChangeListener(this);
    engine->deviceChanges().removeChangeListener(this);
}

void RoutingMatrix::updateLayout() {
    fillGroups();
    outputNames = engine->outputNames();
    const ThemeControls& controls = theme->controls;
    // The width leaves room for the text shown when there is nothing to connect.
    setSize(controls.matrixRowHeaderWidth +
                std::max(outputNames.size() * cellSize(), controls.matrixRowHeaderWidth),
            rowTop(rowCount()));
    repaint();
}

void RoutingMatrix::fillGroups() {
    Group mixerGroup{.label = language->text("routing.mixer"), .rows = {}};
    for (int side = 0; side < 2; ++side) {
        const char* const sideName = side == 0 ? "Left" : "Right";
        mixerGroup.rows.push_back(
            {.name = language->text(juce::String("routing.master") + sideName),
             .source = mixer->masterOutput(side)});
    }
    for (const Bus& bus : mixer->buses()) {
        for (int side = 0; side < 2; ++side) {
            const char* const sideName = side == 0 ? "Left" : "Right";
            mixerGroup.rows.push_back(
                {.name = language->text(juce::String("routing.bus") + sideName)
                             .replace("{name}", bus.name),
                 .source = mixer->busOutput(bus.id, side)});
        }
    }
    for (int side = 0; side < 2; ++side) {
        const char* const sideName = side == 0 ? "Left" : "Right";
        mixerGroup.rows.push_back({.name = language->text(juce::String("routing.solo") + sideName),
                                   .source = mixer->soloOutput(side)});
    }
    Group inputGroup{.label = language->text("routing.inputs"), .rows = {}};
    const juce::StringArray inputNames = engine->inputNames();
    for (int input = 0; input < inputNames.size(); ++input)
        inputGroup.rows.push_back(
            {.name = inputNames[input], .source = engine->hardwareInput(input)});

    groups.clear();
    groups.push_back(std::move(mixerGroup));
    // A device without inputs leaves no group to label.
    if (!inputGroup.rows.empty())
        groups.push_back(std::move(inputGroup));
}

const RoutingMatrix::Row& RoutingMatrix::row(int index) const {
    for (const Group& group : groups) {
        const auto size = static_cast<int>(group.rows.size());
        if (index < size)
            return group.rows.at(static_cast<std::size_t>(index));
        index -= size;
    }
    return groups.back().rows.back();
}

int RoutingMatrix::rowCount() const {
    int count = 0;
    for (const Group& group : groups)
        count += static_cast<int>(group.rows.size());
    return count;
}

int RoutingMatrix::cellSize() const { return std::max(theme->controls.matrixCell, 1); }

int RoutingMatrix::groupLabelHeight() const { return theme->grid.textControlHeight; }

int RoutingMatrix::rowsTop() const { return theme->controls.matrixColumnHeaderHeight; }

int RoutingMatrix::rowTop(int index) const {
    int top = rowsTop();
    for (const Group& group : groups) {
        top += groupLabelHeight();
        const auto size = static_cast<int>(group.rows.size());
        if (index < size)
            return top + (index * cellSize());
        top += size * cellSize();
        index -= size;
    }
    return top;
}

juce::Font RoutingMatrix::font(float size, int weight) const {
    if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
        return look->textFont(size, weight);
    return {juce::FontOptions()};
}

void RoutingMatrix::drawGroupLabel(juce::Graphics& g, const juce::String& text,
                                   juce::Rectangle<int> area, bool upwards) const {
    // The line reaches beyond the last row or column, where the matrix keeps room. It lies under
    // a label of rows and on the left line of the first column after a label of columns.
    const int line = static_cast<int>(theme->grid.lineWidth);
    g.setColour(theme->colours.line);
    if (upwards)
        g.fillRect(area.getRight(), area.getY(), line, getHeight() - area.getY());
    else
        g.fillRect(area.getX(), area.getBottom() - line, getWidth() - area.getX(), line);

    const juce::Graphics::ScopedSaveState state(g);
    if (upwards) {
        // Like the column headers, the text reads upwards from the bottom of the area.
        g.addTransform(
            juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi)
                .translated(static_cast<float>(area.getX()), static_cast<float>(area.getBottom())));
        area = {0, 0, area.getHeight(), area.getWidth()};
    }
    const ThemeType& type = theme->type;
    g.setColour(theme->colours.secondaryText);
    g.setFont(font(type.labelSize, type.labelWeight).withExtraKerningFactor(type.labelSpacing));
    g.drawText(text.toUpperCase(), area.withTrimmedLeft(theme->grid.spacing.at(1)),
               juce::Justification::centredLeft, true);
}

void RoutingMatrix::paint(juce::Graphics& g) {
    const ThemeColours& colours = theme->colours;
    const ThemeControls& controls = theme->controls;
    const std::array<int, 6>& spacing = theme->grid.spacing;
    const int cell = cellSize();
    const int line = static_cast<int>(theme->grid.lineWidth);
    const int headerWidth = controls.matrixRowHeaderWidth;
    const int headerHeight = controls.matrixColumnHeaderHeight;
    const int columnsRight = headerWidth + (outputNames.size() * cell);
    const juce::Font nameFont = font(theme->type.smallSize, theme->type.textWeight);

    if (outputNames.isEmpty()) {
        g.setColour(colours.text);
        g.setFont(font(theme->type.bodySize, theme->type.textWeight));
        g.drawFittedText(language->text("routing.noOutputs"),
                         getLocalBounds().reduced(spacing.at(1)), juce::Justification::topLeft, 3);
        return;
    }

    // The row and the column under the pointer.
    if (hovered.row >= 0) {
        const juce::Rectangle<int> hoveredCell = cellBounds(hovered);
        g.setColour(colours.hover);
        g.fillRect(0, hoveredCell.getY(), columnsRight, cell);
        g.fillRect(hoveredCell.getX(), 0, cell, getHeight());
    }

    // Column headers: output names reading upwards, from the bottom of the header.
    g.setFont(nameFont);
    for (int output = 0; output < outputNames.size(); ++output) {
        const int left = headerWidth + (output * cell);
        g.setColour(colours.lineFaint);
        g.fillRect(left, 0, line, headerHeight);
        const juce::Graphics::ScopedSaveState state(g);
        g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi)
                           .translated(static_cast<float>(left), static_cast<float>(headerHeight)));
        g.setColour(colours.text);
        g.drawText(outputNames[output],
                   juce::Rectangle<int>(spacing.at(1), 0, headerHeight - (2 * spacing.at(1)), cell),
                   juce::Justification::centredLeft, true);
    }

    const auto mark = static_cast<float>(controls.matrixMark);
    int index = 0;
    for (const Group& group : groups) {
        const int labelTop = rowTop(index) - groupLabelHeight();
        drawGroupLabel(g, group.label, {0, labelTop, headerWidth, groupLabelHeight()}, false);
        index += static_cast<int>(group.rows.size());
    }
    for (int rowIndex = 0; rowIndex < rowCount(); ++rowIndex) {
        const Row& source = row(rowIndex);
        const int top = rowTop(rowIndex);
        g.setColour(colours.text);
        g.setFont(nameFont);
        g.drawText(source.name,
                   juce::Rectangle<int>(0, top, headerWidth, cell).reduced(spacing.at(1), 0),
                   juce::Justification::centredLeft, true);
        g.setColour(colours.lineFaint);
        g.fillRect(0, top + cell - line, getWidth(), line);

        for (int output = 0; output < outputNames.size(); ++output) {
            const juce::Rectangle<int> bounds = cellBounds({.row = rowIndex, .output = output});
            g.setColour(colours.lineFaint);
            g.fillRect(bounds.withWidth(line));
            if (engine->isConnected(source.source, output)) {
                g.setColour(colours.text);
                g.fillRect(
                    juce::Rectangle<float>(mark, mark).withCentre(bounds.toFloat().getCentre()));
            }
        }
    }

    // The label of the destinations sits upright in the corner before the first column, so that
    // it touches the names it labels.
    const int groupSize = theme->grid.textControlHeight;
    drawGroupLabel(g, language->text("routing.outputs"),
                   {headerWidth - groupSize, 0, groupSize, headerHeight}, true);

    if (hovered.row >= 0) {
        const float outline = controls.hoverOutline;
        g.setColour(colours.lineStrong);
        g.drawRect(cellBounds(hovered).toFloat().reduced(outline / 2.0f), outline);
    }
}

void RoutingMatrix::mouseDown(const juce::MouseEvent& event) {
    const Cell cell = cellAt(event.getPosition());
    if (cell.row < 0)
        return;

    const OutputChannel source = row(cell.row).source;
    if (event.mods.isPopupMenu()) {
        if (engine->isConnected(source, cell.output))
            showLevelFader(cell);
        return;
    }

    if (engine->setConnected(source, cell.output, !engine->isConnected(source, cell.output)) ==
        GraphResult::ok) {
        repaint(cellBounds(cell));
    }
}

void RoutingMatrix::mouseMove(const juce::MouseEvent& event) {
    const Cell cell = cellAt(event.getPosition());
    if (cell.row != hovered.row || cell.output != hovered.output) {
        hovered = cell;
        repaint();
    }
}

void RoutingMatrix::mouseExit([[maybe_unused]] const juce::MouseEvent& event) {
    hovered = {};
    repaint();
}

juce::String RoutingMatrix::getTooltip() {
    const Cell cell = cellAt(getMouseXYRelative());
    if (cell.row < 0)
        return {};

    const Row& source = row(cell.row);
    const std::optional<double> level = engine->levelDecibels(source.source, cell.output);
    return language->text(level ? "routing.connectedLevel" : "routing.connection")
        .replace("{input}", source.name)
        .replace("{output}", outputNames[cell.output])
        .replace("{level}", level ? levelText(*level) : juce::String());
}

void RoutingMatrix::showLevelFader(Cell cell) {
    auto fader = std::make_unique<Fader>(*faderBehaviour);

    // JUCE's modal manager owns the call-out and may delete it after the matrix, so the fader's
    // functions check that the matrix still exists. They copy the behaviour for the same reason.
    const juce::Component::SafePointer<RoutingMatrix> matrix(this);
    const FaderBehaviour behaviour = *faderBehaviour;
    fader->textFromValueFunction = [matrix, behaviour](double position) {
        return matrix != nullptr ? matrix->levelText(faderDecibels(behaviour, position))
                                 : juce::String();
    };
    // Text without a number, such as −∞, means silence rather than 0 dB.
    fader->valueFromTextFunction = [behaviour](const juce::String& text) {
        const juce::String number = text.replaceCharacter(minusSign, '-').trim();
        return number.containsAnyOf("0123456789")
                   ? faderPosition(behaviour, number.getDoubleValue())
                   : 0.0;
    };
    const OutputChannel source = row(cell.row).source;
    fader->setValue(
        faderPosition(behaviour, engine->levelDecibels(source, cell.output)
                                     .value_or(-std::numeric_limits<double>::infinity())),
        juce::dontSendNotification);
    // setValue leaves the text box alone if the value stays the same, as for a silent connection.
    fader->updateText();
    fader->onValueChange = [matrix, source, cell, behaviour, faderPointer = fader.get()] {
        if (matrix == nullptr)
            return;
        // The connection may have been removed while the fader is open.
        [[maybe_unused]] const GraphResult result = matrix->engine->setLevelDecibels(
            source, cell.output, faderDecibels(behaviour, faderPointer->getValue()));
    };
    fader->setTextBoxStyle(juce::Slider::TextBoxBelow, false, theme->controls.channelStripWidth,
                           theme->grid.textControlHeight);
    fader->setSize(theme->controls.channelStripWidth, levelFaderHeight);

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
    updateLayout();
}

juce::Rectangle<int> RoutingMatrix::cellBounds(Cell cell) const {
    const int size = cellSize();
    return {theme->controls.matrixRowHeaderWidth + (cell.output * size), rowTop(cell.row), size,
            size};
}

RoutingMatrix::Cell RoutingMatrix::cellAt(juce::Point<int> position) const {
    const int left = theme->controls.matrixRowHeaderWidth;
    const int column = (position.x - left) / cellSize();
    if (position.x < left || column >= outputNames.size())
        return {};
    for (int index = 0; index < rowCount(); ++index) {
        const int top = rowTop(index);
        if (position.y >= top && position.y < top + cellSize())
            return {.row = index, .output = column};
    }
    return {};
}

} // namespace daw
