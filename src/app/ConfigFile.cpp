// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"

#include <utility>

namespace daw {

ConfigError readConfigFile(const juce::File& file, int newestVersion, juce::var& content) {
    if (!file.existsAsFile())
        return {.problem = ConfigProblem::cannotRead, .detail = {}};

    juce::var parsed;
    if (const juce::Result result = juce::JSON::parse(file.loadFileAsString(), parsed);
        result.failed()) {
        return {.problem = ConfigProblem::invalidJson, .detail = result.getErrorMessage()};
    }

    // isObject() is true for arrays as well.
    if (parsed.getDynamicObject() == nullptr)
        return {.problem = ConfigProblem::notAnObject, .detail = {}};

    // There is no older version yet, so nothing needs to be migrated.
    const juce::var& version = parsed["version"];
    if (!version.isInt() || static_cast<int>(version) < 1)
        return {.problem = ConfigProblem::invalidVersion, .detail = {}};
    if (static_cast<int>(version) > newestVersion)
        return {.problem = ConfigProblem::newerVersion, .detail = version.toString()};

    content = std::move(parsed);
    return {};
}

} // namespace daw
