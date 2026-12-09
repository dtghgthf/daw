// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/ChannelStrip.h"

#include "engine/EngineLimits.h"
#include "engine/SampleOperations.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace daw {

namespace {

int stripChannels(int numChannels) { return std::clamp(numChannels, 1, 2); }

float limitedOrZero(float value, float minimum, float maximum) {
    return std::isnan(value) ? 0.0f : std::clamp(value, minimum, maximum);
}

} // namespace

ChannelStrip::ChannelStrip(int numChannels, float panCentreLevel)
    : Node(stripChannels(numChannels), stripChannels(numChannels) + 2),
      panCentre(std::isnan(panCentreLevel)
                    ? loudestPanCentre
                    : std::clamp(panCentreLevel, quietestPanCentre, loudestPanCentre)),
      // cos(π/4) is √½, so √½^panExponent = panCentre.
      panExponent(-2.0f * std::log2(panCentre)) {
    updateLevels();
}

int ChannelStrip::preFaderOutput(int inputChannel) { return inputChannel; }

int ChannelStrip::postFaderOutput(int side) const { return numInputChannels() + side; }

void ChannelStrip::setFader(float level) {
    fader = limitedOrZero(level, 0.0f, levelLimit);
    updateLevels();
}

void ChannelStrip::setMute(bool mute) {
    muted = mute;
    updateLevels();
}

void ChannelStrip::setPan(float position) {
    pan = limitedOrZero(position, -1.0f, 1.0f);
    updateLevels();
}

std::array<float, 2> ChannelStrip::panLevels(float position) const {
    const float kept = limitedOrZero(position, -1.0f, 1.0f);
    // The angle runs from 0 (left) to π/2 (right).
    const double angle = (static_cast<double>(kept) + 1.0) * std::numbers::pi / 4.0;
    const auto law = [this](double sideLevel) {
        return static_cast<float>(std::pow(sideLevel, static_cast<double>(panExponent)));
    };
    float left = law(std::cos(angle));
    float right = law(std::sin(angle));

    // A balance keeps the side the pan moves towards at 1 and lowers the other one along the pan
    // law, scaled so that it starts at 1 in the centre.
    if (numInputChannels() == 2) {
        left = kept <= 0.0f ? 1.0f : left / panCentre;
        right = kept >= 0.0f ? 1.0f : right / panCentre;
    }
    return {left, right};
}

void ChannelStrip::updateLevels() {
    const std::array<float, 2> levels = panLevels(pan);
    const float level = muted ? 0.0f : fader;
    sides[0].setTarget(level * levels[0]);
    sides[1].setTarget(level * levels[1]);
}

ChannelStrip::Meter* ChannelStrip::meter(int outputChannel) {
    if (outputChannel < 0 || outputChannel >= numOutputChannels())
        return nullptr;
    return &meters.at(static_cast<std::size_t>(outputChannel));
}

float ChannelStrip::takePeak(int outputChannel) {
    Meter* const found = meter(outputChannel);
    return found == nullptr ? 0.0f : found->takePeak();
}

bool ChannelStrip::hasClipped(int outputChannel) const {
    if (outputChannel < 0 || outputChannel >= numOutputChannels())
        return false;
    return meters.at(static_cast<std::size_t>(outputChannel)).hasClipped();
}

void ChannelStrip::resetClip(int outputChannel) {
    if (Meter* const found = meter(outputChannel); found != nullptr)
        found->resetClip();
}

float ChannelStrip::Meter::takePeak() { return peak.exchange(0.0f, std::memory_order_relaxed); }

bool ChannelStrip::Meter::hasClipped() const { return clipped.load(std::memory_order_relaxed); }

void ChannelStrip::Meter::resetClip() { clipped.store(false, std::memory_order_relaxed); }

void ChannelStrip::Meter::measure(const float* samples, int numSamples) noexcept
    [[clang::nonblocking]] {
    const float blockPeak = peakMagnitude(samples, numSamples);
    if (blockPeak > 1.0f)
        clipped.store(true, std::memory_order_relaxed);

    // Raises the peak unless it is already higher. Only a take by the control thread or a spurious
    // failure repeats the loop, so it ends after a few rounds at most.
    float previous = peak.load(std::memory_order_relaxed);
    bool raised = blockPeak <= previous;
    while (!raised) {
        raised = peak.compare_exchange_weak(previous, blockPeak, std::memory_order_relaxed) ||
                 blockPeak <= previous;
    }
}

void ChannelStrip::process(std::span<const float* const> inputs, std::span<float* const> outputs,
                           int numSamples, int rampLength) noexcept [[clang::nonblocking]] {
    const std::size_t numChannels = inputs.size();
    for (std::size_t channel = 0; channel < numChannels; ++channel)
        copySamples(outputs[channel], inputs[channel], numSamples);

    std::size_t side = 0;
    for (LevelRamp& level : sides) {
        float* const destination = outputs[numChannels + side];
        clearSamples(destination, numSamples);
        level.addScaled(destination, inputs[numChannels == 1 ? 0 : side], numSamples, rampLength);
        ++side;
    }

    // outputs has at most as many channels as meters.
    const std::span<Meter> channelMeters(meters.data(), outputs.size());
    for (std::size_t channel = 0; channel < outputs.size(); ++channel)
        channelMeters[channel].measure(outputs[channel], numSamples);
}

} // namespace daw
