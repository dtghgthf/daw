// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/EngineConfig.h"

namespace daw {

ConfigError loadEngineConfig(const juce::File& file, EngineConfig& config) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestEngineConfigVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    const juce::var& ramp = content["rampMilliseconds"];
    const bool isNumber = ramp.isInt() || ramp.isInt64() || ramp.isDouble();
    if (!isNumber || static_cast<double>(ramp) < 0.0 ||
        static_cast<double>(ramp) > rampMillisecondsLimit) {
        return {.problem = ConfigProblem::invalidValue, .detail = "rampMilliseconds"};
    }

    config.rampMilliseconds = static_cast<double>(ramp);
    return {};
}

} // namespace daw
