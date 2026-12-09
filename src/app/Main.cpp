// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Actions.h"
#include "app/AudioEngine.h"
#include "app/ConfigFile.h"
#include "app/ControlsConfig.h"
#include "app/EngineConfig.h"
#include "app/Icons.h"
#include "app/Language.h"
#include "app/MainMenu.h"
#include "app/MainWindow.h"
#include "app/Mixer.h"
#include "app/MixerConfig.h"
#include "app/SettingsWindow.h"
#include "app/Theme.h"
#include "app/ThemeLook.h"
#include "app/Typefaces.h"
#include "platform/AudioDeviceTypes.h"
#include "platform/MenuBar.h"
#include "platform/ShippedFiles.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace daw {

namespace {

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
        for (const juce::File& file : icons.load(shippedIconFolder()))
            problems.add(
                language.text("icon.cannotLoad").replace("{file}", file.getFullPathName()));

        // Until a shortcuts config file is loaded, no action has a key.
        const juce::File shortcutsFile = config.getChildFile("shortcuts/default.json");
        if (const ConfigError error = loadShortcutsConfig(shortcutsFile, shortcuts);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, shortcutsFile, error));
        }
        commands.registerAllCommandsForTarget(this);

        // Until a theme file is loaded, JUCE's own look applies. The default theme also fills a
        // theme file in version 1 and stands in for a typeface that isn't available.
        themeFolder = config.getChildFile("themes");
        menu = std::make_unique<MainMenu>(language, commands);
        std::vector<ThemeFailure> themeFailures;
        const juce::File startTheme = loadStartTheme(themeFolder.getChildFile("neutral-dark.json"),
                                                     defaultTheme, themeFailures);
        for (const ThemeFailure& failure : themeFailures)
            problems.add(describeConfigError(language, failure.file, failure.error));
        if (startTheme != juce::File()) {
            theme = defaultTheme;
            applyTheme();
            themeFile = startTheme;
        }
        setMenuBar(menu.get(), menu->applicationMenu());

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

        // Until a mixer config file is loaded, every strip starts at 0 dB.
        MixerConfig mixerConfig;
        const juce::File mixerFile = config.getChildFile("mixer/default.json");
        if (const ConfigError error = loadMixerConfig(mixerFile, mixerConfig);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, mixerFile, error));
        }

        engine = std::make_unique<AudioEngine>(engineConfig, createAudioDeviceTypes(),
                                               [this](DeviceEvent event) { deviceEvent(event); });
        mixer = std::make_unique<Mixer>(
            engine->audioGraph(),
            juce::Decibels::decibelsToGain(static_cast<float>(engineConfig.panLawDecibels)),
            mixerConfig);
        if (engine->openDefaultDevice() == DeviceStatus::failed)
            problems.add(
                language.text("device.openFailed").replace("{detail}", engine->devices().error()));

        window = std::make_unique<MainWindow>(getApplicationName(), *engine, *mixer, language,
                                              theme, controls, icons, shortcuts, commands,
                                              mixerConfig.soloBusVisible, mixerConfig.busesAtRight);
        window->addKeyListener(commands.getKeyMappings());

        showProblems(problems);
    }

    void shutdown() override {
        setMenuBar(nullptr, {});
        settingsWindow = nullptr;
        window = nullptr;
        mixer = nullptr;
        engine = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        juce::LocalisedStrings::setCurrentMappings(nullptr);
    }

    void systemRequestedQuit() override { quit(); }

    // The actions of the application. JUCE's own, such as quit, stay with the platform's menu.
    void getAllCommands(juce::Array<juce::CommandID>& ids) override {
        for (const Action action : {Action::appSettings, Action::viewRouting, Action::viewTheme})
            ids.add(static_cast<juce::CommandID>(action));
    }

    void getCommandInfo(juce::CommandID id, juce::ApplicationCommandInfo& info) override {
        info = commandInfo(static_cast<Action>(id), language, shortcuts);
    }

    bool perform(const InvocationInfo& info) override {
        switch (static_cast<Action>(info.commandID)) {
        case Action::appSettings:
            showSettings(std::nullopt);
            return true;
        case Action::viewRouting:
            showSettings(SettingsPage::routing);
            return true;
        case Action::viewTheme:
            showSettings(SettingsPage::theme);
            return true;
        // The mixer view performs these.
        case Action::trackAdd:
        case Action::busAdd:
        case Action::stripRename:
        case Action::stripDelete:
        case Action::mixerShowSoloBus:
        case Action::mixerFixBuses:
            return false;
        }
        return false;
    }

