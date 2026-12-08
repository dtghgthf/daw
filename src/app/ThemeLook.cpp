// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ThemeLook.h"

#include "app/Typefaces.h"

#include <algorithm>
#include <array>

namespace daw {

namespace {

// A triangle that fills bounds and points down, or right for a submenu.
juce::Path triangle(juce::Rectangle<float> bounds, bool pointsRight) {
    juce::Path path;
    if (pointsRight) {
        path.addTriangle(bounds.getTopLeft(), bounds.getBottomLeft(),
                         {bounds.getRight(), bounds.getCentreY()});
    } else {
        path.addTriangle(bounds.getTopLeft(), bounds.getTopRight(),
                         {bounds.getCentreX(), bounds.getBottom()});
    }
    return path;
}

} // namespace

ThemeLook::ThemeLook(const Theme& theme) { setTheme(theme); }

void ThemeLook::setTheme(const Theme& theme) {
    current = theme;
    textStyles.clear();
    for (const int weight :
         {theme.type.textWeight, theme.type.labelWeight, theme.type.headingWeight})
        textStyles[weight] = closestStyle(theme.type.textFamily, weight);
    // JUCE's own components ask for the default typeface.
    setDefaultSansSerifTypefaceName(theme.type.textFamily);
    applyColours();
}

juce::Font ThemeLook::textFont(float size, int weight) const {
    const auto style = textStyles.find(weight);
    const juce::String styleName =
        style != textStyles.end() ? style->second : closestStyle(current.type.textFamily, weight);
    return {juce::FontOptions(current.type.textFamily, styleName, size).withPointHeight(size)};
}

juce::Font ThemeLook::valueFont(float size) const {
    return {
        juce::FontOptions(current.type.valueFamily, size, juce::Font::plain).withPointHeight(size)};
}

void ThemeLook::applyColours() {
    const ThemeColours& c = current.colours;
    using UIColour = ColourScheme::UIColour;
    ColourScheme scheme = getDarkColourScheme();
    scheme.setUIColour(UIColour::windowBackground, c.background);
    scheme.setUIColour(UIColour::widgetBackground, c.background);
    scheme.setUIColour(UIColour::menuBackground, c.menu);
    scheme.setUIColour(UIColour::outline, c.lineStrong);
    scheme.setUIColour(UIColour::defaultText, c.text);
    scheme.setUIColour(UIColour::defaultFill, c.selectionSurface);
    scheme.setUIColour(UIColour::highlightedText, c.selectionText);
    scheme.setUIColour(UIColour::highlightedFill, c.selectionSurface);
    scheme.setUIColour(UIColour::menuText, c.text);
    setColourScheme(scheme);

    const juce::Colour none = juce::Colours::transparentBlack;
    setColour(juce::ResizableWindow::backgroundColourId, c.background);
    setColour(juce::Label::textColourId, c.text);
    setColour(juce::Label::backgroundColourId, none);
    setColour(juce::Label::outlineColourId, none);
    setColour(juce::TextButton::buttonColourId, c.background);
    setColour(juce::TextButton::buttonOnColourId, c.selectionSurface);
    setColour(juce::TextButton::textColourOffId, c.text);
    setColour(juce::TextButton::textColourOnId, c.selectionText);
    setColour(juce::ToggleButton::textColourId, c.text);
    setColour(juce::ToggleButton::tickColourId, c.text);
    setColour(juce::ToggleButton::tickDisabledColourId, c.lineStrong);
    setColour(juce::ComboBox::backgroundColourId, c.background);
    setColour(juce::ComboBox::textColourId, c.text);
    setColour(juce::ComboBox::outlineColourId, c.lineStrong);
    setColour(juce::ComboBox::arrowColourId, c.text);
    setColour(juce::ComboBox::focusedOutlineColourId, c.lineStrong);
    setColour(juce::PopupMenu::backgroundColourId, c.menu);
    setColour(juce::PopupMenu::textColourId, c.text);
    setColour(juce::PopupMenu::headerTextColourId, c.secondaryText);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, c.selectionSurface);
    setColour(juce::PopupMenu::highlightedTextColourId, c.selectionText);
    setColour(juce::ListBox::backgroundColourId, c.background);
    setColour(juce::ListBox::outlineColourId, c.line);
    setColour(juce::ListBox::textColourId, c.text);
    setColour(juce::ScrollBar::thumbColourId, c.secondaryText);
    setColour(juce::TextEditor::backgroundColourId, c.background);
    setColour(juce::TextEditor::textColourId, c.text);
    setColour(juce::TextEditor::outlineColourId, c.lineStrong);
    setColour(juce::TextEditor::focusedOutlineColourId, c.lineStrong);
    setColour(juce::TextEditor::highlightColourId, c.selectionSurface);
    setColour(juce::TextEditor::highlightedTextColourId, c.selectionText);
    setColour(juce::CaretComponent::caretColourId, c.text);
    setColour(juce::TooltipWindow::backgroundColourId, c.menu);
    setColour(juce::TooltipWindow::textColourId, c.text);
    setColour(juce::TooltipWindow::outlineColourId, c.lineStrong);
    setColour(juce::Slider::trackColourId, c.line);
    setColour(juce::Slider::thumbColourId, c.text);
    setColour(juce::Slider::textBoxTextColourId, c.text);
    setColour(juce::Slider::textBoxBackgroundColourId, c.background);
    setColour(juce::Slider::textBoxOutlineColourId, c.lineStrong);
}

