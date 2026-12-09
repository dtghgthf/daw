// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainWindow.h"

#include "app/MixerView.h"

#include <memory>

namespace daw {

namespace {

// The first size of the window, in pixels.
constexpr int initialWidth = 1100;
constexpr int initialHeight = 700;

} // namespace

MainWindow::MainWindow(const juce::String& title, AudioEngine& engine, Mixer& mixer,
                       const Language& language, const Theme& theme, const ControlsConfig& controls,
                       const Icons& icons, const ShortcutsConfig& shortcuts,
                       juce::ApplicationCommandManager& commands, bool showSoloBus, bool fixBuses)
    : juce::DocumentWindow(title,
                           juce::LookAndFeel::getDefaultLookAndFeel().findColour(
                               juce::ResizableWindow::backgroundColourId),
                           juce::DocumentWindow::allButtons),
      currentTheme(&theme) {
    setUsingNativeTitleBar(true);
    auto view = std::make_unique<MixerView>(engine, mixer, language, theme, controls, icons,
                                            shortcuts, commands, showSoloBus, fixBuses);
    commands.registerAllCommandsForTarget(view.get());
    view->setSize(initialWidth, initialHeight);
    // setContentOwned takes ownership.
    setContentOwned(view.release(), true);
    setResizable(true, true);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

void MainWindow::themeChanged() {
    setBackgroundColour(currentTheme->colours.background);
    if (auto* content = dynamic_cast<MixerView*>(getContentComponent()))
        content->themeChanged();
}

void MainWindow::closeButtonPressed() {
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

} // namespace daw
