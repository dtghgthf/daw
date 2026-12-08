// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Theme.h"

#include <optional>
#include <utility>
#include <vector>

namespace daw {

namespace {

// The largest size in pixels a theme may set, so that a typing error can't make a control larger
// than any screen.
constexpr double sizeLimit = 512.0;
constexpr double durationLimit = 1000.0;

// Reads values from a theme file by their path, such as "colours.background" or
// "trackColours.3". The first invalid value is kept as the error; later reads return a neutral
// value, which the caller then throws away with the rest.
class ThemeReader {
public:
    explicit ThemeReader(juce::var fileContent) : content(std::move(fileContent)) {}

    juce::Colour colour(const juce::String& path) {
        // "#RRGGBB" or, for a translucent role, "#RRGGBBAA".
        const juce::var& value = find(path);
        const juce::String text = value.toString();
        const bool valid = value.isString() && (text.length() == 7 || text.length() == 9) &&
                           text.startsWithChar('#') &&
                           text.substring(1).containsOnly("0123456789abcdefABCDEF");
        if (!valid) {
            fail(path);
            return {};
        }
        const juce::String rgb = text.substring(1, 7);
        const juce::String alpha = text.length() == 9 ? text.substring(7) : "ff";
        return juce::Colour::fromString(alpha + rgb);
    }

    double number(const juce::String& path, double minimum, double maximum) {
        const juce::var& value = find(path);
        const bool isNumber = value.isInt() || value.isInt64() || value.isDouble();
        if (!isNumber || static_cast<double>(value) < minimum ||
            static_cast<double>(value) > maximum) {
            fail(path);
            return minimum;
        }
        return static_cast<double>(value);
    }

    int whole(const juce::String& path, int minimum, int maximum) {
        const juce::var& value = find(path);
        if (!value.isInt() || static_cast<int>(value) < minimum ||
            static_cast<int>(value) > maximum) {
            fail(path);
            return minimum;
        }
        return static_cast<int>(value);
    }

    float size(const juce::String& path) {
        return static_cast<float>(number(path, 0.0, sizeLimit));
    }

    int pixels(const juce::String& path) { return whole(path, 0, static_cast<int>(sizeLimit)); }

    juce::String text(const juce::String& path) {
        const juce::var& value = find(path);
        if (!value.isString() || value.toString().trim().isEmpty()) {
            fail(path);
            return {};
        }
        return value.toString();
    }

    // The names of the properties of the object at path.
    juce::StringArray names(const juce::String& path) {
        juce::StringArray result;
        if (const juce::DynamicObject* object = find(path).getDynamicObject()) {
            for (const juce::NamedValueSet::NamedValue& property : object->getProperties())
                result.add(property.name.toString());
        }
        if (result.isEmpty())
            fail(path);
        return result;
    }

    [[nodiscard]] std::optional<ConfigError> error() const {
        if (firstInvalid.isEmpty())
            return std::nullopt;
        return ConfigError{.problem = ConfigProblem::invalidValue, .detail = firstInvalid};
    }

private:
    [[nodiscard]] const juce::var& find(const juce::String& path) const {
        static const juce::var missing;
        const juce::var* value = &content;
        for (const juce::String& part : juce::StringArray::fromTokens(path, ".", {})) {
            if (const juce::Array<juce::var>* array = value->getArray()) {
                const int index = part.getIntValue();
                if (!part.containsOnly("0123456789") || index >= array->size())
                    return missing;
                value = &array->getReference(index);
            } else {
                value = &(*value)[juce::Identifier(part)];
            }
        }
        return *value;
    }

    void fail(const juce::String& path) {
        if (firstInvalid.isEmpty())
            firstInvalid = path;
    }