void ThemeLook::drawOutline(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour,
                            float corner) const {
    const float width = current.grid.lineWidth;
    g.setColour(colour);
    g.drawRoundedRectangle(bounds.reduced(width / 2.0f), corner, width);
}

void ThemeLook::drawHoverOutline(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 juce::Colour colour, float corner) const {
    const float width = current.controls.hoverOutline;
    g.setColour(colour);
    g.drawRoundedRectangle(bounds.reduced(width / 2.0f), corner, width);
}

juce::Font ThemeLook::getTextButtonFont([[maybe_unused]] juce::TextButton& button,
                                        int buttonHeight) {
    const float size = buttonHeight <= current.grid.stripControlHeight ? current.type.labelSize
                                                                       : current.type.bodySize;
    return textFont(size, current.type.labelWeight);
}

void ThemeLook::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    if (!button.findColour(juce::TextButton::buttonColourId).isTransparent()) {
        LookAndFeel_V4::drawButtonText(g, button, shouldDrawButtonAsHighlighted,
                                       shouldDrawButtonAsDown);
        return;
    }
    const bool hovered =
        (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown) && button.isEnabled();
    g.setColour(hovered ? current.colours.text : current.colours.secondaryText);
    g.setFont(getTextButtonFont(button, button.getHeight()));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred,
                     1);
}

void ThemeLook::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                     const juce::Colour& backgroundColour,
                                     bool shouldDrawButtonAsHighlighted,
                                     bool shouldDrawButtonAsDown) {
    if (backgroundColour.isTransparent())
        return;
    const juce::Rectangle<float> bounds = button.getLocalBounds().toFloat();
    const float corner = current.grid.controlCorner;
    g.setColour(backgroundColour);
    g.fillRoundedRectangle(bounds, corner);

    // A button on its own state or selection surface takes the outline in that colour, and its
    // text colour marks it under the pointer.
    const bool filled = backgroundColour != current.colours.background;
    const juce::Colour textColour =
        button.findColour(button.getToggleState() ? juce::TextButton::textColourOnId
                                                  : juce::TextButton::textColourOffId);
    drawOutline(g, bounds, filled ? backgroundColour : current.colours.lineStrong, corner);
    if ((shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown) && button.isEnabled())
        drawHoverOutline(g, bounds, filled ? textColour : current.colours.lineStrong, corner);
}

void ThemeLook::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                 bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    const auto box = static_cast<float>(current.grid.stripControlHeight);
    drawTickBox(g, button, 0.0f, (static_cast<float>(button.getHeight()) - box) / 2.0f, box, box,
                button.getToggleState(), button.isEnabled(), shouldDrawButtonAsHighlighted,
                shouldDrawButtonAsDown);

    g.setColour(button.isEnabled() ? current.colours.text : current.colours.secondaryText);
    g.setFont(textFont(current.type.bodySize, current.type.textWeight));
    g.drawFittedText(button.getButtonText(),
                     button.getLocalBounds().withTrimmedLeft(current.grid.stripControlHeight +
                                                             current.grid.spacing.at(1)),
                     juce::Justification::centredLeft, 1);
}

void ThemeLook::drawTickBox(juce::Graphics& g, [[maybe_unused]] juce::Component& component, float x,
                            float y, float w, float h, bool ticked, bool isEnabled,
                            bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    const juce::Rectangle<float> bounds(x, y, w, h);
    const float corner = current.grid.controlCorner;
    const ThemeColours& c = current.colours;
    drawOutline(g, bounds, isEnabled ? c.lineStrong : c.line, corner);
    if ((shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown) && isEnabled)
        drawHoverOutline(g, bounds, c.lineStrong, corner);
    if (ticked) {
        const auto mark = static_cast<float>(current.grid.spacing.at(1));
        g.setColour(isEnabled ? c.text : c.secondaryText);
        g.fillRect(juce::Rectangle<float>(mark, mark).withCentre(bounds.getCentre()));
    }
}

