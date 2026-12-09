// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Mixer.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace daw {

namespace {

// The mixer checks hardware inputs and, with canFeed, every connection between strips before it
// edits. Only hardware inputs feed tracks, and the master and the solo bus feed hardware outputs
// only, so no edit of the mixer can fail, and no commit can find a cycle.
void expectOk([[maybe_unused]] GraphResult result) { jassert(result == GraphResult::ok); }

constexpr double silence = -std::numeric_limits<double>::infinity();

// Minus infinity, or NaN, which a send treats the same.
bool isSilence(double decibels) { return !(decibels > std::numeric_limits<double>::lowest()); }

float gain(double decibels) {
    return juce::Decibels::decibelsToGain(static_cast<float>(decibels),
                                          -std::numeric_limits<float>::infinity());
}

void apply(const MixerStrip& mix) {
    mix.strip->setFader(gain(mix.faderDecibels));
    mix.strip->setPan(static_cast<float>(mix.pan));
    mix.strip->setMute(mix.muted);
}

// A strip at 0 dB, centred and not muted, added to the graph with its next commit.
MixerStrip addedStrip(Graph& graph, int channels, float panCentre) {
    auto strip = std::make_shared<ChannelStrip>(channels, panCentre);
    const NodeId node = graph.addNode(strip);
    return {.strip = std::move(strip),
            .node = node,
            .faderDecibels = 0.0,
            .pan = 0.0,
            .muted = false,
            .output = std::nullopt,
            .sendDecibels = {},
            .sendPans = {}};
}

} // namespace

Mixer::Mixer(Graph& graphToEdit, float panLaw, const MixerConfig& config)
    : graph(&graphToEdit), panCentre(panLaw), master(addedStrip(graphToEdit, 2, panLaw)),
      solo(graphToEdit, panLaw, config.soloMode),
      soloOutputs{OutputChannel{.node = solo.node(), .channel = solo.strip().postFaderOutput(0)},
                  OutputChannel{.node = solo.node(), .channel = solo.strip().postFaderOutput(1)}},
      soloLevel(config.soloLevelDecibels), start(config) {
    master.faderDecibels = config.masterFaderDecibels;
    apply(master);
    solo.strip().setFader(gain(soloLevel));
    expectOk(graph->commit());
    expectOk(solo.playMainMix(master.node, *master.strip));
}

const std::vector<Track>& Mixer::tracks() const { return trackList; }

const std::vector<Bus>& Mixer::buses() const { return busList; }

const Track* Mixer::track(StripId id) const {
    const auto found = std::ranges::find(trackList, id, &Track::id);
    return found != trackList.end() ? &*found : nullptr;
}

const Bus* Mixer::bus(StripId id) const {
    const auto found = std::ranges::find(busList, id, &Bus::id);
    return found != busList.end() ? &*found : nullptr;
}

const MixerStrip* Mixer::strip(StripId id) const {
    return id == masterStrip ? &master : source(id);
}

std::optional<StripId> Mixer::addTrack(const juce::String& name, int firstInput, int channels) {
    if (!inputsExist(firstInput, channels))
        return std::nullopt;
    const MixerStrip values{.strip = nullptr,
                            .node = {},
                            .faderDecibels = start.trackFaderDecibels,
                            .pan = start.trackPan,
                            .muted = start.trackMuted,
                            .output = masterStrip,
                            .sendDecibels = {},
                            .sendPans = {}};
    MixerStrip mix = addStrip(values, channels);
    for (int channel = 0; channel < channels; ++channel) {
        expectOk(
            graph->connect({.node = graph->hardwareInputNode(), .channel = firstInput + channel},
                           {.node = mix.node, .channel = channel}));
    }
    trackList.push_back({.id = nextId++,
                         .name = name,
                         .firstInput = firstInput,
                         .channels = channels,
                         .mix = std::move(mix)});
    expectOk(graph->commit());
    return trackList.back().id;
}

StripId Mixer::addBus(const juce::String& name) {
    const MixerStrip values{.strip = nullptr,
                            .node = {},
                            .faderDecibels = start.busFaderDecibels,
                            .pan = 0.0,
                            .muted = false,
                            .output =
                                start.busFeedsMaster ? std::optional(masterStrip) : std::nullopt,
                            .sendDecibels = {},
                            .sendPans = {}};
    busList.push_back(
        {.id = nextId++, .name = name, .sendTap = start.busSendTap, .mix = addStrip(values, 2)});
    expectOk(graph->commit());
    busBroadcaster.sendChangeMessage();
    return busList.back().id;
}