    juce::var content;
    juce::String firstInvalid;
};

ThemeColours readColours(ThemeReader& reader) {
    const auto c = [&reader](const char* role) {
        return reader.colour(juce::String("colours.") + role);
    };
    return {.background = c("background"),
            .panel = c("panel"),
            .menu = c("menu"),
            .lineFaint = c("lineFaint"),
            .line = c("line"),
            .lineStrong = c("lineStrong"),
            .hover = c("hover"),
            .text = c("text"),
            .secondaryText = c("secondaryText"),
            .selectionSurface = c("selectionSurface"),
            .selectionText = c("selectionText"),
            .muteSurface = c("muteSurface"),
            .muteText = c("muteText"),
            .soloSurface = c("soloSurface"),
            .soloText = c("soloText"),
            .recordSurface = c("recordSurface"),
            .recordSymbol = c("recordSymbol"),
            .arm = c("arm"),
            .clipping = c("clipping"),
            .invalidInput = c("invalidInput"),
            .meterLow = c("meterLow"),
            .meterHigh = c("meterHigh"),
            .meterOff = c("meterOff"),
            .messageSurface = c("messageSurface"),
            .messageText = c("messageText"),
            .messageMarker = c("messageMarker"),
            .clipText = c("clipText")};
}

ThemeType readType(ThemeReader& reader) {
    constexpr int lightestWeight = 100;
    constexpr int boldestWeight = 900;
    const auto weight = [&reader](const char* name) {
        return reader.whole(juce::String("type.weights.") + name, lightestWeight, boldestWeight);
    };
    const auto size = [&reader](const char* name) {
        return reader.size(juce::String("type.sizes.") + name);
    };
    return {.textFamily = reader.text("type.textFamily"),
            .valueFamily = reader.text("type.valueFamily"),
            .labelSize = size("label"),
            .smallSize = size("small"),
            .bodySize = size("body"),
            .headingSize = size("heading"),
            .titleSize = size("title"),
            .displaySize = size("display"),
            .textWeight = weight("text"),
            .labelWeight = weight("label"),
            .headingWeight = weight("heading"),
            .labelSpacing = static_cast<float>(reader.number("type.labelSpacing", 0.0, 1.0))};
}

ThemeGrid readGrid(ThemeReader& reader) {
    ThemeGrid grid{.unit = reader.pixels("grid.unit"),
                   .spacing = {},
                   .stripControlHeight = reader.pixels("grid.controlHeights.strip"),
                   .stateControlHeight = reader.pixels("grid.controlHeights.state"),
                   .textControlHeight = reader.pixels("grid.controlHeights.text"),
                   .surfaceCorner = reader.size("grid.corners.surface"),
                   .controlCorner = reader.size("grid.corners.control"),
                   .lineWidth = reader.size("grid.lineWidth")};
    for (size_t step = 0; step < grid.spacing.size(); ++step)
        grid.spacing.at(step) = reader.pixels("grid.spacing." + juce::String(step));
    return grid;
}

ThemeControls readControls(ThemeReader& reader) {
    constexpr double fullCircle = 360.0;
    ThemeControls controls{
        .faderWidth = reader.pixels("controls.fader.width"),
        .faderTrack = reader.size("controls.fader.track"),
        .faderCap = reader.size("controls.fader.cap"),
        .dialDiameters = {},
        .dialArc = static_cast<float>(reader.number("controls.dial.arc", 0.0, fullCircle)),
        .dialStroke = reader.size("controls.dial.stroke"),
        .trackHeaderHeight = reader.pixels("controls.trackHeader.height"),
        .trackStripe = reader.pixels("controls.trackHeader.stripe"),
        .channelStripWidth = reader.pixels("controls.channelStrip.width"),
        .masterStripWidth = reader.pixels("controls.channelStrip.masterWidth"),
        .stripFaderHeight = 0,
        .sendsRowHeight = reader.pixels("controls.channelStrip.sendsRowHeight"),
        .sendRowHeight = reader.pixels("controls.channelStrip.sendRowHeight"),
        .hoverOutline = reader.size("controls.hoverOutline"),
        .focusOutline = reader.size("controls.focusOutline.width"),
        .focusDistance = reader.size("controls.focusOutline.distance"),
        .selectedClipOutline = reader.size("controls.selectedClipOutline.width"),
        .selectedClipDistance = reader.size("controls.selectedClipOutline.distance"),
        .matrixCell = reader.pixels("controls.routingMatrix.cell"),
        .matrixMark = reader.pixels("controls.routingMatrix.mark"),
        .matrixRowHeaderWidth = reader.pixels("controls.routingMatrix.rowHeaderWidth"),
        .matrixColumnHeaderHeight = reader.pixels("controls.routingMatrix.columnHeaderHeight"),
        .meter = {},
        .sidebar = {}};
    for (size_t index = 0; index < controls.dialDiameters.size(); ++index)
        controls.dialDiameters.at(index) =
            reader.pixels("controls.dial.diameters." + juce::String(index));
    return controls;
}

// The values that version 3 added. A version 2 file keeps those of theme.
void readVersion3(ThemeReader& reader, Theme& theme) {
    ThemeControls& controls = theme.controls;
    controls.stripFaderHeight = reader.pixels("controls.channelStrip.faderHeight");
    controls.meter = {.barWidth = reader.pixels("controls.meter.barWidth"),
                      .barGap = reader.pixels("controls.meter.barGap"),
                      .segment = reader.pixels("controls.meter.segment"),
                      .segmentGap = reader.pixels("controls.meter.segmentGap"),
                      .clipHeight = reader.pixels("controls.meter.clipHeight")};
    controls.sidebar = {.width = reader.pixels("controls.sidebar.width"),
                        .rowHeight = reader.pixels("controls.sidebar.rowHeight"),
                        .indent = reader.pixels("controls.sidebar.indent")};
    // Lucide draws on a 24 px grid.
    constexpr double gridSize = 24.0;
    theme.icons = {.size = reader.pixels("icons.size"),
                   .stroke = static_cast<float>(reader.number("icons.stroke", 0.0, gridSize))};
}

ThemeMotion readMotion(ThemeReader& reader) {
    // As in CSS, the curve's x values stay between 0 and 1; y values may overshoot.
    constexpr double overshoot = 2.0;
    ThemeMotion motion{.curves = {},
                       .shortMilliseconds = reader.whole("motion.durations.short", 0,
                                                         static_cast<int>(durationLimit)),
                       .mediumMilliseconds = reader.whole("motion.durations.medium", 0,
                                                          static_cast<int>(durationLimit))};
    for (const juce::String& name : reader.names("motion.curves")) {
        const juce::String path = "motion.curves." + name + ".";
        motion.curves[name] = {
            .x1 = static_cast<float>(reader.number(path + "0", 0.0, 1.0)),
            .y1 = static_cast<float>(reader.number(path + "1", -overshoot, overshoot)),
            .x2 = static_cast<float>(reader.number(path + "2", 0.0, 1.0)),
            .y2 = static_cast<float>(reader.number(path + "3", -overshoot, overshoot))};
    }
    return motion;
}

// Version 1 had three colours: the background of windows and menus, the accent and the text on
// the accent.
ConfigError migrateVersion1(const juce::var& content, Theme& theme) {
    ThemeReader reader(content);
    const juce::Colour background = reader.colour("colours.background");
    const juce::Colour accent = reader.colour("colours.accent");
    const juce::Colour textOnAccent = reader.colour("colours.textOnAccent");
    if (const std::optional<ConfigError> error = reader.error())
        return *error;

    theme.colours.background = background;
    theme.colours.selectionSurface = accent;
    theme.colours.selectionText = textOnAccent;
    return {};
}

} // namespace

ConfigError loadTheme(const juce::File& file, Theme& theme) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestThemeVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }
    if (static_cast<int>(content["version"]) == 1)
        return migrateVersion1(content, theme);

    ThemeReader reader(content);
    Theme loaded{.colours = readColours(reader),
                 .trackColours = {},
                 .type = readType(reader),
                 .grid = readGrid(reader),
                 .controls = readControls(reader),
                 .icons = theme.icons,
                 .motion = readMotion(reader)};
    if (static_cast<int>(content["version"]) >= 3) {
        readVersion3(reader, loaded);
    } else {
        loaded.controls.stripFaderHeight = theme.controls.stripFaderHeight;
        loaded.controls.meter = theme.controls.meter;
        loaded.controls.sidebar = theme.controls.sidebar;
    }
    for (size_t index = 0; index < loaded.trackColours.size(); ++index)
        loaded.trackColours.at(index) = reader.colour("trackColours." + juce::String(index));

    if (const std::optional<ConfigError> error = reader.error())
        return *error;
    if (content["trackColours"].size() != trackColourCount)
        return {.problem = ConfigProblem::invalidValue, .detail = "trackColours"};
    theme = std::move(loaded);
    return {};
}

juce::File loadStartTheme(const juce::File& defaultFile, Theme& theme,
                          std::vector<ThemeFailure>& failures) {
    juce::Array<juce::File> files =
        defaultFile.getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.json");
    files.sort();
    files.removeFirstMatchingValue(defaultFile);
    files.insert(0, defaultFile);
    for (const juce::File& file : files) {
        const ConfigError error = loadTheme(file, theme);
        if (error.problem == ConfigProblem::none)
            return file;
        failures.push_back({.file = file, .error = error});
    }
    return {};
}

} // namespace daw
