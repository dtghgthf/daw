// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// The window of the settings, opened from the application menu. It holds the device settings.
// Closing it hides it.
class SettingsWindow final : public juce::DocumentWindow {
public:
    // The window keeps a reference to theme.
    SettingsWindow(AudioEngine& engine, const Language& language, const Theme& theme);

    // Redraws the window with the theme that the theme passed to the constructor now holds.
    void themeChanged();

    void closeButtonPressed() override;

private:
    const Theme* currentTheme;
};

} // namespace daw
