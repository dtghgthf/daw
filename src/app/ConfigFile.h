// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace daw {

enum class ConfigProblem {
    none,
    cannotRead,
    invalidJson,
    notAnObject,
    invalidVersion,
    newerVersion,
    invalidValue,
    missingTypeface,
};

// What went wrong while loading a config file. The language file turns it into text.
struct ConfigError {
    ConfigProblem problem = ConfigProblem::none;
    // invalidJson: line, column and JUCE's description. newerVersion: the file's version.
    // invalidValue: the path of the value, such as "colours.text". missingTypeface: the paths of
    // the family names that were replaced.
    juce::String detail;
};

// Reads a config file and checks its version number (docs/architecture.md, section
// Customisation). On success, content holds the file's top-level object.
[[nodiscard]] ConfigError readConfigFile(const juce::File& file, int newestVersion,
                                         juce::var& content);

} // namespace daw
