// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace daw {

// The largest values the engine accepts from devices and plugins. Larger values are lowered to
// them, so that a faulty value can't make a render plan reserve memory without bound.

// Per node, and per direction for the hardware nodes.
inline constexpr int channelLimit = 1024;
// Longer device blocks still play: the render plan renders them in parts.
inline constexpr int blockSizeLimit = 8192;

} // namespace daw