void Mixer::removeStrip(StripId id) {
    if (const auto found = std::ranges::find(trackList, id, &Track::id); found != trackList.end()) {
        expectOk(solo.unsolo(found->mix.node));
        expectOk(graph->removeNode(found->mix.node));
        expectOk(graph->commit());
        trackList.erase(found);
        return;
    }

    const auto found = std::ranges::find(busList, id, &Bus::id);
    if (found == busList.end())
        return;
    expectOk(solo.unsolo(found->mix.node));
    // Removing the node removes its connections, those of the outputs and sends into it too.
    const auto release = [this, id](MixerStrip& mix) {
        mix.sendDecibels.erase(id);
        mix.sendPans.erase(id);
        if (mix.output == id) {
            mix.output = masterStrip;
            connect(outputLinks(mix, master), 0.0);
        }
    };
    for (Track& track : trackList)
        release(track.mix);
    for (Bus& other : busList) {
        if (other.id != id)
            release(other.mix);
    }
    expectOk(graph->removeNode(found->mix.node));
    expectOk(graph->commit());
    busList.erase(found);
    busBroadcaster.sendChangeMessage();
}

void Mixer::renameStrip(StripId id, const juce::String& name) {
    if (Track* found = findTrack(id)) {
        found->name = name;
    } else if (Bus* foundBus = findBus(id)) {
        foundBus->name = name;
        busBroadcaster.sendChangeMessage();
    }
}

bool Mixer::setInput(StripId id, int firstInput, int channels) {
    Track* found = findTrack(id);
    if (found == nullptr || !inputsExist(firstInput, channels))
        return false;

    const NodeId hardware = graph->hardwareInputNode();
    if (channels == found->channels) {
        for (int channel = 0; channel < channels; ++channel) {
            expectOk(graph->disconnect({.node = hardware, .channel = found->firstInput + channel},
                                       {.node = found->mix.node, .channel = channel}));
            expectOk(graph->connect({.node = hardware, .channel = firstInput + channel},
                                    {.node = found->mix.node, .channel = channel}));
        }
        expectOk(graph->commit());
    } else {
        // The new strip takes over the solo before the old one gives it up, so that the solo bus
        // doesn't play the master in between.
        const MixerStrip old = found->mix;
        found->mix = addStrip(old, channels);
        for (int channel = 0; channel < channels; ++channel) {
            expectOk(graph->connect({.node = hardware, .channel = firstInput + channel},
                                    {.node = found->mix.node, .channel = channel}));
        }
        expectOk(graph->commit());
        if (solo.isSoloed(old.node)) {
            expectOk(solo.solo(found->mix.node, *found->mix.strip));
            expectOk(solo.unsolo(old.node));
        }
        expectOk(graph->removeNode(old.node));
        expectOk(graph->commit());
    }
    found->firstInput = firstInput;
    found->channels = channels;
    return true;
}

void Mixer::setFader(StripId id, double decibels) {
    if (MixerStrip* mix = findStrip(id)) {
        mix->faderDecibels = decibels;
        mix->strip->setFader(gain(decibels));
    }
}

void Mixer::setPan(StripId id, double position) {
    if (MixerStrip* mix = findStrip(id)) {
        mix->pan = std::clamp(position, -1.0, 1.0);
        mix->strip->setPan(static_cast<float>(mix->pan));
    }
}

void Mixer::setMuted(StripId id, bool muted) {
    if (MixerStrip* mix = findStrip(id)) {
        mix->muted = muted;
        mix->strip->setMute(muted);
    }
}

bool Mixer::canFeed(StripId sourceId, StripId destination) const {
    const MixerStrip* from = source(sourceId);
    if (from == nullptr)
        return false;
    if (destination == masterStrip)
        return true;
    // An output and a send after the fader to the same bus would be one connection of the graph.
    const Bus* to = bus(destination);
    if (to == nullptr || from->output == destination || from->sendDecibels.contains(destination))
        return false;
    return !graph->feeds(to->mix.node, from->node);
}

bool Mixer::setOutput(StripId id, std::optional<StripId> output) {
    MixerStrip* mix = findSource(id);
    if (mix == nullptr)
        return false;
    if (mix->output == output)
        return true;
    if (output && !canFeed(id, *output))
        return false;

    if (mix->output)
        disconnect(outputLinks(*mix, *strip(*mix->output)));
    if (output)
        connect(outputLinks(*mix, *strip(*output)), 0.0);
    if (graph->commit() != GraphResult::ok)
        return false;
    mix->output = output;
    return true;
}

