// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ReferenceAudio.h"

#include "AudioComparison.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <format>
#include <memory>
#include <optional>

namespace daw::test {

namespace {

struct WavFile {
    juce::AudioBuffer<float> audio;
    double sampleRate = 0.0;
};

bool writeWav(const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate) {
    // FileOutputStream appends to existing files, so an old file has to go first.
    if (file.getParentDirectory().createDirectory().failed() || !file.deleteFile())
        return false;

    auto fileStream = std::make_unique<juce::FileOutputStream>(file);
    if (!fileStream->openedOk())
        return false;

    std::unique_ptr<juce::OutputStream> stream = std::move(fileStream);
    const auto options =
        juce::AudioFormatWriterOptions{}
            .withSampleRate(sampleRate)
            .withNumChannels(audio.getNumChannels())
            .withBitsPerSample(32)
            .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);

    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatWriter> writer = format.createWriterFor(stream, options);

    return writer != nullptr &&
           writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()) && writer->flush();
}

std::optional<WavFile> readWav(const juce::File& file) {
    auto stream = std::make_unique<juce::FileInputStream>(file);
    if (!stream->openedOk())
        return std::nullopt;

    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader(
        format.createReaderFor(stream.release(), true));
    if (reader == nullptr)
        return std::nullopt;

    WavFile wav;
    wav.sampleRate = reader->sampleRate;
    wav.audio.setSize(static_cast<int>(reader->numChannels),
                      static_cast<int>(reader->lengthInSamples));

    if (!reader->read(&wav.audio, 0, wav.audio.getNumSamples(), 0, true, true))
        return std::nullopt;

    return wav;
}

std::string writeFailureFiles(const juce::AudioBuffer<float>& reference,
                              const juce::AudioBuffer<float>& rendered, double sampleRate,
                              const juce::String& name, const juce::File& directory) {
    const juce::File actualFile = directory.getChildFile(name + ".actual.wav");
    const std::string actualPath = actualFile.getFullPathName().toStdString();

    if (!writeWav(actualFile, rendered, sampleRate))
        return "could not write " + actualPath;

    if (reference.getNumChannels() != rendered.getNumChannels() ||
        reference.getNumSamples() != rendered.getNumSamples())
        return "wrote " + actualPath;

    juce::AudioBuffer<float> difference(rendered);
    for (int channel = 0; channel < difference.getNumChannels(); ++channel)
        difference.addFrom(channel, 0, reference, channel, 0, difference.getNumSamples(), -1.0f);

    const juce::File differenceFile = directory.getChildFile(name + ".diff.wav");
    const std::string differencePath = differenceFile.getFullPathName().toStdString();

    if (!writeWav(differenceFile, difference, sampleRate))
        return "wrote " + actualPath + "; could not write " + differencePath;

    return "wrote " + actualPath + " and " + differencePath;
}

} // namespace

ReferenceMode referenceModeFromEnvironment() {
    return juce::SystemStats::getEnvironmentVariable("DAW_UPDATE_REFERENCES", {}) == "1"
               ? ReferenceMode::update
               : ReferenceMode::compare;
}

ReferenceDirectories defaultReferenceDirectories() {
    return {.references = juce::File(DAW_REFERENCE_DIRECTORY),
            .failures = juce::File(DAW_RENDER_FAILURE_DIRECTORY)};
}

ReferenceCheck checkAgainstReference(const juce::AudioBuffer<float>& rendered, double sampleRate,
                                     const juce::String& name,
                                     const ReferenceDirectories& directories, float tolerance,
                                     ReferenceMode mode) {
    const juce::File referenceFile = directories.references.getChildFile(name + ".wav");
    const std::string referencePath = referenceFile.getFullPathName().toStdString();

    if (mode == ReferenceMode::update) {
        if (!writeWav(referenceFile, rendered, sampleRate))
            return {.passed = false, .message = "could not write " + referencePath};

        return {.passed = true, .message = "updated " + referencePath};
    }

    if (!referenceFile.existsAsFile()) {
        return {.passed = false,
                .message = std::format("missing reference {}; run the test with "
                                       "DAW_UPDATE_REFERENCES=1 to create it",
                                       referencePath)};
    }

    const std::optional<WavFile> reference = readWav(referenceFile);
    if (!reference)
        return {.passed = false, .message = "could not read " + referencePath};

    if (!juce::exactlyEqual(reference->sampleRate, sampleRate)) {
        return {.passed = false,
                .message = std::format("reference {} has sample rate {}, render has {}",
                                       referencePath, reference->sampleRate, sampleRate)};
    }

    const AudioComparison comparison = compareAudio(reference->audio, rendered, tolerance);
    if (comparison.matches)
        return {.passed = true, .message = comparison.description};

    return {.passed = false,
            .message = comparison.description + "; " +
                       writeFailureFiles(reference->audio, rendered, sampleRate, name,
                                         directories.failures)};
}

} // namespace daw::test
