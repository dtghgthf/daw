// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Language.h"
#include "app/Mixer.h"
#include "app/Theme.h"
#include "app/ThemeSettings.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

enum class SettingsPage {
    device,
    channels,
    routing,
    shortcuts,
    theme,
};

// The window of all settings: a sidebar with the pages, sub-pages indented under the name of their
// area, and the chosen page beside it. Closing it hides it.
class SettingsWindow final : public juce::DocumentWindow {
public:
    // The window keeps references to everything passed in. themeFolder holds the theme files the
    // theme page offers; chooseTheme is asked to switch to one.
    SettingsWindow(AudioEngine& engine, const Mixer& mixer, const Language& language,
                   const Theme& theme, const FaderBehaviour& fader,
                   const juce::ApplicationCommandManager& commands, const juce::File& themeFolder,
                   ThemeSettings::ThemeChoice chooseTheme);

    void showPage(SettingsPage page);
    // The theme page marks this file as the current theme.
    void setCurrentTheme(const juce::File& file);

    // Redraws the window with the theme that the theme passed to the constructor now holds.
    void themeChanged();

    void closeButtonPressed() override;

private:
    const Theme* currentTheme;
};

} // namespace daw
