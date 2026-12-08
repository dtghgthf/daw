// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Icons.h"
#include "app/Theme.h"

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>

#include <catch2/catch_test_macros.hpp>

namespace daw::test {

namespace {

constexpr ThemeIcons look{.size = 16, .stroke = 2.0f};

// The icon drawn in white on a transparent 24 px square.
juce::Image drawn(const Icons& icons, const juce::String& name) {
    constexpr int side = 24;
    juce::Image image(juce::Image::ARGB, side, side, true);
    juce::Graphics g(image);
    g.setColour(juce::Colours::white);
    icons.draw(g, name, image.getBounds().toFloat(), look);
    return image;
}

bool isDrawn(const juce::Image& image, int x, int y) {
    return image.getPixelAt(x, y).getAlpha() > 0;
}

} // namespace

TEST_CASE("The shipped icons load", "[app][icons]") {
    Icons icons;
    CHECK(icons.load(juce::File(DAW_ICON_DIRECTORY)).isEmpty());

    const juce::Image plus = drawn(icons, "plus");
    // The 16 px icon sits centred in the 24 px square: its lines cross at the centre and end
    // inside the icon's square.
    CHECK(isDrawn(plus, 12, 12));
    CHECK(isDrawn(plus, 12, 6));
    CHECK(isDrawn(plus, 17, 12));
    CHECK(!isDrawn(plus, 12, 2));
    CHECK(!isDrawn(plus, 6, 6));
}

TEST_CASE("An icon that isn't loaded draws nothing", "[app][icons]") {
    const Icons icons;
    const juce::Image image = drawn(icons, "plus");

    CHECK(!isDrawn(image, 12, 12));
}

TEST_CASE("An icon file with other elements than paths isn't loaded", "[app][icons]") {
    const juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getNonexistentChildFile("icons", "");
    REQUIRE(folder.createDirectory());
    const juce::File circle = folder.getChildFile("circle.svg");
    REQUIRE(circle.replaceWithText(
        R"(<svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="10" /></svg>)"));
    const juce::File broken = folder.getChildFile("broken.svg");
    REQUIRE(broken.replaceWithText("<svg"));

    Icons icons;
    const juce::Array<juce::File> failed = icons.load(folder);
    folder.deleteRecursively();

    CHECK(failed.size() == 2);
    CHECK(failed.contains(circle));
    CHECK(failed.contains(broken));
    CHECK(!isDrawn(drawn(icons, "circle"), 12, 2));
}

} // namespace daw::test