private:
    // A theme that can't be loaded leaves the current one active.
    void chooseTheme(const juce::File& file) {
        Theme chosen = defaultTheme;
        if (const ConfigError error = loadTheme(file, chosen);
            error.problem != ConfigProblem::none) {
            showProblems({describeConfigError(language, file, error)});
            return;
        }
        juce::StringArray problems;
        if (const ConfigError error = replaceMissingTypefaces(chosen.type, defaultTheme.type);
            error.problem != ConfigProblem::none) {
            problems.add(describeConfigError(language, file, error));
        }
        theme = std::move(chosen);
        themeFile = file;
        applyTheme();
        if (settingsWindow != nullptr)
            settingsWindow->setCurrentTheme(file);
        showProblems(problems);
    }

    // Settings… keeps the page shown last.
    void showSettings(std::optional<SettingsPage> page) {
        if (settingsWindow == nullptr) {
            settingsWindow = std::make_unique<SettingsWindow>(
                *engine, *mixer, language, theme, controls.fader, commands, themeFolder,
                [this](const juce::File& file) { chooseTheme(file); });
            settingsWindow->setCurrentTheme(themeFile);
            settingsWindow->addKeyListener(commands.getKeyMappings());
        }
        if (page.has_value())
            settingsWindow->showPage(*page);
        settingsWindow->setVisible(true);
        settingsWindow->toFront(true);
    }

    // A message about a device that was lost or opened again; the settings show the rest.
    void deviceEvent(DeviceEvent event) {
        AudioDevice& device = engine->devices();
        if (event == DeviceEvent::lost) {
            showProblems({language.text("device.lost")
                              .replace("{device}", device.missingDevices().joinIntoString(", "))});
        } else if (event == DeviceEvent::reopened && device.status() == DeviceStatus::open) {
            const DeviceChoice choice = device.choice();
            juce::StringArray names{choice.input, choice.output};
            names.removeEmptyStrings();
            names.removeDuplicates(false);
            showProblems(
                {language.text("device.reopened").replace("{device}", names.joinIntoString(", "))});
        } else if (event == DeviceEvent::reopened && device.status() == DeviceStatus::failed) {
            showProblems({language.text("device.openFailed").replace("{detail}", device.error())});
        }
    }

    void applyTheme() {
        if (look == nullptr) {
            look = std::make_unique<ThemeLook>(theme);
            juce::LookAndFeel::setDefaultLookAndFeel(look.get());
        } else {
            look->setTheme(theme);
        }
        if (window != nullptr)
            window->themeChanged();
        if (settingsWindow != nullptr)
            settingsWindow->themeChanged();
    }

    void showProblems(const juce::StringArray& problems) {
        if (problems.isEmpty())
            return;
        juce::NativeMessageBox::showForOptionsAsync(
            juce::MessageBoxOptions()
                .withIconType(juce::MessageBoxIconType::WarningIcon)
                .withTitle(getApplicationName())
                .withMessage(problems.joinIntoString("\n\n"))
                .withButton(language.text("message.close"), 0),
            nullptr);
    }

    Language language;
    Typefaces typefaces;
    Icons icons;
    Theme defaultTheme;
    juce::File themeFolder;
    // The file of the current theme, or a File without a path before the first theme is loaded.
    juce::File themeFile;
    Theme theme;
    ControlsConfig controls;
    ShortcutsConfig shortcuts;
    juce::ApplicationCommandManager commands;
    std::unique_ptr<ThemeLook> look;
    std::unique_ptr<MainMenu> menu;
    std::unique_ptr<AudioEngine> engine;
    std::unique_ptr<Mixer> mixer;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<SettingsWindow> settingsWindow;
};

} // namespace
} // namespace daw

START_JUCE_APPLICATION(daw::Application)
