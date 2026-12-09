// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace daw {

// The texts of the mixer's values, written as docs/style-guide.md asks: negative numbers with the
// minus sign, compact ranges with a hyphen.

// The hardware input of a mono track, "In 3", or the pair of a stereo track, "In 3-4". Inputs
// count from 0, their names from 1.
[[nodiscard]] juce::String inputText(const Language& language, int firstInput, int channels);

// Hardware outputs in rising order: "No output", "Out 1", a pair of neighbours as "Out 1-2", or a
// list such as "Out 1, Out 4".
[[nodiscard]] juce::String outputsText(const Language& language, const std::vector<int>& outputs);

// From −1 (left) to 1 (right) in hundredths: "L35", "C" or "R25".
[[nodiscard]] juce::String panText(const Language& language, double pan);

// The name of a new bus, "Bus 1", with the lowest number that none of names has.
[[nodiscard]] juce::String newBusName(const Language& language, const juce::StringArray& names);

// A fader level with one decimal and its sign, such as "−4.5" or "+3.0"; minus infinity is "−∞".
[[nodiscard]] juce::String levelText(const Language& language, double decibels);

} // namespace daw
