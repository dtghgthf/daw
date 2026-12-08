// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

#include <array>
#include <map>
#include <vector>

namespace daw {

// The colour roles of a theme (docs/style-guide.md, section Colour).
struct ThemeColours {
    juce::Colour background;
    juce::Colour panel;
    juce::Colour menu;
    juce::Colour lineFaint;
    juce::Colour line;
    juce::Colour lineStrong;
    juce::Colour hover;
    juce::Colour text;
    juce::Colour secondaryText;
    juce::Colour selectionSurface;
    juce::Colour selectionText;
    juce::Colour muteSurface;
    juce::Colour muteText;
    juce::Colour soloSurface;
    juce::Colour soloText;
    juce::Colour recordSurface;
    juce::Colour recordSymbol;
    juce::Colour arm;
    juce::Colour clipping;
    juce::Colour invalidInput;
    juce::Colour meterLow;
    juce::Colour meterHigh;
    juce::Colour meterOff;
    juce::Colour messageSurface;
    juce::Colour messageText;
    juce::Colour messageMarker;
    juce::Colour clipText;
};

inline constexpr int trackColourCount = 12;

// Typefaces by family name, sizes in pixels and weights as CSS numbers (400 regular).
struct ThemeType {
    juce::String textFamily;
    juce::String valueFamily;
    float labelSize = 0.0f;
    float smallSize = 0.0f;
    float bodySize = 0.0f;
    float headingSize = 0.0f;
    float titleSize = 0.0f;
    float displaySize = 0.0f;
    int textWeight = 0;
    int labelWeight = 0;
    int headingWeight = 0;
    // Extra space between the letters of uppercase control labels, as a share of the font size.
    float labelSpacing = 0.0f;
};

// Sizes in pixels.
struct ThemeGrid {
    int unit = 0;
    std::array<int, 6> spacing{};
    int stripControlHeight = 0;
    int stateControlHeight = 0;
    int textControlHeight = 0;
    float surfaceCorner = 0.0f;
    float controlCorner = 0.0f;
    float lineWidth = 0.0f;
};

// Sizes of single controls in pixels; the dial arc in degrees.
struct ThemeControls {
    int faderWidth = 0;
    float faderTrack = 0.0f;
    float faderCap = 0.0f;
    std::array<int, 3> dialDiameters{};
    float dialArc = 0.0f;
    float dialStroke = 0.0f;
    int trackHeaderHeight = 0;
    int trackStripe = 0;
    int channelStripWidth = 0;
    int masterStripWidth = 0;
    int sendsRowHeight = 0;
    int sendRowHeight = 0;
    float hoverOutline = 0.0f;
    float focusOutline = 0.0f;
    float focusDistance = 0.0f;
    float selectedClipOutline = 0.0f;
    float selectedClipDistance = 0.0f;
    int matrixCell = 0;
    int matrixMark = 0;
    int matrixRowHeaderWidth = 0;
    int matrixColumnHeaderHeight = 0;
};

// A transition curve as the four control values of a cubic Bézier curve, like CSS.
struct MotionCurve {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
};

struct ThemeMotion {
    std::map<juce::String, MotionCurve> curves;
    int shortMilliseconds = 0;
    int mediumMilliseconds = 0;
};

// Everything a theme file sets (docs/architecture.md, section Customisation).
struct Theme {
    ThemeColours colours;
    std::array<juce::Colour, trackColourCount> trackColours{};
    ThemeType type;
    ThemeGrid grid;
    ThemeControls controls;
    ThemeMotion motion;
};

inline constexpr int newestThemeVersion = 2;

// On error the theme stays as it was. A file in version 1 sets only the background, the selection
// surface and the selection text; every other value stays as it was, so the caller passes a copy
// of the default theme.
[[nodiscard]] ConfigError loadTheme(const juce::File& file, Theme& theme);

struct ThemeFailure {
    juce::File file;
    ConfigError error;
};

// Loads defaultFile into theme, or if it can't be loaded the first other theme file in its folder,
// in sorted order, that can. Returns the file loaded, or a File without a path if none could be.
// Every file that couldn't be loaded is added to failures.
[[nodiscard]] juce::File loadStartTheme(const juce::File& defaultFile, Theme& theme,
                                        std::vector<ThemeFailure>& failures);

} // namespace daw
