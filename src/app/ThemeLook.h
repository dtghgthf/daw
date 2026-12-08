// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

namespace daw {

// Draws JUCE's controls in the design of docs/style-guide.md, with every colour, size and typeface
// from a theme. JUCE expects a look to be a subclass of one of its own.
//
// A text button whose button colour is transparent is a quiet button: it has no outline, and its
// text takes the secondary text colour, or the text colour under the pointer. A text button as
// high as the controls of a channel strip takes the label size.
class ThemeLook final : public juce::LookAndFeel_V4 {
public:
    explicit ThemeLook(const Theme& theme);

    // Components repaint with the new theme only when they are told to.
    void setTheme(const Theme& theme);
    [[nodiscard]] const Theme& theme() const { return current; }

    // A font of the theme's text typeface; weight is a CSS number (400 regular).
    [[nodiscard]] juce::Font textFont(float size, int weight) const;
    // A font of the theme's value typeface.
    [[nodiscard]] juce::Font valueFont(float size) const;

    juce::Font getTextButtonFont(juce::TextButton& button, int buttonHeight) override;
    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawTickBox(juce::Graphics& g, juce::Component& component, float x, float y, float w,
                     float h, bool ticked, bool isEnabled, bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown, int buttonX,
                      int buttonY, int buttonW, int buttonH, juce::ComboBox& box) override;
    juce::Font getComboBoxFont(juce::ComboBox& box) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;
    juce::Font getLabelFont(juce::Label& label) override;

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                           bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                           const juce::String& text, const juce::String& shortcutKeyText,
                           const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override;
    void getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator,
                                   int standardMenuItemHeight, int& idealWidth,
                                   int& idealHeight) override;
    int getPopupMenuBorderSize() override;
    int getMenuWindowFlags() override;

    int getDefaultScrollbarWidth() override;
    void drawScrollbar(juce::Graphics& g, juce::ScrollBar& scrollbar, int x, int y, int width,
                       int height, bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                       bool isMouseOver, bool isMouseDown) override;

    void fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                  juce::TextEditor& editor) override;
    void drawTextEditorOutline(juce::Graphics& g, int width, int height,
                               juce::TextEditor& editor) override;

    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos,
                                          juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override;

    void drawCallOutBoxBackground(juce::CallOutBox& box, juce::Graphics& g, const juce::Path& path,
                                  juce::Image& cachedImage) override;
    float getCallOutBoxCornerSize(const juce::CallOutBox& box) override;

    void drawLevelMeter(juce::Graphics& g, int width, int height, float level) override;

    // A dial over the slider's rotary arc. A range with 0 inside, such as pan, fills from 0; any
    // other from its start.
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;

    int getSliderThumbRadius(juce::Slider& slider) override;
    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

private:
    void applyColours();
    // The 1 px outline of buttons and fields, inside the edge of bounds.
    void drawOutline(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour,
                     float corner) const;
    // The outline that marks a control under the pointer, inside the edge of bounds.
    void drawHoverOutline(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour,
                          float corner) const;

    Theme current;
    // The style of the text typeface for each weight the theme names.
    std::map<int, juce::String> textStyles;
};

} // namespace daw