void ThemeLook::drawComboBox(juce::Graphics& g, int width, int height,
                             [[maybe_unused]] bool isButtonDown, [[maybe_unused]] int buttonX,
                             [[maybe_unused]] int buttonY, [[maybe_unused]] int buttonW,
                             [[maybe_unused]] int buttonH, juce::ComboBox& box) {
    const juce::Rectangle<float> bounds(static_cast<float>(width), static_cast<float>(height));
    const float corner = current.grid.controlCorner;
    const ThemeColours& c = current.colours;
    g.setColour(c.background);
    g.fillRoundedRectangle(bounds, corner);
    drawOutline(g, bounds, box.isEnabled() ? c.lineStrong : c.line, corner);
    if (box.isEnabled() && box.isMouseOver(true))
        drawHoverOutline(g, bounds, c.lineStrong, corner);

    // The arrow is one spacing step wide and stands one step from the right edge.
    const auto arrowWidth = static_cast<float>(current.grid.spacing.at(1));
    const auto inset = static_cast<float>(current.grid.spacing.at(1));
    const juce::Rectangle<float> arrow =
        juce::Rectangle<float>(arrowWidth, arrowWidth / 2.0f)
            .withCentre({bounds.getRight() - inset - arrowWidth / 2.0f, bounds.getCentreY()});
    g.setColour(box.isEnabled() ? c.text : c.secondaryText);
    g.fillPath(triangle(arrow, false));
}

juce::Font ThemeLook::getComboBoxFont([[maybe_unused]] juce::ComboBox& box) {
    return textFont(current.type.bodySize, current.type.textWeight);
}

void ThemeLook::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    // The label keeps its own inset; the arrow and its distance to the edge take two steps.
    const int arrowArea = current.grid.spacing.at(1) * 2;
    label.setBounds(0, 0, box.getWidth() - arrowArea, box.getHeight());
    label.setFont(getComboBoxFont(box));
}

juce::Font ThemeLook::getLabelFont(juce::Label& label) {
    // The text box of a slider shows its value.
    if (dynamic_cast<juce::Slider*>(label.getParentComponent()) != nullptr)
        return valueFont(current.type.smallSize);
    return textFont(current.type.bodySize, current.type.textWeight);
}

juce::Font ThemeLook::getPopupMenuFont() {
    return textFont(current.type.bodySize, current.type.textWeight);
}

void ThemeLook::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    const juce::Rectangle<float> bounds(static_cast<float>(width), static_cast<float>(height));
    g.fillAll(current.colours.menu);
    drawOutline(g, bounds, current.colours.lineStrong, current.grid.surfaceCorner);
}

void ThemeLook::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                                  bool isSeparator, bool isActive, bool isHighlighted,
                                  bool isTicked, bool hasSubMenu, const juce::String& text,
                                  const juce::String& shortcutKeyText,
                                  [[maybe_unused]] const juce::Drawable* icon,
                                  const juce::Colour* textColour) {
    const ThemeColours& c = current.colours;
    const int step = current.grid.spacing.at(1);
    if (isSeparator) {
        g.setColour(c.line);
        g.fillRect(area.withSizeKeepingCentre(area.getWidth() - 2 * step,
                                              static_cast<int>(current.grid.lineWidth)));
        return;
    }

    juce::Colour colour = textColour != nullptr ? *textColour : c.text;
    if (!isActive) {
        colour = c.secondaryText;
    } else if (isHighlighted) {
        g.setColour(c.selectionSurface);
        g.fillRect(area);
        colour = c.selectionText;
    }

    // From the left: one step, the area of the mark for the chosen option, the text.
    juce::Rectangle<int> row = area.withTrimmedLeft(step).withTrimmedRight(step);
    const juce::Rectangle<int> markArea = row.removeFromLeft(current.grid.spacing.at(3));
    g.setColour(colour);
    if (isTicked) {
        const auto mark = static_cast<float>(step);
        g.fillRect(juce::Rectangle<float>(mark, mark).withCentre(markArea.toFloat().getCentre()));
    }
    if (hasSubMenu) {
        const juce::Rectangle<float> arrow =
            row.removeFromRight(step).toFloat().withSizeKeepingCentre(
                static_cast<float>(step) / 2.0f, static_cast<float>(step));
        g.fillPath(triangle(arrow, true));
        row.removeFromRight(step);
    }

    g.setFont(getPopupMenuFont());
    g.drawFittedText(text, row, juce::Justification::centredLeft, 1);
    if (shortcutKeyText.isNotEmpty()) {
        g.setColour(isHighlighted && isActive ? c.selectionText : c.secondaryText);
        g.drawText(shortcutKeyText, row, juce::Justification::centredRight, true);
    }
}

