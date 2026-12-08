// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace daw {

// The folder with the config files that ship with the application, laid out like `config/` in the
// repository.
[[nodiscard]] juce::File shippedConfigFolder();

// The folder with the typefaces that ship with the application, like `resources/fonts/` in the
// repository.
[[nodiscard]] juce::File shippedFontFolder();

// The folder with the icons that ship with the application, like `resources/icons/` in the
// repository.
[[nodiscard]] juce::File shippedIconFolder();

} // namespace daw
