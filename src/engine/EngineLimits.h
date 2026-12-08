// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace daw {

// The largest values the engine accepts from devices and plugins. Larger values are lowered to
// them, so that a faulty value can't make a render plan reserve memory without bound.

// Per node, and per direction for the hardware nodes.
inline constexpr int channelLimit = 1024;
// Longer device blocks still play: the render plan renders them in parts.
inline constexpr int blockSizeLimit = 8192;

// The longest level ramp in samples: one second at 192 kHz.
inline constexpr int rampLengthLimit = 192000;
// The highest level of a connection or a channel strip's fader as a linear factor, +10 dB.
inline constexpr float levelLimit = 3.16227766f;

// The level of both sides of a mono channel strip panned to the centre, as a linear factor: from
// −6 dB, where the two levels add up to 1, to −3 dB, where their powers add up to about 1.
inline constexpr float quietestPanCentre = 0.5f;
inline constexpr float loudestPanCentre = 0.70794578f;

} // namespace daw
