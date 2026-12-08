// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/EngineConfig.h"

namespace daw {

namespace {

// Whether the value at name is a number between minimum and maximum.
bool isNumberWithin(const juce::var& content, const char* name, double minimum, double maximum) {
    const juce::var& value = content[name];
    const bool isNumber = value.isInt() || value.isInt64() || value.isDouble();
    return isNumber && static_cast<double>(value) >= minimum &&
           static_cast<double>(value) <= maximum;
}

} // namespace

ConfigError loadEngineConfig(const juce::File& file, EngineConfig& config) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestEngineConfigVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    if (!isNumberWithin(content, "rampMilliseconds", 0.0, rampMillisecondsLimit))
        return {.problem = ConfigProblem::invalidValue, .detail = "rampMilliseconds"};
    if (!isNumberWithin(content, "panLawDecibels", quietestPanLawDecibels, loudestPanLawDecibels))
        return {.problem = ConfigProblem::invalidValue, .detail = "panLawDecibels"};

    config.rampMilliseconds = static_cast<double>(content["rampMilliseconds"]);
    config.panLawDecibels = static_cast<double>(content["panLawDecibels"]);
    return {};
}

} // namespace daw
