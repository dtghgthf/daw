// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Language.h"

#include <optional>
#include <utility>

namespace daw {

namespace {

// The section as a map, or nothing if it isn't an object of strings. invalidPath names the first
// value that isn't a string.
std::optional<std::map<juce::String, juce::String>>
readSection(const juce::var& content, const juce::String& name, juce::String& invalidPath) {
    const juce::DynamicObject* const section = content[juce::Identifier(name)].getDynamicObject();
    if (section == nullptr) {
        invalidPath = name;
        return std::nullopt;
    }

    std::map<juce::String, juce::String> result;
    for (const juce::NamedValueSet::NamedValue& entry : section->getProperties()) {
        if (!entry.value.isString()) {
            invalidPath = name + "." + entry.name.toString();
            return std::nullopt;
        }
        result[entry.name.toString()] = entry.value.toString();
    }
    return result;
}

// Escapes a text for a quoted string in a juce::LocalisedStrings file.
juce::String escapeForJuce(const juce::String& text) {
    return text.replace("\"", "\\\"").replace("\n", "\\n").replace("\t", "\\t");
}

juce::String problemId(ConfigProblem problem) {
    switch (problem) {
    case ConfigProblem::none:
        return {};
    case ConfigProblem::cannotRead:
        return "config.cannotRead";
    case ConfigProblem::invalidJson:
        return "config.invalidJson";
    case ConfigProblem::notAnObject:
        return "config.notAnObject";
    case ConfigProblem::invalidVersion:
        return "config.invalidVersion";
    case ConfigProblem::newerVersion:
        return "config.newerVersion";
    case ConfigProblem::invalidValue:
        return "config.invalidValue";
    case ConfigProblem::missingTypeface:
        return "config.missingTypeface";
    }
    return {};
}

} // namespace

ConfigError Language::load(const juce::File& file) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestLanguageVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    juce::String invalidPath;
    auto newTexts = readSection(content, "texts", invalidPath);
    auto newJuceTexts = readSection(content, "juce", invalidPath);
    if (!newTexts || !newJuceTexts)
        return {.problem = ConfigProblem::invalidValue, .detail = invalidPath};

    texts = std::move(*newTexts);
    juceTexts = std::move(*newJuceTexts);
    return {};
}

juce::String Language::text(const juce::String& id) const {
    const auto found = texts.find(id);
    return found != texts.end() ? found->second : id;
}

juce::String Language::juceTranslations() const {
    juce::String result;
    for (const auto& [original, translation] : juceTexts)
        result << "\"" << escapeForJuce(original) << "\" = \"" << escapeForJuce(translation)
               << "\"\n";
    return result;
}

juce::String describeConfigError(const Language& language, const juce::File& file,
                                 const ConfigError& error) {
    const juce::String id = problemId(error.problem);
    const juce::String text = language.text(id);
    if (text == id) {
        juce::String message = id + ": " + file.getFullPathName();
        if (error.detail.isNotEmpty())
            message << " (" << error.detail << ")";
        return message;
    }

    return text.replace("{file}", file.getFullPathName()).replace("{detail}", error.detail);
}

} // namespace daw