void ThemeLook::drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area,
                                           const juce::String& sectionName) {
    const float size = current.type.labelSize;
    g.setColour(current.colours.secondaryText);
    g.setFont(
        textFont(size, current.type.labelWeight).withExtraKerningFactor(current.type.labelSpacing));
    g.drawFittedText(sectionName.toUpperCase(),
                     area.withTrimmedLeft(current.grid.spacing.at(1) + current.grid.spacing.at(3)),
                     juce::Justification::bottomLeft, 1);
}

void ThemeLook::getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator,
                                          int standardMenuItemHeight, int& idealWidth,
                                          int& idealHeight) {
    const int step = current.grid.spacing.at(1);
    if (isSeparator) {
        idealWidth = step;
        idealHeight = step;
        return;
    }
    idealHeight =
        standardMenuItemHeight > 0 ? standardMenuItemHeight : current.grid.textControlHeight;
    idealWidth = juce::GlyphArrangement::getStringWidthInt(getPopupMenuFont(), text) +
                 current.grid.spacing.at(3) + 4 * step;
}

int ThemeLook::getPopupMenuBorderSize() { return static_cast<int>(current.grid.lineWidth); }

// No shadow: surfaces are flat.
int ThemeLook::getMenuWindowFlags() { return 0; }

int ThemeLook::getDefaultScrollbarWidth() { return current.grid.spacing.at(1); }

void ThemeLook::drawScrollbar(juce::Graphics& g, [[maybe_unused]] juce::ScrollBar& scrollbar, int x,
                              int y, int width, int height, bool isScrollbarVertical,
                              int thumbStartPosition, int thumbSize, bool isMouseOver,
                              bool isMouseDown) {
    const juce::Rectangle<int> thumb =
        isScrollbarVertical ? juce::Rectangle<int>(x, thumbStartPosition, width, thumbSize)
                            : juce::Rectangle<int>(thumbStartPosition, y, thumbSize, height);
    g.setColour(isMouseOver || isMouseDown ? current.colours.lineStrong
                                           : current.colours.secondaryText);
    g.fillRect(thumb.reduced(current.grid.spacing.at(0) / 2));
}

void ThemeLook::fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                         [[maybe_unused]] juce::TextEditor& editor) {
    g.setColour(current.colours.background);
    g.fillRoundedRectangle(
        juce::Rectangle<float>(static_cast<float>(width), static_cast<float>(height)),
        current.grid.controlCorner);
}

void ThemeLook::drawTextEditorOutline(juce::Graphics& g, int width, int height,
                                      juce::TextEditor& editor) {
    const juce::Rectangle<float> bounds(static_cast<float>(width), static_cast<float>(height));
    const ThemeColours& c = current.colours;
    if (!editor.isEnabled()) {
        drawOutline(g, bounds, c.line, current.grid.controlCorner);
        return;
    }
    drawOutline(g, bounds, c.lineStrong, current.grid.controlCorner);
    if (editor.isMouseOver(true))
        drawHoverOutline(g, bounds, c.lineStrong, current.grid.controlCorner);
}

juce::Rectangle<int> ThemeLook::getTooltipBounds(const juce::String& tipText,
                                                 juce::Point<int> screenPos,
                                                 juce::Rectangle<int> parentArea) {
    const std::array<int, 6>& spacing = current.grid.spacing;
    const int width = juce::GlyphArrangement::getStringWidthInt(
                          textFont(current.type.smallSize, current.type.textWeight), tipText) +
                      2 * spacing.at(1);
    const int height = current.grid.textControlHeight;
    // Beside the pointer, on the side with more room.
    const int left = screenPos.x > parentArea.getCentreX() ? screenPos.x - width - spacing.at(2)
                                                           : screenPos.x + spacing.at(4);
    const int top = screenPos.y > parentArea.getCentreY() ? screenPos.y - height - spacing.at(0)
                                                          : screenPos.y + spacing.at(0);
    return juce::Rectangle<int>(left, top, width, height).constrainedWithin(parentArea);
}

