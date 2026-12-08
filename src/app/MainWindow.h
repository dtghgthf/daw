// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw {

// The window of the development build: the device settings next to the routing matrix.
class MainWindow final : public juce::DocumentWindow {
public:
    MainWindow(const juce::String& title, AudioEngine& engine, const Language& language,
               const Theme& theme, const FaderBehaviour& fader);

    void closeButtonPressed() override;
};

} // namespace daw
