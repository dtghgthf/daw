// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

namespace daw {

// The colours of a theme file in version 1. Until the step that builds the design brings version 2,
// the theme holds only the background of windows and menus, the accent colour and the colour of
// text and marks on the accent.
struct Theme {
    juce::Colour background;
    juce::Colour accent;
    juce::Colour textOnAccent;
};

inline constexpr int newestThemeVersion = 1;

// On error the theme stays as it was.
[[nodiscard]] ConfigError loadTheme(const juce::File& file, Theme& theme);

} // namespace daw
