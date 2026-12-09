// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MixerLabels.h"

#include <cmath>

namespace daw {

namespace {

constexpr juce::juce_wchar minusSign = 0x2212;

} // namespace

juce::String inputText(const Language& language, int firstInput, int channels) {
    if (channels == 2) {
        return language.text("mixer.inputPair")
            .replace("{first}", juce::String(firstInput + 1))
            .replace("{second}", juce::String(firstInput + 2));
    }
    return language.text("mixer.input").replace("{number}", juce::String(firstInput + 1));
}

juce::String outputsText(const Language& language, const std::vector<int>& outputs) {
    if (outputs.empty())
        return language.text("mixer.noOutput");
    if (outputs.size() == 2 && outputs[1] == outputs[0] + 1) {
        return language.text("mixer.outputPair")
            .replace("{first}", juce::String(outputs[0] + 1))
            .replace("{second}", juce::String(outputs[1] + 1));
    }
    juce::StringArray names;
    for (const int output : outputs)
        names.add(language.text("mixer.output").replace("{number}", juce::String(output + 1)));
    return names.joinIntoString(", ");
}

juce::String panText(const Language& language, double pan) {
    const auto amount = static_cast<int>(std::lround(std::abs(pan) * 100.0));
    if (amount == 0)
        return language.text("mixer.panCentre");
    return language.text(pan < 0.0 ? "mixer.panLeft" : "mixer.panRight")
        .replace("{amount}", juce::String(amount));
}

juce::String levelText(const Language& language, double decibels) {
    if (std::isinf(decibels) && decibels < 0.0)
        return language.text("mixer.silent");
    const auto tenths = std::lround(decibels * 10.0);
    juce::String number(static_cast<double>(std::abs(tenths)) / 10.0, 1);
    if (tenths == 0)
        return number;
    return (tenths < 0 ? juce::String::charToString(minusSign) : juce::String("+")) + number;
}

juce::String newBusName(const Language& language, const juce::StringArray& names) {
    const auto withNumber = [&language](int number) {
        return language.text("mixer.newBus").replace("{number}", juce::String(number));
    };
    int number = 1;
    while (names.contains(withNumber(number)))
        ++number;
    return withNumber(number);
}

} // namespace daw
