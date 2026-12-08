// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "engine/ChannelStrip.h"
#include "engine/Graph.h"
#include "engine/GraphModel.h"

#include <array>
#include <map>
#include <memory>
#include <optional>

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
// ramp length of the connections. While no strip is soloed, the bus can play the main mix, like
// the headphone output of a console: the tap after the fader of the main strip feeds it, and the
// first solo fades over from it. Only solos and the main mix connect to the inputs of the bus, and
// the bus feeds hardware outputs only, so that no solo can form a cycle. The fader of the bus is
// the listening level.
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
    // A strip removed from the graph is no longer soloed. Removing the last soloed strip leaves
    // the bus silent instead of playing the main mix until clear() or the next solo and unsolo, so
    // a strip is unsoloed before it is removed.
    [[nodiscard]] bool isSoloed(NodeId stripNode) const;
    // Whether any strip is soloed.
    [[nodiscard]] bool hasSolo() const;
    // Unsolos every strip in one commit.
    [[nodiscard]] GraphResult clear();

    // While no strip is soloed, the tap after the fader of mainStrip feeds the bus. mainNode must
    // be the id of mainStrip in the graph. Choosing another main strip replaces the first.
    [[nodiscard]] GraphResult playMainMix(NodeId mainNode, const ChannelStrip& mainStrip);

private:
    // The output channels of a strip that feed the left and right input of the bus, for each mode.
    struct Taps {
        std::array<int, 2> preFader{};
        std::array<int, 2> postFader{};
    };

    // The tap after the fader of the main strip, for the left and the right input of the bus.
    struct MainMix {
        NodeId node;
        std::array<int, 2> channels{};
    };

    [[nodiscard]] static const std::array<int, 2>& sources(const Taps& taps, SoloMode soloMode);
    // Whether a strip other than stripNode is soloed.
    [[nodiscard]] bool othersSoloed(NodeId stripNode) const;
    // Connects or disconnects the main mix, if there is one. Doesn't commit.
    [[nodiscard]] GraphResult connectMainMix(bool connected);
    // Whether both sides of the main mix feed the bus, or there is no main mix.
    [[nodiscard]] bool playsMainMix() const;
    [[nodiscard]] GraphResult connect(NodeId stripNode, const std::array<int, 2>& sourceChannels);
    [[nodiscard]] GraphResult disconnect(NodeId stripNode,
                                         const std::array<int, 2>& sourceChannels);

    Graph* graph;
    std::shared_ptr<ChannelStrip> bus;
    NodeId busNode;
    SoloMode current;
    std::optional<MainMix> mainMix;
    // Every strip soloed since it was last unsoloed. One that was removed from the graph meanwhile
    // stays until unsolo() or setMode().
    std::map<NodeId, Taps> soloed;
};

} // namespace daw
