// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/ShippedFiles.h"

namespace daw {

juce::File shippedConfigFolder() {
    return juce::File::getSpecialLocation(juce::File::currentApplicationFile)
        .getChildFile("Contents/Resources/config");
}

} // namespace daw
