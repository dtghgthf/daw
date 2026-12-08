// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Theme.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <tuple>
#include <vector>

namespace daw::test {

namespace {

juce::File shippedTheme(const juce::String& name) {
    return juce::File(DAW_CONFIG_DIRECTORY).getChildFile("themes/" + name + ".json");
}

ConfigError loadText(Theme& theme, const juce::String& text) {
    const juce::TemporaryFile file(".json");
    REQUIRE(file.getFile().replaceWithText(text));
    return loadTheme(file.getFile(), theme);
}

juce::var shippedContent(const juce::String& name) { return juce::JSON::parse(shippedTheme(name)); }

// Sets the value at a path such as "colours.text" or "grid.spacing.2" in a parsed theme file.
void setValue(const juce::var& content, const juce::String& path, const juce::var& value) {
    const juce::StringArray parts = juce::StringArray::fromTokens(path, ".", {});
    juce::var target = content;
    for (int index = 0; index < parts.size() - 1; ++index) {
        const juce::String& part = parts[index];
        target = target.isArray() ? target[part.getIntValue()] : target[juce::Identifier(part)];
    }
    const juce::String& last = parts[parts.size() - 1];
    if (target.isArray())
        target.getArray()->set(last.getIntValue(), value);
    else
        target.getDynamicObject()->setProperty(last, value);
}

void removeValue(const juce::var& content, const juce::String& section, const juce::String& name) {
    content[juce::Identifier(section)].getDynamicObject()->removeProperty(name);
}

ConfigError loadContent(Theme& theme, const juce::var& content) {
    return loadText(theme, juce::JSON::toString(content));
}

// A folder of theme files that is deleted with its files at the end of the test.
class ThemeFolder {
public:
    ThemeFolder() { REQUIRE(folder.createDirectory()); }
    ~ThemeFolder() { folder.deleteRecursively(); }
    ThemeFolder(const ThemeFolder&) = delete;
    ThemeFolder& operator=(const ThemeFolder&) = delete;
    ThemeFolder(ThemeFolder&&) = delete;
    ThemeFolder& operator=(ThemeFolder&&) = delete;

