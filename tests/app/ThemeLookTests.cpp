// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Theme.h"
#include "app/ThemeLook.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

TEST_CASE("The fader track runs along the whole travel", "[app][look]") {
    const juce::ScopedJuceInitialiser_GUI gui;
    Theme theme;
    REQUIRE(
        loadTheme(juce::File(DAW_CONFIG_DIRECTORY).getChildFile("themes/neutral-dark.json"), theme)
            .problem == ConfigProblem::none);
    ThemeLook look(theme);
    juce::Slider fader(juce::Slider::LinearVertical, juce::Slider::NoTextBox);
    fader.setLookAndFeel(&look);
    fader.setRange(0.0, 1.0);
    fader.setValue(1.0, juce::dontSendNotification);
    fader.setBounds(0, 0, 40, 200);

    const juce::Image image = fader.createComponentSnapshot(fader.getLocalBounds());
    for (const double value : {0.1, 0.4, 0.7}) {
        const int y = juce::roundToInt(fader.getPositionOfValue(value));
        CHECK(image.getPixelAt(fader.getWidth() / 2, y) == theme.colours.line);
    }
}

} // namespace daw::test
