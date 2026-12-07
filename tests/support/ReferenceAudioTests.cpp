// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioComparison.h"
#include "ReferenceAudio.h"
#include "TestSignals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

namespace daw::test {

namespace {

constexpr double sampleRate = 48000.0;

// A directory that only this test writes to. It is deleted with everything in it at the end.
class ScratchDirectory {
public:
    ScratchDirectory() = default;
    ~ScratchDirectory() { root.deleteRecursively(); }

    ScratchDirectory(const ScratchDirectory&) = delete;
    ScratchDirectory& operator=(const ScratchDirectory&) = delete;
    ScratchDirectory(ScratchDirectory&&) = delete;
    ScratchDirectory& operator=(ScratchDirectory&&) = delete;

    [[nodiscard]] ReferenceDirectories directories() const {
        return {.references = root.getChildFile("references"),
                .failures = root.getChildFile("failures")};
    }

private:
    juce::File root = juce::File::getSpecialLocation(juce::File::tempDirectory)
                          .getNonexistentChildFile("daw-reference-test", {}, false);
};

} // namespace

TEST_CASE("A missing reference fails and names the update switch", "[reference-audio]") {
    const ScratchDirectory scratch;

    const auto check =
        checkAgainstReference(makeTestSignal(2, 256), sampleRate, "missing", scratch.directories(),
                              defaultTolerance, ReferenceMode::compare);

    CHECK_FALSE(check.passed);
    CHECK_THAT(check.message, Catch::Matchers::ContainsSubstring("DAW_UPDATE_REFERENCES=1"));
}

TEST_CASE("A written reference reads back without any loss", "[reference-audio]") {
    const ScratchDirectory scratch;
    const auto signal = makeTestSignal(2, 256);

    REQUIRE(checkAgainstReference(signal, sampleRate, "roundtrip", scratch.directories(),
                                  defaultTolerance, ReferenceMode::update)
                .passed);

    const auto check = checkAgainstReference(signal, sampleRate, "roundtrip", scratch.directories(),
                                             0.0f, ReferenceMode::compare);

    CHECK(check.passed);
}

TEST_CASE("A deviating render fails and leaves the render and the difference to listen to",
          "[reference-audio]") {
    const ScratchDirectory scratch;
    const auto signal = makeTestSignal(2, 256);
    REQUIRE(checkAgainstReference(signal, sampleRate, "deviation", scratch.directories(),
                                  defaultTolerance, ReferenceMode::update)
                .passed);

    auto deviating = signal;
    deviating.setSample(0, 100, deviating.getSample(0, 100) + 0.01f);
    const auto check =
        checkAgainstReference(deviating, sampleRate, "deviation", scratch.directories(),
                              defaultTolerance, ReferenceMode::compare);

    CHECK_FALSE(check.passed);
    CHECK(scratch.directories().failures.getChildFile("deviation.actual.wav").existsAsFile());
    CHECK(scratch.directories().failures.getChildFile("deviation.diff.wav").existsAsFile());
}

TEST_CASE("A render with another channel count fails and leaves no difference file",
          "[reference-audio]") {
    const ScratchDirectory scratch;
    REQUIRE(checkAgainstReference(makeTestSignal(2, 256), sampleRate, "channels",
                                  scratch.directories(), defaultTolerance, ReferenceMode::update)
                .passed);

    const auto check =
        checkAgainstReference(makeTestSignal(1, 256), sampleRate, "channels", scratch.directories(),
                              defaultTolerance, ReferenceMode::compare);

    CHECK_FALSE(check.passed);
    CHECK(scratch.directories().failures.getChildFile("channels.actual.wav").existsAsFile());
    CHECK_FALSE(scratch.directories().failures.getChildFile("channels.diff.wav").existsAsFile());
}

TEST_CASE("A render at another sample rate fails", "[reference-audio]") {
    const ScratchDirectory scratch;
    const auto signal = makeTestSignal(2, 256);
    REQUIRE(checkAgainstReference(signal, sampleRate, "rate", scratch.directories(),
                                  defaultTolerance, ReferenceMode::update)
                .passed);

    const auto check = checkAgainstReference(signal, 44100.0, "rate", scratch.directories(),
                                             defaultTolerance, ReferenceMode::compare);

    CHECK_FALSE(check.passed);
    CHECK_THAT(check.message, Catch::Matchers::ContainsSubstring("sample rate"));
}

} // namespace daw::test
