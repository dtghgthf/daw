// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ConfigFile.h"

#include <juce_core/juce_core.h>

#include <map>

namespace daw {

inline constexpr int newestLanguageVersion = 1;

// The user-visible texts of one language file. A file has two sections: "texts" holds our own
// texts by id, "juce" holds JUCE's built-in texts, keyed by JUCE's English original.
class Language {
public:
    // On error the language stays as it was.
    [[nodiscard]] ConfigError load(const juce::File& file);

    // Returns the id itself if the language has no text for it, so that a missing text shows
    // which one is missing.
    [[nodiscard]] juce::String text(const juce::String& id) const;

    // The "juce" section in the file format of juce::LocalisedStrings, which reaches every text
    // JUCE passes through TRANS().
    [[nodiscard]] juce::String juceTranslations() const;

private:
    std::map<juce::String, juce::String> texts;
    std::map<juce::String, juce::String> juceTexts;
};

// The message for a config file that couldn't be loaded, in the given language. If the language
// has no text for it, for example because the language file itself is broken, the message is the
// text's id with the file and the detail, so that the problem can still be found.
[[nodiscard]] juce::String describeConfigError(const Language& language, const juce::File& file,
                                               const ConfigError& error);

} // namespace daw
