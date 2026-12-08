// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Theme.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

namespace daw {

// The icons that ship with the application, as Lucide's SVG files (docs/style-guide.md, section
// Icons). Each icon is the outline of its paths on Lucide's 24 px grid; the theme sets the size and
// the stroke.
class Icons {
public:
    // Loads every SVG file in folder, named after the file without its extension, and returns the
    // files that can't be loaded. A file can be loaded if it holds only path elements.
    juce::Array<juce::File> load(const juce::File& folder);

    // Draws the icon centred in area, in the current colour of g. An icon that isn't loaded draws
    // nothing.
    void draw(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area,
              const ThemeIcons& look) const;

private:
    std::map<juce::String, juce::Path> outlines;
};

// A button that shows an icon in the text colour, with the outline of a text button. Its name is
// its tooltip.
class IconButton final : public juce::Button {
public:
    // The button keeps references to icons and theme.
    IconButton(const juce::String& name, const Icons& icons, juce::String icon, const Theme& look);

protected:
    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    const Icons* iconSet;
    juce::String iconName;
    const Theme* theme;
};

} // namespace daw
