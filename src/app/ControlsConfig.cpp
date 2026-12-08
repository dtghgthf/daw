// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ControlsConfig.h"

#include "engine/EngineLimits.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace daw {

namespace {

// The quietest level a setting may name, so that the shipped values stay far from it.
constexpr double quietestDecibels = -144.0;
constexpr double largestDecadeDecibels = 200.0;
constexpr double largestFineDivisor = 100.0;

// Reads a number at "fader.<name>" and keeps the first invalid path.
double readNumber(const juce::var& fader, const char* name, double minimum, double maximum,
                  juce::String& invalidPath) {
    const juce::var& value = fader[name];
    const bool isNumber = value.isInt() || value.isInt64() || value.isDouble();
    if (!isNumber || static_cast<double>(value) < minimum || static_cast<double>(value) > maximum) {
        if (invalidPath.isEmpty())
            invalidPath = juce::String("fader.") + name;
        return minimum;
    }
    return static_cast<double>(value);
}

} // namespace

ConfigError loadControlsConfig(const juce::File& file, ControlsConfig& config) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestControlsConfigVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    const double levelLimitDecibels =
        juce::Decibels::gainToDecibels(static_cast<double>(levelLimit));
    const juce::var& fader = content["fader"];
    juce::String invalidPath;
    FaderBehaviour behaviour;
    behaviour.unityPosition = readNumber(fader, "unityPosition", 0.0, 1.0, invalidPath);
    behaviour.topDecibels = readNumber(fader, "topDecibels", 0.0, levelLimitDecibels, invalidPath);
    behaviour.decadeDecibels =
        readNumber(fader, "decadeDecibels", 0.0, largestDecadeDecibels, invalidPath);
    behaviour.doubleClickDecibels = readNumber(fader, "doubleClickDecibels", quietestDecibels,
                                               behaviour.topDecibels, invalidPath);
    behaviour.fineDivisor = readNumber(fader, "fineDivisor", 1.0, largestFineDivisor, invalidPath);
    // A fader needs room below 0 dB, and its level has to fall towards the bottom.
    if (invalidPath.isEmpty() && behaviour.unityPosition <= 0.0)
        invalidPath = "fader.unityPosition";
    if (invalidPath.isEmpty() && behaviour.decadeDecibels <= 0.0)
        invalidPath = "fader.decadeDecibels";
    if (invalidPath.isNotEmpty())
        return {.problem = ConfigProblem::invalidValue, .detail = invalidPath};

    config.fader = behaviour;
    return {};
}

double faderPosition(const FaderBehaviour& fader, double decibels) {
    if (decibels <= 0.0)
        return fader.unityPosition * std::pow(10.0, decibels / fader.decadeDecibels);
    if (fader.topDecibels <= 0.0)
        return fader.unityPosition;
    const double above = decibels / fader.topDecibels * (1.0 - fader.unityPosition);
    return std::min(fader.unityPosition + above, 1.0);
}

double faderDecibels(const FaderBehaviour& fader, double position) {
    if (position <= 0.0)
        return -std::numeric_limits<double>::infinity();
    if (position <= fader.unityPosition)
        return fader.decadeDecibels * std::log10(position / fader.unityPosition);
    const double above = std::min(position, 1.0) - fader.unityPosition;
    return above / (1.0 - fader.unityPosition) * fader.topDecibels;
}

} // namespace daw
