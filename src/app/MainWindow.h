// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Language.h"
#include "app/Mixer.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// The window of the development build: the routing matrix.
class MainWindow final : public juce::DocumentWindow {
public:
    // The window keeps a reference to theme.
    MainWindow(const juce::String& title, AudioEngine& engine, const Mixer& mixer,
               const Language& language, const Theme& theme, const FaderBehaviour& fader);

    // Redraws the window with the theme that the theme passed to the constructor now holds.
    void themeChanged();

    void closeButtonPressed() override;

private:
    const Theme* currentTheme;
};

} // namespace daw