double Mixer::sendDecibels(StripId sourceId, StripId busId) const {
    const MixerStrip* from = source(sourceId);
    if (from == nullptr)
        return silence;
    const auto found = from->sendDecibels.find(busId);
    return found != from->sendDecibels.end() ? found->second : silence;
}

bool Mixer::setSend(StripId sourceId, StripId busId, double decibels) {
    MixerStrip* mix = findSource(sourceId);
    const Bus* to = bus(busId);
    if (mix == nullptr || to == nullptr)
        return false;

    const Links links = sendLinks(*mix, *to);
    const auto found = mix->sendDecibels.find(busId);
    if (isSilence(decibels)) {
        if (found != mix->sendDecibels.end()) {
            disconnect(links);
            expectOk(graph->commit());
            mix->sendDecibels.erase(found);
        }
        return true;
    }

    if (found != mix->sendDecibels.end()) {
        setLevels(links, decibels);
        found->second = decibels;
        return true;
    }

    if (!canFeed(sourceId, busId))
        return false;
    connect(links, decibels);
    if (graph->commit() != GraphResult::ok)
        return false;
    mix->sendDecibels.emplace(busId, decibels);
    return true;
}

double Mixer::sendPan(StripId sourceId, StripId busId) const {
    const MixerStrip* from = source(sourceId);
    if (from == nullptr)
        return 0.0;
    const auto found = from->sendPans.find(busId);
    return found != from->sendPans.end() ? found->second : 0.0;
}

void Mixer::setSendPan(StripId sourceId, StripId busId, double pan) {
    MixerStrip* mix = findSource(sourceId);
    const Bus* to = bus(busId);
    if (mix == nullptr || to == nullptr || sourceId == busId)
        return;
    mix->sendPans[busId] = std::isnan(pan) ? 0.0 : std::clamp(pan, -1.0, 1.0);
    if (const auto found = mix->sendDecibels.find(busId); found != mix->sendDecibels.end())
        setLevels(sendLinks(*mix, *to), found->second);
}

void Mixer::setSendTap(StripId busId, SendTap tap) {
    Bus* to = findBus(busId);
    if (to == nullptr || to->sendTap == tap)
        return;

    const auto fadeOver = [this, to, tap](const MixerStrip& mix) {
        const auto found = mix.sendDecibels.find(to->id);
        if (found == mix.sendDecibels.end())
            return;
        disconnect(sendLinks(mix, *to));
        Bus changed = *to;
        changed.sendTap = tap;
        connect(sendLinks(mix, changed), found->second);
    };
    for (const Track& track : trackList)
        fadeOver(track.mix);
    for (const Bus& other : busList)
        fadeOver(other.mix);
    expectOk(graph->commit());
    to->sendTap = tap;
}

bool Mixer::isSoloed(StripId id) const {
    const MixerStrip* mix = source(id);
    return mix != nullptr && solo.isSoloed(mix->node);
}

void Mixer::setSoloed(StripId id, bool soloed) {
    const MixerStrip* mix = source(id);
    if (mix == nullptr)
        return;
    expectOk(soloed ? solo.solo(mix->node, *mix->strip) : solo.unsolo(mix->node));
}

bool Mixer::hasSolo() const { return solo.hasSolo(); }

void Mixer::clearSolo() { expectOk(solo.clear()); }

SoloMode Mixer::soloMode() const { return solo.mode(); }

void Mixer::setSoloMode(SoloMode mode) { expectOk(solo.setMode(mode)); }

double Mixer::soloLevelDecibels() const { return soloLevel; }

void Mixer::setSoloLevel(double decibels) {
    soloLevel = decibels;
    solo.strip().setFader(gain(decibels));
}

NodeId Mixer::soloNode() const { return solo.node(); }

ChannelStrip& Mixer::soloStrip() { return solo.strip(); }

OutputChannel Mixer::masterOutput(int side) const {
    return {.node = master.node, .channel = master.strip->postFaderOutput(side)};
}

OutputChannel Mixer::busOutput(StripId id, int side) const {
    const MixerStrip& mix = bus(id)->mix;
    return {.node = mix.node, .channel = mix.strip->postFaderOutput(side)};
}

