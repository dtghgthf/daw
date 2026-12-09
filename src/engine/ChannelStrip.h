// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/LevelRamp.h"
#include "engine/Node.h"

#include <array>
#include <atomic>
#include <span>

namespace daw {

// A channel strip of the mixer, with a fader, mute, pan and meters. Buses and the master use it
// too.
//
// Its output channels are two taps. First the tap before the fader, a copy of the input with one
// channel per input channel. Then the tap after fader, mute and pan, always left and right: a mono
// strip pans its channel between them, a stereo strip uses pan as a balance. Sends and solo are
// connections from either tap. Mute acts after the tap before the fader, so that sends taken there
// and listening there go on while the strip is muted.
//
// Fader, mute and pan ramp over the graph's ramp length. Every output channel has a meter: the
// highest magnitude since the control thread last took it, and whether a sample went above 1
// (0 dBFS).
//
// The constructor and all other methods except process() run on the control thread.
class ChannelStrip final : public Node {
public:
    // numChannels is kept between 1 (mono) and 2 (stereo). panCentre is the level of both sides of
    // a mono strip panned to the centre, as a linear factor kept between quietestPanCentre and
    // loudestPanCentre (EngineLimits.h). The strip starts at fader level 1 (0 dB), not muted and
    // panned to the centre.
    ChannelStrip(int numChannels, float panCentre);

    // The output channel of the tap before the fader for an input channel.
    [[nodiscard]] static int preFaderOutput(int inputChannel);
    // The output channel of the tap after the fader: side 0 is left, 1 is right.
    [[nodiscard]] int postFaderOutput(int side) const;

    // The fader level as a linear factor. Values outside 0 to levelLimit are moved to the nearest
    // limit, and NaN becomes 0.
    void setFader(float level);
    void setMute(bool mute);
    // From −1 (left) to 1 (right). Values outside are moved to the nearest limit; NaN is centre.
    void setPan(float position);
    // The levels of the left and right side that a pan position gives along the strip's pan law,
    // without fader and mute: a mono strip pans, a stereo strip balances. Values are kept as
    // setPan keeps them. The control thread uses it for connections that pan like the strip.
    [[nodiscard]] std::array<float, 2> panLevels(float position) const;

    // The highest magnitude at the output channel since the last call, then starts again from 0.
    // 0 for a channel the strip doesn't have.
    [[nodiscard]] float takePeak(int outputChannel);
    // Whether a sample at the output channel went above 1 since the last resetClip().
    [[nodiscard]] bool hasClipped(int outputChannel) const;
    void resetClip(int outputChannel);

    void process(std::span<const float* const> inputs, std::span<float* const> outputs,
                 int numSamples, int rampLength) noexcept [[clang::nonblocking]] override;

private:
    class Meter {
    public:
        // Audio thread.
        void measure(const float* samples, int numSamples) noexcept [[clang::nonblocking]];

        // Control thread.
        [[nodiscard]] float takePeak();
        [[nodiscard]] bool hasClipped() const;
        void resetClip();

    private:
        static_assert(std::atomic<float>::is_always_lock_free);
        static_assert(std::atomic<bool>::is_always_lock_free);

        std::atomic<float> peak{0.0f};
        std::atomic<bool> clipped{false};
    };

    // Sets the targets of both sides from fader, mute and pan.
    void updateLevels();
    [[nodiscard]] Meter* meter(int outputChannel);

    // Used by the control thread only.
    float fader = 1.0f;
    bool muted = false;
    float pan = 0.0f;
    // The pan law: a mono side's level is cos(angle)^panExponent, so that the centre has panCentre.
    float panCentre;
    float panExponent;

    // The levels of the left and right side after the fader.
    std::array<LevelRamp, 2> sides;
    // One per output channel; a stereo strip has the most, two per tap.
    std::array<Meter, 4> meters;
};

} // namespace daw