    [[nodiscard]] juce::File add(const juce::String& name, const juce::String& text) const {
        const juce::File file = folder.getChildFile(name + ".json");
        REQUIRE(file.replaceWithText(text));
        return file;
    }
    [[nodiscard]] juce::File addShipped(const juce::String& name) const {
        return add(name, shippedTheme(name).loadFileAsString());
    }

private:
    juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getNonexistentChildFile("themes", "");
};

} // namespace

TEST_CASE("The shipped themes are valid", "[app][theme]") {
    const juce::Array<juce::File> files = shippedTheme("").getParentDirectory().findChildFiles(
        juce::File::findFiles, false, "*.json");
    REQUIRE(!files.isEmpty());

    for (const juce::File& file : files) {
        Theme theme;
        const ConfigError error = loadTheme(file, theme);
        INFO(file.getFullPathName() << ": " << error.detail);
        CHECK(error.problem == ConfigProblem::none);
    }
}

TEST_CASE("A theme file sets every value", "[app][theme]") {
    Theme theme;
    REQUIRE(loadTheme(shippedTheme("neutral-dark"), theme).problem == ConfigProblem::none);

    CHECK(theme.colours.background == juce::Colour(0xff16171b));
    CHECK(theme.colours.lineStrong == juce::Colour(0xffecedef));
    CHECK(theme.colours.clipText == juce::Colour(0xff0b0b0b));
    CHECK(theme.trackColours.front() == juce::Colour(0xffff8f7a));
    CHECK(theme.trackColours.back() == juce::Colour(0xffb9a58a));
    CHECK(theme.type.textFamily == "Space Grotesk");
    CHECK(theme.type.valueFamily == "Necto Mono");
    CHECK(theme.type.bodySize == 13.0f);
    CHECK(theme.type.headingWeight == 600);
    CHECK(theme.type.labelSpacing == Catch::Approx(0.06f));
    CHECK(theme.grid.spacing == std::array<int, 6>{4, 8, 12, 16, 24, 32});
    CHECK(theme.grid.textControlHeight == 24);
    CHECK(theme.grid.controlCorner == 2.0f);
    CHECK(theme.controls.dialDiameters == std::array<int, 3>{20, 24, 32});
    CHECK(theme.controls.dialArc == 270.0f);
    CHECK(theme.controls.focusDistance == 2.0f);
    CHECK(theme.controls.matrixColumnHeaderHeight == 120);
    CHECK(theme.controls.stripFaderHeight == 150);
    CHECK(theme.controls.meter.barWidth == 4);
    CHECK(theme.controls.meter.clipHeight == 4);
    CHECK(theme.controls.sidebar.width == 168);
    CHECK(theme.controls.sidebar.indent == 12);
    CHECK(theme.icons.size == 16);
    CHECK(theme.icons.stroke == 2.0f);
    REQUIRE(theme.motion.curves.contains("snap"));
    CHECK(theme.motion.curves.at("snap").x1 == Catch::Approx(0.2f));
    CHECK(theme.motion.curves.at("snap").y2 == 1.0f);
    CHECK(theme.motion.mediumMilliseconds == 150);
}

TEST_CASE("The shipped themes hold the colours of the style guide", "[app][theme]") {
    // docs/style-guide.md, section Shipped themes. Console's translucent lines and surfaces are
    // #F4F5FF at 10, 25, 6 and 16 %.
    struct Expected {
        const char* theme;
        std::array<juce::uint32, 27> roles;
    };
    const std::array<Expected, 2> themes{{
        {.theme = "neutral-dark",
         .roles = {0xff16171b, 0xff1b1c21, 0xff23252c, 0xff212329, 0xff2c2f37, 0xffecedef,
                   0xff262931, 0xffecedef, 0xffa3a7b1, 0xff1a2fbf, 0xfff4f5ff, 0xffecedef,
                   0xff16171b, 0xffffd23f, 0xff16171b, 0xffd92d24, 0xfff4f5ff, 0xffff5a4e,
                   0xffff5a4e, 0xffff5a4e, 0xff5ce08a, 0xffffd23f, 0xff2c2f37, 0xffecedef,
                   0xff16171b, 0xffd92d24, 0xff0b0b0b}},
        {.theme = "console",
         .roles = {0xff1a2fbf, 0xff1a2fbf, 0xff1a2fbf, 0x1af4f5ff, 0x40f4f5ff, 0xfff4f5ff,
                   0x0ff4f5ff, 0xfff4f5ff, 0xffb8bfea, 0xfff4f5ff, 0xff1a2fbf, 0xfff4f5ff,
                   0xff1a2fbf, 0xffffd23f, 0xff0f1c78, 0xfff4f5ff, 0xffd92d24, 0xffff5a4e,
                   0xffff5a4e, 0xffff5a4e, 0xfff4f5ff, 0xffffd23f, 0x29f4f5ff, 0xfff4f5ff,
                   0xff1a2fbf, 0xffd92d24, 0xff0b0b0b}},
    }};

    for (const Expected& expected : themes) {
        Theme theme;
        REQUIRE(loadTheme(shippedTheme(expected.theme), theme).problem == ConfigProblem::none);
        const ThemeColours& c = theme.colours;
        // In the order of ThemeColours.
        const std::array<juce::Colour, 27> roles{
            c.background,    c.panel,        c.menu,     c.lineFaint,      c.line,
            c.lineStrong,    c.hover,        c.text,     c.secondaryText,  c.selectionSurface,
            c.selectionText, c.muteSurface,  c.muteText, c.soloSurface,    c.soloText,
            c.recordSurface, c.recordSymbol, c.arm,      c.clipping,       c.invalidInput,
            c.meterLow,      c.meterHigh,    c.meterOff, c.messageSurface, c.messageText,
            c.messageMarker, c.clipText};
        for (size_t role = 0; role < roles.size(); ++role) {
            INFO(expected.theme << ", role " << static_cast<int>(role));
            CHECK(roles.at(role) == juce::Colour(expected.roles.at(role)));
        }
    }
}

TEST_CASE("A theme file with an invalid value leaves the theme unchanged", "[app][theme]") {
    Theme theme;
    theme.colours.background = juce::Colours::green;
    theme.grid.unit = 7;
    const juce::var content = shippedContent("neutral-dark");
    juce::String path;

    SECTION("Colour without #") {
        path = "colours.text";
        setValue(content, path, "ECEDEF");
    }
    SECTION("Colour too short") {
        path = "colours.text";
        setValue(content, path, "#ECEDE");
    }
    SECTION("Colour between both lengths") {
        path = "colours.text";
        setValue(content, path, "#ECEDEF0");
    }
    SECTION("Colour not hexadecimal") {
        path = "colours.text";
        setValue(content, path, "#ECEDEG");
    }
    SECTION("Colour not a string") {
        path = "colours.text";
        setValue(content, path, 5);
    }
    SECTION("Track colour") {
        path = "trackColours.4";
        setValue(content, path, "red");
    }
    SECTION("Size below 0") {
        path = "grid.controlHeights.text";
        setValue(content, path, -1);
    }
    SECTION("Size not a whole number") {
        path = "controls.routingMatrix.cell";
        setValue(content, path, 24.5);
    }
    SECTION("Size too large") {
        path = "controls.fader.width";
        setValue(content, path, 100000);
    }
    SECTION("Spacing step") {
        path = "grid.spacing.5";
        setValue(content, path, "32");
    }
    SECTION("Weight") {
        path = "type.weights.heading";
        setValue(content, path, 1000);
    }
    SECTION("Empty family name") {
        path = "type.textFamily";
        setValue(content, path, " ");
    }
    SECTION("Curve x value outside 0 to 1") {
        path = "motion.curves.snap.2";
        setValue(content, path, 1.5);
    }
    SECTION("Duration") {
        path = "motion.durations.short";
        setValue(content, path, -80);
    }
    SECTION("Meter segment") {
        path = "controls.meter.segment";
        setValue(content, path, -2);
    }
    SECTION("Icon stroke wider than Lucide's grid") {
        path = "icons.stroke";
        setValue(content, path, 25);
    }

    const ConfigError error = loadContent(theme, content);

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == path);
    CHECK(theme.colours.background == juce::Colours::green);
    CHECK(theme.grid.unit == 7);
}

