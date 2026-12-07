// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace daw {

// The folder with the config files that ship with the application, laid out like `config/` in the
// repository.
[[nodiscard]] juce::File shippedConfigFolder();

} // namespace daw
