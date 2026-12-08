// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/SettingsWindow.h"

#include "app/DeviceSettings.h"

#include <memory>

namespace daw {

namespace {

// The first size of the window, in pixels.
constexpr int initialWidth = 560;
constexpr int initialHeight = 640;

} // namespace

SettingsWindow::SettingsWindow(AudioEngine& engine, const Language& language, const Theme& theme)
    : juce::DocumentWindow(language.text("settings.title"), theme.colours.background,
                           juce::DocumentWindow::closeButton),
      currentTheme(&theme) {
    setUsingNativeTitleBar(true);
    // setContentOwned takes ownership.
    setContentOwned(std::make_unique<DeviceSettings>(engine, language, theme).release(), false);
    setResizable(true, false);
    centreWithSize(initialWidth, initialHeight);
}

void SettingsWindow::themeChanged() {
    setBackgroundColour(currentTheme->colours.background);
    if (auto* content = dynamic_cast<DeviceSettings*>(getContentComponent())) {
        content->updateLayout();
        content->sendLookAndFeelChange();
    }
}

void SettingsWindow::closeButtonPressed() { setVisible(false); }

} // namespace daw
