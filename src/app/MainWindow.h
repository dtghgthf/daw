// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Actions.h"
#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Icons.h"
#include "app/Language.h"
#include "app/Mixer.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// The main window: the mixer. It registers the actions of the mixer with commands.
class MainWindow final : public juce::DocumentWindow {
public:
    // The window keeps references to everything passed in. showSoloBus is whether the mixer shows
    // the solo bus at the start, and fixBuses whether its buses stay at the right edge.
    MainWindow(const juce::String& title, AudioEngine& engine, Mixer& mixer,
               const Language& language, const Theme& theme, const ControlsConfig& controls,
               const Icons& icons, const ShortcutsConfig& shortcuts,
               juce::ApplicationCommandManager& commands, bool showSoloBus, bool fixBuses);

    // Redraws the window with the theme that the theme passed to the constructor now holds.
    void themeChanged();

    void closeButtonPressed() override;

private:
    const Theme* currentTheme;
};

} // namespace daw
