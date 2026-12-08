// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Typefaces.h"

#include <array>
#include <cstdlib>
#include <limits>
#include <utility>

namespace daw {

namespace {

// The standard OpenType weight classes and their usual style names.
struct NamedWeight {
    const char* style;
    int weight;
};

constexpr std::array<NamedWeight, 9> namedWeights{{{.style = "Thin", .weight = 100},
                                                   {.style = "ExtraLight", .weight = 200},
                                                   {.style = "Light", .weight = 300},
                                                   {.style = "Regular", .weight = 400},
                                                   {.style = "Medium", .weight = 500},
                                                   {.style = "SemiBold", .weight = 600},
                                                   {.style = "Bold", .weight = 700},
                                                   {.style = "ExtraBold", .weight = 800},
                                                   {.style = "Black", .weight = 900}}};

} // namespace

juce::Array<juce::File> Typefaces::load(const juce::File& folder) {
    juce::Array<juce::File> failed;
    for (const juce::File& file : folder.findChildFiles(juce::File::findFiles, false, "*.otf")) {
        juce::MemoryBlock data;
        juce::Typeface::Ptr typeface;
        if (file.loadFileAsData(data))
            typeface = juce::Typeface::createSystemTypefaceFor(data.getData(), data.getSize());
        if (typeface != nullptr)
            typefaces.push_back(std::move(typeface));
        else
            failed.add(file);
    }
    return failed;
}

bool isTypefaceAvailable(const juce::String& family) {
    return !juce::Font::findAllTypefaceStyles(family).isEmpty();
}

juce::String closestStyle(const juce::String& family, int weight) {
    const juce::StringArray styles = juce::Font::findAllTypefaceStyles(family);
    juce::String closest = styles[0];
    int closestDistance = std::numeric_limits<int>::max();
    for (const NamedWeight& named : namedWeights) {
        if (const int distance = std::abs(named.weight - weight);
            styles.contains(named.style) && distance < closestDistance) {
            closest = named.style;
            closestDistance = distance;
        }
    }
    return closest;
}

ConfigError replaceMissingTypefaces(ThemeType& type, const ThemeType& shipped) {
    juce::StringArray replaced;
    if (!isTypefaceAvailable(type.textFamily)) {
        type.textFamily = shipped.textFamily;
        replaced.add("type.textFamily");
    }
    if (!isTypefaceAvailable(type.valueFamily)) {
        type.valueFamily = shipped.valueFamily;
        replaced.add("type.valueFamily");
    }
    if (replaced.isEmpty())
        return {};
    return {.problem = ConfigProblem::missingTypeface, .detail = replaced.joinIntoString(", ")};
}

} // namespace daw
