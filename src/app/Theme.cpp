// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Theme.h"

#include <optional>

namespace daw {

namespace {

// Reads a colour written as "#RRGGBB".
std::optional<juce::Colour> parseColour(const juce::var& value) {
    const juce::String text = value.toString();
    if (!value.isString() || text.length() != 7 || !text.startsWithChar('#') ||
        !text.substring(1).containsOnly("0123456789abcdefABCDEF")) {
        return std::nullopt;
    }
    return juce::Colour::fromString("ff" + text.substring(1));
}

} // namespace

ConfigError loadTheme(const juce::File& file, Theme& theme) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestThemeVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    const juce::var& colours = content["colours"];
    const auto newBackground = parseColour(colours["background"]);
    if (!newBackground)
        return {.problem = ConfigProblem::invalidValue, .detail = "colours.background"};
    const auto newAccent = parseColour(colours["accent"]);
    if (!newAccent)
        return {.problem = ConfigProblem::invalidValue, .detail = "colours.accent"};
    const auto newTextOnAccent = parseColour(colours["textOnAccent"]);
    if (!newTextOnAccent)
        return {.problem = ConfigProblem::invalidValue, .detail = "colours.textOnAccent"};

    theme.background = *newBackground;
    theme.accent = *newAccent;
    theme.textOnAccent = *newTextOnAccent;
    return {};
}

} // namespace daw
