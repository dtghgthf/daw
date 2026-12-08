// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Icons.h"

#include <memory>
#include <optional>
#include <utility>

namespace daw {

namespace {

// Lucide draws on a 24 px grid.
constexpr float gridSize = 24.0f;

std::optional<juce::Path> readOutline(const juce::File& file) {
    const std::unique_ptr<juce::XmlElement> svg = juce::XmlDocument::parse(file);
    if (svg == nullptr || !svg->hasTagName("svg") || svg->getNumChildElements() == 0)
        return std::nullopt;
    juce::Path outline;
    for (const juce::XmlElement* element : svg->getChildIterator()) {
        if (!element->hasTagName("path") || !element->hasAttribute("d"))
            return std::nullopt;
        outline.addPath(juce::Drawable::parseSVGPath(element->getStringAttribute("d")));
    }
    return outline;
}

} // namespace

juce::Array<juce::File> Icons::load(const juce::File& folder) {
    juce::Array<juce::File> failed;
    for (const juce::File& file : folder.findChildFiles(juce::File::findFiles, false, "*.svg")) {
        if (const std::optional<juce::Path> outline = readOutline(file))
            outlines[file.getFileNameWithoutExtension()] = *outline;
        else
            failed.add(file);
    }
    return failed;
}

void Icons::draw(juce::Graphics& g, const juce::String& name, juce::Rectangle<float> area,
                 const ThemeIcons& look) const {
    const auto found = outlines.find(name);
    if (found == outlines.end())
        return;
    const auto size = static_cast<float>(look.size);
    const float scale = size / gridSize;
    const juce::Rectangle<float> icon = area.withSizeKeepingCentre(size, size);
    juce::Path path = found->second;
    path.applyTransform(juce::AffineTransform::scale(scale).translated(icon.getPosition()));
    g.strokePath(path, juce::PathStrokeType(look.stroke * scale, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
}

IconButton::IconButton(const juce::String& name, const Icons& icons, juce::String icon,
                       const Theme& look)
    : juce::Button(name), iconSet(&icons), iconName(std::move(icon)), theme(&look) {
    setTooltip(name);
}

void IconButton::paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                             bool shouldDrawButtonAsDown) {
    getLookAndFeel().drawButtonBackground(g, *this, theme->colours.background,
                                          shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    g.setColour(theme->colours.text);
    iconSet->draw(g, iconName, getLocalBounds().toFloat(), theme->icons);
}

} // namespace daw
