// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Mixer.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <utility>

namespace daw {

namespace {

// The mixer checks the hardware inputs before it edits, and its connections run from the hardware
// inputs through the tracks to the master and the solo bus, which feed only hardware outputs. So
// no edit of the mixer can fail, and no commit can find a cycle.
void expectOk([[maybe_unused]] GraphResult result) { jassert(result == GraphResult::ok); }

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
    return {
        .strip = std::move(strip), .node = node, .faderDecibels = 0.0, .pan = 0.0, .muted = false};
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

const Track* Mixer::track(StripId id) const {
    const auto found = std::ranges::find(trackList, id, &Track::id);
    return found != trackList.end() ? &*found : nullptr;
}

const MixerStrip* Mixer::strip(StripId id) const {
    if (id == masterStrip)
        return &master;
    const Track* found = track(id);
    return found != nullptr ? &found->mix : nullptr;
}

std::optional<StripId> Mixer::addTrack(const juce::String& name, int firstInput, int channels) {
    if (!inputsExist(firstInput, channels))
        return std::nullopt;
    const MixerStrip values{.strip = nullptr,
                            .node = {},
                            .faderDecibels = start.trackFaderDecibels,
                            .pan = start.trackPan,
                            .muted = start.trackMuted};
    trackList.push_back({.id = nextId++,
                         .name = name,
                         .firstInput = firstInput,
                         .channels = channels,
                         .mix = addStrip(values, firstInput, channels)});
    expectOk(graph->commit());
    return trackList.back().id;
}

void Mixer::removeTrack(StripId id) {
    const auto found = std::ranges::find(trackList, id, &Track::id);
    if (found == trackList.end())
        return;
    expectOk(solo.unsolo(found->mix.node));
    expectOk(graph->removeNode(found->mix.node));
    expectOk(graph->commit());
    trackList.erase(found);
}

void Mixer::renameTrack(StripId id, const juce::String& name) {
    if (Track* found = findTrack(id))
        found->name = name;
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
        found->mix = addStrip(old, firstInput, channels);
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

bool Mixer::isSoloed(StripId id) const {
    const Track* found = track(id);
    return found != nullptr && solo.isSoloed(found->mix.node);
}

void Mixer::setSoloed(StripId id, bool soloed) {
    const Track* found = track(id);
    if (found == nullptr)
        return;
    expectOk(soloed ? solo.solo(found->mix.node, *found->mix.strip) : solo.unsolo(found->mix.node));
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

OutputChannel Mixer::soloOutput(int side) const {
    return soloOutputs.at(static_cast<std::size_t>(side));
}

Track* Mixer::findTrack(StripId id) {
    const auto found = std::ranges::find(trackList, id, &Track::id);
    return found != trackList.end() ? &*found : nullptr;
}

MixerStrip* Mixer::findStrip(StripId id) {
    if (id == masterStrip)
        return &master;
    Track* found = findTrack(id);
    return found != nullptr ? &found->mix : nullptr;
}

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

MixerStrip Mixer::addStrip(const MixerStrip& values, int firstInput, int channels) {
    MixerStrip mix = addedStrip(*graph, channels, panCentre);
    mix.faderDecibels = values.faderDecibels;
    mix.pan = values.pan;
    mix.muted = values.muted;
    apply(mix);
    for (int channel = 0; channel < channels; ++channel) {
        expectOk(
            graph->connect({.node = graph->hardwareInputNode(), .channel = firstInput + channel},
                           {.node = mix.node, .channel = channel}));
    }
    for (int side = 0; side < 2; ++side) {
        expectOk(graph->connect({.node = mix.node, .channel = mix.strip->postFaderOutput(side)},
                                {.node = master.node, .channel = side}));
    }
    return mix;
}

} // namespace daw
