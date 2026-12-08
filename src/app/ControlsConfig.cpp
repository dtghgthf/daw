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

constexpr double longestHoldSeconds = 60.0;
constexpr double fastestFallDecibelsPerSecond = 10000.0;

// Reads a number at "<section>.<name>" and keeps the first invalid path.
double readNumber(const juce::var& content, const char* section, const char* name, double minimum,
                  double maximum, juce::String& invalidPath) {
    const juce::var& value = content[section][name];
    const bool isNumber = value.isInt() || value.isInt64() || value.isDouble();
    if (!isNumber || static_cast<double>(value) < minimum || static_cast<double>(value) > maximum) {
        if (invalidPath.isEmpty())
            invalidPath = juce::String(section) + "." + name;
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
    juce::String invalidPath;
    FaderBehaviour behaviour;
    behaviour.unityPosition = readNumber(content, "fader", "unityPosition", 0.0, 1.0, invalidPath);
    behaviour.topDecibels =
        readNumber(content, "fader", "topDecibels", 0.0, levelLimitDecibels, invalidPath);
    behaviour.decadeDecibels =
        readNumber(content, "fader", "decadeDecibels", 0.0, largestDecadeDecibels, invalidPath);
    behaviour.doubleClickDecibels = readNumber(content, "fader", "doubleClickDecibels",
                                               quietestDecibels, behaviour.topDecibels, invalidPath);
    behaviour.fineDivisor =
        readNumber(content, "fader", "fineDivisor", 1.0, largestFineDivisor, invalidPath);
    // A fader needs room below 0 dB, and its level has to fall towards the bottom.
    if (invalidPath.isEmpty() && behaviour.unityPosition <= 0.0)
        invalidPath = "fader.unityPosition";
    if (invalidPath.isEmpty() && behaviour.decadeDecibels <= 0.0)
        invalidPath = "fader.decadeDecibels";

    MeterBehaviour meter = config.meter;
    if (static_cast<int>(content["version"]) >= 2) {
        meter.floorDecibels =
            readNumber(content, "meter", "floorDecibels", quietestDecibels, 0.0, invalidPath);
        meter.highDecibels = readNumber(content, "meter", "highDecibels", meter.floorDecibels, 0.0,
                                        invalidPath);
        meter.holdSeconds =
            readNumber(content, "meter", "holdSeconds", 0.0, longestHoldSeconds, invalidPath);
        meter.fallDecibelsPerSecond = readNumber(content, "meter", "fallDecibelsPerSecond", 0.0,
                                                 fastestFallDecibelsPerSecond, invalidPath);
        // The scale needs room between its bottom and 0 dBFS.
        if (invalidPath.isEmpty() && meter.floorDecibels >= 0.0)
            invalidPath = "meter.floorDecibels";
    }
    if (invalidPath.isNotEmpty())
        return {.problem = ConfigProblem::invalidValue, .detail = invalidPath};

    config.fader = behaviour;
    config.meter = meter;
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
