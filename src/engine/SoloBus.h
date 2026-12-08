// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/ChannelStrip.h"
#include "engine/Graph.h"
#include "engine/GraphModel.h"

#include <array>
#include <map>
#include <memory>

namespace daw {

enum class SoloMode {
    // Listening before the fader (PFL), from the tap before the fader.
    preFader,
    // Listening after the fader (AFL), from the tap after fader, mute and pan.
    postFader,
};

// The solo bus: a stereo channel strip that every soloed strip feeds, from its tap before or after
// the fader. Several solos are summed, and the main mix doesn't change.
//
// A solo is a pair of connections at level 1 from a strip's tap to the left and right input of the
// bus; a mono strip's tap before the fader feeds both. Switching a solo or the mode fades over the
// ramp length of the connections. Only solos connect to the inputs of the bus, and the bus feeds
// hardware outputs only, so that no solo can form a cycle. The fader of the bus is the listening
// level.
//
// All methods run on the control thread of the graph, and every change commits at once.
class SoloBus final {
public:
    // Adds the bus, a stereo channel strip with the pan law's panCentre (ChannelStrip), to the
    // graph with its next commit. graph must outlive the solo bus.
    SoloBus(Graph& graph, float panCentre, SoloMode mode);

    // A copy would edit the same bus.
    SoloBus(const SoloBus&) = delete;
    SoloBus& operator=(const SoloBus&) = delete;
    SoloBus(SoloBus&&) = delete;
    SoloBus& operator=(SoloBus&&) = delete;
    ~SoloBus() = default;

    [[nodiscard]] NodeId node() const;
    // The bus's fader, mute, pan and meters.
    [[nodiscard]] ChannelStrip& strip();

    [[nodiscard]] SoloMode mode() const;
    // Fades every solo over to the tap of the new mode. If the commit fails, the mode stays.
    [[nodiscard]] GraphResult setMode(SoloMode newMode);

    // stripNode must be the id of strip in the graph. Soloing a soloed strip changes nothing.
    [[nodiscard]] GraphResult solo(NodeId stripNode, const ChannelStrip& strip);
    // Unsoloing a strip that isn't soloed changes nothing.
    [[nodiscard]] GraphResult unsolo(NodeId stripNode);
    // A strip removed from the graph is no longer soloed.
    [[nodiscard]] bool isSoloed(NodeId stripNode) const;

private:
    // The output channels of a strip that feed the left and right input of the bus, for each mode.
    struct Taps {
        std::array<int, 2> preFader{};
        std::array<int, 2> postFader{};
    };

    [[nodiscard]] static const std::array<int, 2>& sources(const Taps& taps, SoloMode soloMode);
    [[nodiscard]] GraphResult connect(NodeId stripNode, const std::array<int, 2>& sourceChannels);
    [[nodiscard]] GraphResult disconnect(NodeId stripNode,
                                         const std::array<int, 2>& sourceChannels);

    Graph* graph;
    std::shared_ptr<ChannelStrip> bus;
    NodeId busNode;
    SoloMode current;
    // Every strip soloed since it was last unsoloed. One that was removed from the graph meanwhile
    // stays until unsolo() or setMode().
    std::map<NodeId, Taps> soloed;
};

} // namespace daw