OutputChannel Mixer::soloOutput(int side) const {
    return soloOutputs.at(static_cast<std::size_t>(side));
}

Track* Mixer::findTrack(StripId id) {
    const auto found = std::ranges::find(trackList, id, &Track::id);
    return found != trackList.end() ? &*found : nullptr;
}

Bus* Mixer::findBus(StripId id) {
    const auto found = std::ranges::find(busList, id, &Bus::id);
    return found != busList.end() ? &*found : nullptr;
}

MixerStrip* Mixer::findSource(StripId id) {
    if (Track* found = findTrack(id))
        return &found->mix;
    Bus* found = findBus(id);
    return found != nullptr ? &found->mix : nullptr;
}

const MixerStrip* Mixer::source(StripId id) const {
    if (const Track* found = track(id))
        return &found->mix;
    const Bus* found = bus(id);
    return found != nullptr ? &found->mix : nullptr;
}

MixerStrip* Mixer::findStrip(StripId id) { return id == masterStrip ? &master : findSource(id); }

juce::ChangeBroadcaster& Mixer::busChanges() const { return busBroadcaster; }

int Mixer::hardwareInputs() const { return graph->hardwareInputs(); }

std::set<int> Mixer::usedInputs() const {
    std::set<int> used;
    for (const Track& track : trackList) {
        for (int channel = 0; channel < track.channels; ++channel)
            used.insert(track.firstInput + channel);
    }
    return used;
}

bool Mixer::inputsExist(int firstInput, int channels) const {
    return (channels == 1 || channels == 2) && firstInput >= 0 &&
           firstInput + channels <= graph->hardwareInputs();
}

Mixer::Links Mixer::outputLinks(const MixerStrip& source, const MixerStrip& destination) {
    Links links;
    for (int side = 0; side < 2; ++side) {
        links.at(static_cast<std::size_t>(side)) = {
            .source = {.node = source.node, .channel = source.strip->postFaderOutput(side)},
            .destination = {.node = destination.node, .channel = side},
            .factor = 1.0f};
    }
    return links;
}

Mixer::Links Mixer::sendLinks(const MixerStrip& source, const Bus& destination) {
    if (destination.sendTap == SendTap::postFader)
        return outputLinks(source, destination.mix);

    const bool mono = source.strip->numInputChannels() == 1;
    const auto pan = source.sendPans.find(destination.id);
    const std::array<float, 2> levels = source.strip->panLevels(
        pan != source.sendPans.end() ? static_cast<float>(pan->second) : 0.0f);
    Links links;
    for (std::size_t side = 0; side < 2; ++side) {
        links.at(side) = {
            .source = {.node = source.node,
                       .channel = ChannelStrip::preFaderOutput(mono ? 0 : static_cast<int>(side))},
            .destination = {.node = destination.mix.node, .channel = static_cast<int>(side)},
            .factor = levels.at(side)};
    }
    return links;
}

void Mixer::connect(const Links& links, double decibels) {
    for (const Link& link : links) {
        expectOk(graph->connect(link.source, link.destination));
        if (const std::optional<ConnectionId> connection =
                graph->connectionId(link.source, link.destination)) {
            expectOk(graph->setLevel(*connection, gain(decibels) * link.factor));
        }
    }
}

void Mixer::setLevels(const Links& links, double decibels) {
    for (const Link& link : links) {
        if (const std::optional<ConnectionId> connection =
                graph->connectionId(link.source, link.destination)) {
            expectOk(graph->setLevel(*connection, gain(decibels) * link.factor));
        }
    }
}

void Mixer::disconnect(const Links& links) {
    for (const Link& link : links)
        expectOk(graph->disconnect(link.source, link.destination));
}

void Mixer::connectRoutes(const MixerStrip& mix) {
    if (mix.output)
        connect(outputLinks(mix, *strip(*mix.output)), 0.0);
    for (const auto& [busId, decibels] : mix.sendDecibels)
        connect(sendLinks(mix, *bus(busId)), decibels);
}

MixerStrip Mixer::addStrip(const MixerStrip& values, int channels) {
    MixerStrip mix = addedStrip(*graph, channels, panCentre);
    mix.faderDecibels = values.faderDecibels;
    mix.pan = values.pan;
    mix.muted = values.muted;
    mix.output = values.output;
    mix.sendDecibels = values.sendDecibels;
    mix.sendPans = values.sendPans;
    apply(mix);
    connectRoutes(mix);
    return mix;
}

} // namespace daw
