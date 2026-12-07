// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <string>

namespace daw::test {

enum class ReferenceMode { compare, update };

// DAW_UPDATE_REFERENCES=1 makes render tests rewrite their references instead of comparing.
ReferenceMode referenceModeFromEnvironment();

struct ReferenceDirectories {
    juce::File references;
    // Receives <name>.actual.wav and <name>.diff.wav when a comparison fails.
    juce::File failures;
};

// The references checked into tests/references. Failed comparisons are written to
// tests/render-failures in the build directory.
ReferenceDirectories defaultReferenceDirectories();

struct ReferenceCheck {
    bool passed = false;
    std::string message;
};

// Compares a render with the 32-bit float WAV <references>/<name>.wav. In update mode the render
// is written as the new reference instead.
ReferenceCheck checkAgainstReference(const juce::AudioBuffer<float>& rendered, double sampleRate,
                                     const juce::String& name,
                                     const ReferenceDirectories& directories, float tolerance,
                                     ReferenceMode mode);

} // namespace daw::test