TEST_CASE("A theme file with a missing value is rejected", "[app][theme]") {
    Theme theme;
    const juce::var content = shippedContent("neutral-dark");
    juce::String path;

    SECTION("Colour") {
        removeValue(content, "colours", "muteText");
        path = "colours.muteText";
    }
    SECTION("Section") {
        content.getDynamicObject()->removeProperty("grid");
        path = "grid.unit";
    }
    SECTION("Curves") {
        content["motion"].getDynamicObject()->setProperty("curves", juce::JSON::parse("{}"));
        path = "motion.curves";
    }

    const ConfigError error = loadContent(theme, content);

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == path);
}

TEST_CASE("A theme file needs twelve track colours", "[app][theme]") {
    Theme theme;
    const juce::var content = shippedContent("neutral-dark");
    juce::Array<juce::var>& colours = *content["trackColours"].getArray();

    SECTION("Eleven") {
        colours.removeLast();
        CHECK(loadContent(theme, content).detail == "trackColours.11");
    }
    SECTION("Thirteen") {
        colours.add("#FFFFFF");
        CHECK(loadContent(theme, content).detail == "trackColours");
    }
}

TEST_CASE("A theme file in version 1 sets the background and the selection colours",
          "[app][theme]") {
    Theme theme;
    REQUIRE(loadTheme(shippedTheme("neutral-dark"), theme).problem == ConfigProblem::none);

    const ConfigError error =
        loadText(theme, R"({ "version": 1, "colours": { "background": "#323E44",
                                        "accent": "#1a2FBF", "textOnAccent": "#FFFFFF" } })");

    CHECK(error.problem == ConfigProblem::none);
    CHECK(theme.colours.background == juce::Colour(0xff323e44));
    CHECK(theme.colours.selectionSurface == juce::Colour(0xff1a2fbf));
    CHECK(theme.colours.selectionText == juce::Colours::white);
    CHECK(theme.colours.panel == juce::Colour(0xff1b1c21));
    CHECK(theme.type.textFamily == "Space Grotesk");
}