void ThemeLook::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) {
    const juce::Rectangle<int> bounds(width, height);
    g.fillAll(current.colours.menu);
    drawOutline(g, bounds.toFloat(), current.colours.lineStrong, current.grid.surfaceCorner);
    g.setColour(current.colours.text);
    g.setFont(textFont(current.type.smallSize, current.type.textWeight));
    g.drawFittedText(text, bounds.reduced(current.grid.spacing.at(1), 0),
                     juce::Justification::centredLeft, 1);
}

void ThemeLook::drawCallOutBoxBackground([[maybe_unused]] juce::CallOutBox& box, juce::Graphics& g,
                                         const juce::Path& path,
                                         [[maybe_unused]] juce::Image& cachedImage) {
    g.setColour(current.colours.menu);
    g.fillPath(path);
    g.setColour(current.colours.lineStrong);
    g.strokePath(path, juce::PathStrokeType(current.grid.lineWidth));
}

float ThemeLook::getCallOutBoxCornerSize([[maybe_unused]] const juce::CallOutBox& box) {
    return current.grid.surfaceCorner;
}

void ThemeLook::drawLevelMeter(juce::Graphics& g, int width, int height, float level) {
    // JUCE's device settings pass the cube root of the input level, and a block lights from half
    // its share of that. So the last two of seven blocks light from −6.3 and −1.9 dBFS and take
    // the colour above −6 dBFS.
    constexpr int blocks = 7;
    const ThemeColours& c = current.colours;
    const float gap = current.grid.lineWidth;
    const float blockWidth = static_cast<float>(width) / static_cast<float>(blocks);
    const int lit = juce::roundToInt(static_cast<float>(blocks) * level);
    for (int block = 0; block < blocks; ++block) {
        juce::Colour colour = c.meterOff;
        if (block < lit)
            colour = block < blocks - 2 ? c.meterLow : c.meterHigh;
        g.setColour(colour);
        g.fillRect(juce::Rectangle<float>(static_cast<float>(block) * blockWidth, 0.0f,
                                          blockWidth - gap, static_cast<float>(height)));
    }
}

void ThemeLook::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                 float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                 juce::Slider& slider) {
    const ThemeControls& controls = current.controls;
    const juce::Rectangle<float> area = juce::Rectangle<int>(x, y, width, height).toFloat();
    const float radius = (std::min(area.getWidth(), area.getHeight()) - controls.dialStroke) / 2.0f;
    const juce::Point<float> centre = area.getCentre();
    const float angle = rotaryStartAngle + (sliderPos * (rotaryEndAngle - rotaryStartAngle));
    const bool hasZero = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float zero =
        hasZero ? rotaryStartAngle + (static_cast<float>(slider.valueToProportionOfLength(0.0)) *
                                      (rotaryEndAngle - rotaryStartAngle))
                : rotaryStartAngle;
    const juce::PathStrokeType stroke(controls.dialStroke);

    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle,
                        true);
    g.setColour(current.colours.line);
    g.strokePath(track, stroke);

    juce::Path value;
    value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, std::min(zero, angle),
                        std::max(zero, angle), true);
    value.startNewSubPath(centre);
    value.lineTo(centre.getPointOnCircumference(radius, angle));
    g.setColour(slider.isEnabled() ? current.colours.text : current.colours.secondaryText);
    g.strokePath(value, stroke);
}

int ThemeLook::getSliderThumbRadius(juce::Slider& slider) {
    if (slider.getSliderStyle() != juce::Slider::LinearVertical)
        return LookAndFeel_V4::getSliderThumbRadius(slider);
    return current.grid.spacing.at(0);
}

void ThemeLook::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                 float sliderPos, float minSliderPos, float maxSliderPos,
                                 juce::Slider::SliderStyle style, juce::Slider& slider) {
    if (style != juce::Slider::LinearVertical) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos,
                                         maxSliderPos, style, slider);
        return;
    }

    // A track along the travel and a cap across the fader's width at the value. JUCE passes the
    // thumbs of a two-value slider as minSliderPos and maxSliderPos, so the travel is the area.
    const juce::Rectangle<float> area = juce::Rectangle<int>(x, y, width, height).toFloat();
    const ThemeControls& controls = current.controls;
    const float capWidth = std::min(static_cast<float>(controls.faderWidth), area.getWidth());
    g.setColour(current.colours.line);
    g.fillRect(area.withSizeKeepingCentre(controls.faderTrack, area.getHeight()));
    g.setColour(slider.isEnabled() ? current.colours.text : current.colours.secondaryText);
    g.fillRect(juce::Rectangle<float>(capWidth, controls.faderCap)
                   .withCentre({area.getCentreX(), sliderPos}));
}

} // namespace daw
