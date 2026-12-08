// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainWindow.h"

#include "app/RoutingMatrix.h"
#include "engine/EngineLimits.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

namespace daw {

namespace {

// Layout of the development build, in pixels.
constexpr int deviceSettingsWidth = 420;
constexpr int initialWidth = 1100;
constexpr int initialHeight = 700;

class MainComponent final : public juce::Component {
public:
    MainComponent(AudioEngine& engine, const Language& language, const Theme& theme,
                  const FaderBehaviour& fader)
        // Mono channels, no MIDI, all settings visible.
        : deviceSettings(engine.devices(), 0, channelLimit, 0, channelLimit, false, false, false,
                         false),
          matrix(engine, language, theme, fader) {
        addAndMakeVisible(deviceSettings);
        matrixView.setViewedComponent(&matrix, false);
        addAndMakeVisible(matrixView);
        setSize(initialWidth, initialHeight);
    }

    void themeChanged() {
        matrix.updateLayout();
        sendLookAndFeelChange();
    }

    void resized() override {
        juce::Rectangle<int> bounds = getLocalBounds();
        deviceSettings.setBounds(bounds.removeFromLeft(deviceSettingsWidth));
        matrixView.setBounds(bounds);
    }

private:
    juce::AudioDeviceSelectorComponent deviceSettings;
    RoutingMatrix matrix;
    juce::Viewport matrixView;
    juce::TooltipWindow tooltips{this};
};

} // namespace

MainWindow::MainWindow(const juce::String& title, AudioEngine& engine, const Language& language,
                       const Theme& theme, const FaderBehaviour& fader)
    : juce::DocumentWindow(title,
                           juce::LookAndFeel::getDefaultLookAndFeel().findColour(
                               juce::ResizableWindow::backgroundColourId),
                           juce::DocumentWindow::allButtons),
      currentTheme(&theme) {
    setUsingNativeTitleBar(true);
    // setContentOwned takes ownership.
    setContentOwned(std::make_unique<MainComponent>(engine, language, theme, fader).release(),
                    true);
    setResizable(true, true);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

void MainWindow::themeChanged() {
    setBackgroundColour(currentTheme->colours.background);
    if (auto* content = dynamic_cast<MainComponent*>(getContentComponent()))
        content->themeChanged();
}

void MainWindow::closeButtonPressed() {
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

} // namespace daw