TEST_CASE("A theme file in version 1 with an invalid colour leaves the theme unchanged",
          "[app][theme]") {
    Theme theme;
    theme.colours.background = juce::Colours::green;

    const ConfigError error =
        loadText(theme, R"({ "version": 1, "colours": { "background": "#323E44", "accent": "#1A2FB",
                                        "textOnAccent": "#FFFFFF" } })");

    CHECK(error.problem == ConfigProblem::invalidValue);
    CHECK(error.detail == "colours.accent");
    CHECK(theme.colours.background == juce::Colours::green);
}

TEST_CASE("A theme file in version 2 keeps the values new in version 3", "[app][theme]") {
    Theme theme;
    theme.controls.stripFaderHeight = 7;
    theme.controls.meter.segment = 7;
    theme.controls.sidebar.width = 7;
    theme.icons.size = 7;
    const juce::var content = shippedContent("console");
    content.getDynamicObject()->setProperty("version", 2);
    content.getDynamicObject()->removeProperty("icons");
    removeValue(content, "controls", "meter");
    removeValue(content, "controls", "sidebar");

    REQUIRE(loadContent(theme, content).problem == ConfigProblem::none);
    CHECK(
        theme.colours.background ==
        juce::Colour::fromString("ff" + content["colours"]["background"].toString().substring(1)));
    CHECK(theme.controls.stripFaderHeight == 7);
    CHECK(theme.controls.meter.segment == 7);
    CHECK(theme.controls.sidebar.width == 7);
    CHECK(theme.icons.size == 7);
}

TEST_CASE("A theme file of a newer version is rejected", "[app][theme]") {
    Theme theme;
    const ConfigError error = loadText(theme, R"({ "version": 4 })");

    CHECK(error.problem == ConfigProblem::newerVersion);
}

TEST_CASE("The start theme is the default theme file", "[app][theme]") {
    const ThemeFolder themes;
    const juce::File defaultFile = themes.addShipped("neutral-dark");
    std::ignore = themes.addShipped("console");

    Theme theme;
    std::vector<ThemeFailure> failures;
    CHECK(loadStartTheme(defaultFile, theme, failures) == defaultFile);
    CHECK(failures.empty());
    CHECK(theme.colours.background == juce::Colour(0xff16171b));
}

TEST_CASE("Without the default theme the start theme is the first other one that loads",
          "[app][theme]") {
    const ThemeFolder themes;
    const juce::File defaultFile = themes.add("neutral-dark", "{");
    const juce::File broken = themes.add("a-broken", R"({ "version": 2 })");
    const juce::File console = themes.addShipped("console");

    Theme theme;
    std::vector<ThemeFailure> failures;
    CHECK(loadStartTheme(defaultFile, theme, failures) == console);
    REQUIRE(failures.size() == 2);
    CHECK(failures[0].file == defaultFile);
    CHECK(failures[0].error.problem == ConfigProblem::invalidJson);
    CHECK(failures[1].file == broken);
    CHECK(failures[1].error.problem == ConfigProblem::invalidValue);
    CHECK(theme.colours.background == juce::Colour(0xff1a2fbf));
}

TEST_CASE("Without a theme that loads the start theme leaves the theme unchanged", "[app][theme]") {
    const ThemeFolder themes;
    const juce::File defaultFile = themes.add("neutral-dark", "{");

    Theme theme;
    theme.colours.background = juce::Colours::green;
    std::vector<ThemeFailure> failures;
    CHECK(loadStartTheme(defaultFile, theme, failures) == juce::File());
    CHECK(failures.size() == 1);
    CHECK(theme.colours.background == juce::Colours::green);
}

} // namespace daw::test
