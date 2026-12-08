// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"
#include "app/Theme.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

#include <vector>

namespace daw {

// The typefaces that ship with the application. JUCE registers each one with the system for as
// long as it is held, so that fonts and theme files can name it by its family.
class Typefaces {
public:
    // Loads every OpenType file in folder and returns the files that can't be loaded.
    juce::Array<juce::File> load(const juce::File& folder);

private:
    std::vector<juce::Typeface::Ptr> typefaces;
};

// Whether a typeface of this family is installed or shipped and loaded.
[[nodiscard]] bool isTypefaceAvailable(const juce::String& family);

// The style of the family whose weight is closest to weight, a CSS number (400 regular). Styles
// without a standard OpenType weight name are skipped unless the family has no other.
[[nodiscard]] juce::String closestStyle(const juce::String& family, int weight);

// A family of the theme that isn't available is replaced by the family of the shipped theme for the
// same role. The error names the paths of the replaced families, such as "type.textFamily".
[[nodiscard]] ConfigError replaceMissingTypefaces(ThemeType& type, const ThemeType& shipped);

} // namespace daw
