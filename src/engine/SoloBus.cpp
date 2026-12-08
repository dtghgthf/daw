// SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/SoloBus.h"

#include <algorithm>
#include <cstddef>
#include <map>

namespace daw {

SoloBus::SoloBus(Graph& graphToEdit, float panCentre, SoloMode mode)
    : graph(&graphToEdit), bus(std::make_shared<ChannelStrip>(2, panCentre)),
      busNode(graph->addNode(bus)), current(mode) {}

NodeId SoloBus::node() const { return busNode; }

ChannelStrip& SoloBus::strip() { return *bus; }

SoloMode SoloBus::mode() const { return current; }

GraphResult SoloBus::setMode(SoloMode newMode) {
    if (newMode == current)
        return GraphResult::ok;

    std::erase_if(soloed, [this](const auto& entry) { return !isSoloed(entry.first); });
    if (soloed.empty()) {
        current = newMode;
        return GraphResult::ok;
    }

    // The edits can't fail: a soloed strip exists, its taps were taken from it, and only solos
    // connect to the bus.
    for (const auto& [stripNode, taps] : soloed) {
        if (const GraphResult result = disconnect(stripNode, sources(taps, current));
            result != GraphResult::ok) {
            return result;
        }
        if (const GraphResult result = connect(stripNode, sources(taps, newMode));
            result != GraphResult::ok) {
            return result;
        }
    }

    const GraphResult result = graph->commit();
    if (result == GraphResult::ok)
        current = newMode;
    return result;
}

GraphResult SoloBus::solo(NodeId stripNode, const ChannelStrip& strip) {
    if (isSoloed(stripNode))
        return GraphResult::ok;

    const bool mono = strip.numInputChannels() == 1;
    const Taps taps{
        .preFader = {ChannelStrip::preFaderOutput(0), ChannelStrip::preFaderOutput(mono ? 0 : 1)},
        .postFader = {strip.postFaderOutput(0), strip.postFaderOutput(1)}};

    if (const GraphResult result = connect(stripNode, sources(taps, current));
        result != GraphResult::ok) {
        return result;
    }
    // The first solo fades over from the main mix in the same commit.
    if (!hasSolo()) {
        if (const GraphResult result = connectMainMix(false); result != GraphResult::ok)
            return result;
    }

    const GraphResult result = graph->commit();
    if (result == GraphResult::ok)
        soloed.insert_or_assign(stripNode, taps);
    return result;
}

GraphResult SoloBus::unsolo(NodeId stripNode) {
    const auto found = soloed.find(stripNode);
    if (found == soloed.end())
        return GraphResult::ok;
    if (!isSoloed(stripNode)) {
        soloed.erase(found);
        return GraphResult::ok;
    }

    if (const GraphResult result = disconnect(stripNode, sources(found->second, current));
        result != GraphResult::ok) {
        return result;
    }
    if (!othersSoloed(stripNode)) {
        if (const GraphResult result = connectMainMix(true); result != GraphResult::ok)
            return result;
    }

    const GraphResult result = graph->commit();
    if (result == GraphResult::ok)
        soloed.erase(found);
    return result;
}

bool SoloBus::hasSolo() const {
    return std::ranges::any_of(soloed, [this](const auto& entry) { return isSoloed(entry.first); });
}

bool SoloBus::othersSoloed(NodeId stripNode) const {
    return std::ranges::any_of(soloed, [this, stripNode](const auto& entry) {
        return entry.first != stripNode && isSoloed(entry.first);
    });
}

GraphResult SoloBus::clear() {
    std::erase_if(soloed, [this](const auto& entry) { return !isSoloed(entry.first); });
    if (soloed.empty() && playsMainMix())
        return GraphResult::ok;

    for (const auto& [stripNode, taps] : soloed) {
        if (const GraphResult result = disconnect(stripNode, sources(taps, current));
            result != GraphResult::ok) {
            return result;
        }
    }
    if (const GraphResult result = connectMainMix(true); result != GraphResult::ok)
        return result;

    const GraphResult result = graph->commit();
    if (result == GraphResult::ok)
        soloed.clear();
    return result;
}

GraphResult SoloBus::playMainMix(NodeId mainNode, const ChannelStrip& mainStrip) {
    const bool solo = hasSolo();
    if (!solo) {
        if (const GraphResult result = connectMainMix(false); result != GraphResult::ok)
            return result;
    }

    const std::optional<MainMix> previous = mainMix;
    mainMix = MainMix{.node = mainNode,
                      .channels = {mainStrip.postFaderOutput(0), mainStrip.postFaderOutput(1)}};
    if (!solo) {
        if (const GraphResult result = connectMainMix(true); result != GraphResult::ok) {
            mainMix = previous;
            return result;
        }
    }

    const GraphResult result = graph->commit();
    if (result != GraphResult::ok)
        mainMix = previous;
    return result;
}

GraphResult SoloBus::connectMainMix(bool connected) {
    if (!mainMix)
        return GraphResult::ok;
    // A side may already be as asked, as after the last soloed strip was removed from the graph.
    for (std::size_t side = 0; side < mainMix->channels.size(); ++side) {
        const OutputChannel source{.node = mainMix->node, .channel = mainMix->channels.at(side)};
        const InputChannel destination{.node = busNode, .channel = static_cast<int>(side)};
        if (graph->isConnected(source, destination) == connected)
            continue;
        if (const GraphResult result = connected ? graph->connect(source, destination)
                                                 : graph->disconnect(source, destination);
            result != GraphResult::ok) {
            return result;
        }
    }
    return GraphResult::ok;
}

bool SoloBus::playsMainMix() const {
    if (!mainMix)
        return true;
    for (std::size_t side = 0; side < mainMix->channels.size(); ++side) {
        if (!graph->isConnected({.node = mainMix->node, .channel = mainMix->channels.at(side)},
                                {.node = busNode, .channel = static_cast<int>(side)}))
            return false;
    }
    return true;
}

bool SoloBus::isSoloed(NodeId stripNode) const {
    const auto found = soloed.find(stripNode);
    return found != soloed.end() &&
           graph->isConnected({.node = stripNode, .channel = sources(found->second, current)[0]},
                              {.node = busNode, .channel = 0});
}

const std::array<int, 2>& SoloBus::sources(const Taps& taps, SoloMode soloMode) {
    return soloMode == SoloMode::preFader ? taps.preFader : taps.postFader;
}

GraphResult SoloBus::connect(NodeId stripNode, const std::array<int, 2>& sourceChannels) {
    for (std::size_t side = 0; side < sourceChannels.size(); ++side) {
        if (const GraphResult result =
                graph->connect({.node = stripNode, .channel = sourceChannels.at(side)},
                               {.node = busNode, .channel = static_cast<int>(side)});
            result != GraphResult::ok) {
            return result;
        }
    }
    return GraphResult::ok;
}

GraphResult SoloBus::disconnect(NodeId stripNode, const std::array<int, 2>& sourceChannels) {
    for (std::size_t side = 0; side < sourceChannels.size(); ++side) {
        if (const GraphResult result =
                graph->disconnect({.node = stripNode, .channel = sourceChannels.at(side)},
                                  {.node = busNode, .channel = static_cast<int>(side)});
            result != GraphResult::ok) {
            return result;
        }
    }
    return GraphResult::ok;
}

} // namespace daw
