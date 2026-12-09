// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MixerConfig.h"

#include "engine/EngineLimits.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace daw {

namespace {

// Reads the values of a mixer config file and keeps the path of the first invalid one.
class MixerReader {
public:
    explicit MixerReader(const juce::var& fileContent) : content(&fileContent) {}

    double number(const char* section, const char* name, double minimum, double maximum) {
        const juce::var& value = (*content)[section][name];
        const bool isNumber = value.isInt() || value.isInt64() || value.isDouble();
        if (!isNumber || static_cast<double>(value) < minimum ||
            static_cast<double>(value) > maximum) {
            fail(section, name);
            return minimum;
        }
        return static_cast<double>(value);
    }

    bool flag(const char* section, const char* name) {
        const juce::var& value = (*content)[section][name];
        if (!value.isBool())
            fail(section, name);
        return static_cast<bool>(value);
    }

    SoloMode soloMode(const char* section, const char* name) {
        const juce::String value = (*content)[section][name].toString();
        if (value == "afl")
            return SoloMode::postFader;
        if (value != "pfl")
            fail(section, name);
        return SoloMode::preFader;
    }

    SendTap sendTap(const char* section, const char* name) {
        const juce::String value = (*content)[section][name].toString();
        if (value == "post")
            return SendTap::postFader;
        if (value != "pre")
            fail(section, name);
        return SendTap::preFader;
    }

    [[nodiscard]] const juce::String& invalidPath() const { return firstInvalid; }

private:
    void fail(const char* section, const char* name) {
        if (firstInvalid.isEmpty())
            firstInvalid = juce::String(section) + "." + name;
    }

    const juce::var* content;
    juce::String firstInvalid;
};

} // namespace

ConfigError loadMixerConfig(const juce::File& file, MixerConfig& config) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestMixerConfigVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    const double loudest = juce::Decibels::gainToDecibels(static_cast<double>(levelLimit));
    MixerReader reader(content);
    MixerConfig read{.trackFaderDecibels =
                         reader.number("newTrack", "faderDecibels", quietestMixerDecibels, loudest),
                     .trackPan = reader.number("newTrack", "pan", -1.0, 1.0),
                     .trackMuted = reader.flag("newTrack", "muted"),
                     .busFaderDecibels = config.busFaderDecibels,
                     .busSendTap = config.busSendTap,
                     .busFeedsMaster = config.busFeedsMaster,
                     .masterFaderDecibels =
                         reader.number("master", "faderDecibels", quietestMixerDecibels, loudest),
                     .soloMode = reader.soloMode("soloBus", "mode"),
                     .soloLevelDecibels =
                         reader.number("soloBus", "levelDecibels", quietestMixerDecibels, loudest),
                     .soloBusVisible = reader.flag("soloBus", "visible"),
                     .busesAtRight = config.busesAtRight};
    if (static_cast<int>(content["version"]) >= 2) {
        read.busFaderDecibels =
            reader.number("newBus", "faderDecibels", quietestMixerDecibels, loudest);
        read.busSendTap = reader.sendTap("newBus", "sendTap");
        read.busFeedsMaster = reader.flag("newBus", "feedsMaster");
        read.busesAtRight = reader.flag("buses", "atRight");
    }
    if (reader.invalidPath().isNotEmpty())
        return {.problem = ConfigProblem::invalidValue, .detail = reader.invalidPath()};

    config = read;
    return {};
}

} // namespace daw
