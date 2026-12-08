// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/ShippedFiles.h"

namespace daw {

namespace {

juce::File resourcesFolder() {
    return juce::File::getSpecialLocation(juce::File::currentApplicationFile)
        .getChildFile("Contents/Resources");
}

} // namespace

juce::File shippedConfigFolder() { return resourcesFolder().getChildFile("config"); }

juce::File shippedFontFolder() { return resourcesFolder().getChildFile("fonts"); }

juce::File shippedIconFolder() { return resourcesFolder().getChildFile("icons"); }

} // namespace daw
