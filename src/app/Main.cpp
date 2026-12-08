// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AudioEngine.h"
#include "app/ConfigFile.h"
#include "app/ControlsConfig.h"
#include "app/EngineConfig.h"
#include "app/Language.h"
#include "app/MainWindow.h"
#include "app/Theme.h"
#include "app/Typefaces.h"
#include "platform/ShippedFiles.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace daw {

namespace {

// JUCE's dark colour scheme with the theme's surfaces and selection colours in place of JUCE's own.
juce::LookAndFeel_V4::ColourScheme colourScheme(const ThemeColours& colours) {
    using UIColour = juce::LookAndFeel_V4::ColourScheme::UIColour;
    juce::LookAndFeel_V4::ColourScheme scheme = juce::LookAndFeel_V4::getDarkColourScheme();
    scheme.setUIColour(UIColour::windowBackground, colours.background);
    scheme.setUIColour(UIColour::menuBackground, colours.menu);
    scheme.setUIColour(UIColour::defaultFill, colours.selectionSurface);
    scheme.setUIColour(UIColour::highlightedFill, colours.selectionSurface);
    scheme.setUIColour(UIColour::highlightedText, colours.selectionText);
    return scheme;
}

class Application final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }

    void initialise([[maybe_unused]] const juce::String& commandLine) override {
        juce::StringArray problems;
        const juce::File config = shippedConfigFolder();

        const juce::File languageFile = config.getChildFile("languages/en.json");
        if (const ConfigError error = language.load(languageFile);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, languageFile, error));
        }
        // setCurrentMappings takes ownership.
        juce::LocalisedStrings::setCurrentMappings(
            std::make_unique<juce::LocalisedStrings>(language.juceTranslations(), false).release());

        for (const juce::File& file : typefaces.load(shippedFontFolder()))
            problems.add(
                language.text("typeface.cannotLoad").replace("{file}", file.getFullPathName()));

        // Until a theme file is loaded, JUCE's own colours apply.
        using UIColour = juce::LookAndFeel_V4::ColourScheme::UIColour;
        const juce::LookAndFeel_V4::ColourScheme jucesScheme =
            juce::LookAndFeel_V4::getDarkColourScheme();
        theme.colours.background = jucesScheme.getUIColour(UIColour::windowBackground);
        theme.colours.menu = jucesScheme.getUIColour(UIColour::menuBackground);
        theme.colours.selectionSurface = jucesScheme.getUIColour(UIColour::defaultFill);
        theme.colours.selectionText = jucesScheme.getUIColour(UIColour::highlightedText);
        const juce::File themeFile = config.getChildFile("themes/neutral-dark.json");
        if (const ConfigError error = loadTheme(themeFile, theme);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, themeFile, error));
        }
        lookAndFeel.setColourScheme(colourScheme(theme.colours));
        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);

        // Until an engine config file is loaded, levels switch without a ramp.
        EngineConfig engineConfig;
        const juce::File engineFile = config.getChildFile("engine/default.json");
        if (const ConfigError error = loadEngineConfig(engineFile, engineConfig);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, engineFile, error));
        }

        const juce::File controlsFile = config.getChildFile("controls/default.json");
        if (const ConfigError error = loadControlsConfig(controlsFile, controls);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, controlsFile, error));
        }

        engine = std::make_unique<AudioEngine>(engineConfig);
        if (const juce::String error = engine->openDefaultDevice(); error.isNotEmpty())
            problems.add(language.text("device.openFailed").replace("{detail}", error));

        window = std::make_unique<MainWindow>(getApplicationName(), *engine, language, theme);

        if (!problems.isEmpty()) {
            juce::NativeMessageBox::showForOptionsAsync(
                juce::MessageBoxOptions()
                    .withIconType(juce::MessageBoxIconType::WarningIcon)
                    .withTitle(getApplicationName())
                    .withMessage(problems.joinIntoString("\n\n"))
                    .withButton(language.text("message.close"), 0),
                nullptr);
        }
    }

    void shutdown() override {
        window = nullptr;
        engine = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        juce::LocalisedStrings::setCurrentMappings(nullptr);
    }

    void systemRequestedQuit() override { quit(); }

private:
    Language language;
    Typefaces typefaces;
    Theme theme;
    ControlsConfig controls;
    juce::LookAndFeel_V4 lookAndFeel;
    std::unique_ptr<AudioEngine> engine;
    std::unique_ptr<MainWindow> window;
};

} // namespace
} // namespace daw

START_JUCE_APPLICATION(daw::Application)
