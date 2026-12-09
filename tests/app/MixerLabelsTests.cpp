// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ConfigFile.h"
#include "app/Language.h"
#include "app/MixerLabels.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_test_macros.hpp>

#include <limits>

namespace daw::test {

namespace {

juce::String minus() { return juce::String::charToString(0x2212); }

Language english() {
    Language language;
    REQUIRE(
        language.load(juce::File(DAW_CONFIG_DIRECTORY).getChildFile("languages/en.json")).problem ==
        ConfigProblem::none);
    return language;
}

} // namespace

TEST_CASE("An input reads as a number or a pair from 1", "[app][mixer]") {
    const Language language = english();
    CHECK(inputText(language, 0, 1) == "In 1");
    CHECK(inputText(language, 2, 2) == "In 3-4");
}

TEST_CASE("Outputs read as none, one, a pair or a list", "[app][mixer]") {
    const Language language = english();
    CHECK(outputsText(language, {}) == "No output");
    CHECK(outputsText(language, {4}) == "Out 5");
    CHECK(outputsText(language, {0, 1}) == "Out 1-2");
    CHECK(outputsText(language, {0, 3}) == "Out 1, Out 4");
    CHECK(outputsText(language, {0, 1, 2}) == "Out 1, Out 2, Out 3");
}

TEST_CASE("Pan reads as a side and hundredths, or the centre", "[app][mixer]") {
    const Language language = english();
    CHECK(panText(language, -0.35) == "L35");
    CHECK(panText(language, 0.25) == "R25");
    CHECK(panText(language, 0.004) == "C");
    CHECK(panText(language, -1.0) == "L100");
}

TEST_CASE("A new bus takes the lowest number no bus is named with", "[app][mixer]") {
    const Language language = english();

    CHECK(newBusName(language, {}) == "Bus 1");
    CHECK(newBusName(language, {"Bus 1", "Bus 2"}) == "Bus 3");
    CHECK(newBusName(language, {"Bus 2", "Wedge"}) == "Bus 1");
    CHECK(newBusName(language, {"Bus 1", "Bus 3"}) == "Bus 2");
}

TEST_CASE("A level reads with one decimal, its sign and the minus sign", "[app][mixer]") {
    const Language language = english();
    CHECK(levelText(language, -4.54) == minus() + "4.5");
    CHECK(levelText(language, 3.0) == "+3.0");
    CHECK(levelText(language, 0.04) == "0.0");
    CHECK(levelText(language, -0.04) == "0.0");
    CHECK(levelText(language, -std::numeric_limits<double>::infinity()) ==
          minus() + juce::String::charToString(0x221E));
}

} // namespace daw::test
