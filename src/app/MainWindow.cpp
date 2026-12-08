// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MainWindow.h"

#include "app/RoutingMatrix.h"

#include <memory>

namespace daw {

namespace {

// The first size of the window, in pixels.
constexpr int initialWidth = 1100;
constexpr int initialHeight = 700;

class MainComponent final : public juce::Component {
public:
    MainComponent(AudioEngine& engine, const Mixer& mixer, const Language& language,
                  const Theme& theme, const FaderBehaviour& fader)
        : matrix(engine, mixer, language, theme, fader) {
        matrixView.setViewedComponent(&matrix, false);
        addAndMakeVisible(matrixView);
        setSize(initialWidth, initialHeight);
    }

    void themeChanged() {
        matrix.updateLayout();
        sendLookAndFeelChange();
    }

    void resized() override { matrixView.setBounds(getLocalBounds()); }

private:
    RoutingMatrix matrix;
    juce::Viewport matrixView;
    juce::TooltipWindow tooltips{this};
};

} // namespace

MainWindow::MainWindow(const juce::String& title, AudioEngine& engine, const Mixer& mixer,
                       const Language& language, const Theme& theme, const FaderBehaviour& fader)
    : juce::DocumentWindow(title,
                           juce::LookAndFeel::getDefaultLookAndFeel().findColour(
                               juce::ResizableWindow::backgroundColourId),
                           juce::DocumentWindow::allButtons),
      currentTheme(&theme) {
    setUsingNativeTitleBar(true);
    // setContentOwned takes ownership.
    setContentOwned(
        std::make_unique<MainComponent>(engine, mixer, language, theme, fader).release(), true);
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
