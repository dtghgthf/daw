// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/MixerConfig.h"
#include "engine/ChannelStrip.h"
#include "engine/Graph.h"
#include "engine/GraphModel.h"
#include "engine/SoloBus.h"

#include <juce_core/juce_core.h>

#include <array>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace daw {

// Identifies a strip of the mixer: the master, or a track by a number it keeps while it exists.
using StripId = int;
inline constexpr StripId masterStrip = 0;

// A channel strip in the graph, with the values last set on it, which the strip itself doesn't
// report.
struct MixerStrip {
    std::shared_ptr<ChannelStrip> strip;
    NodeId node;
    // Minus infinity is silence.
    double faderDecibels = 0.0;
    // From −1 (left) to 1 (right).
    double pan = 0.0;
    bool muted = false;
};

struct Track {
    StripId id = masterStrip;
    juce::String name;
    // The hardware inputs that feed the track: firstInput, and on a stereo track the next one.
    int firstInput = 0;
    int channels = 1;
    MixerStrip mix;
};

// The mixer of the main window in the graph: the tracks the user adds, the master and the solo
// bus. Every track feeds the master after its fader; what the master and the solo bus feed is
// routed in the routing matrix. While no track is soloed, the solo bus plays the master.
//
// All methods run on the control thread of the graph, and every change commits at once.
class Mixer final {
public:
    // Adds the master and the solo bus with the values of config. panLaw is the level of both
    // sides of a mono strip panned to the centre (ChannelStrip). graphToEdit must outlive the
    // mixer.
    Mixer(Graph& graphToEdit, float panLaw, const MixerConfig& config);

    // A copy would edit the same strips.
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;
    Mixer(Mixer&&) = delete;
    Mixer& operator=(Mixer&&) = delete;
    ~Mixer() = default;

    // In the order of the mixer, from the left.
    [[nodiscard]] const std::vector<Track>& tracks() const;
    // nullptr if no track has this id.
    [[nodiscard]] const Track* track(StripId id) const;
    // The master or a track, or nullptr if no track has this id.
    [[nodiscard]] const MixerStrip* strip(StripId id) const;
    // The number of hardware inputs a track can take.
    [[nodiscard]] int hardwareInputs() const;
    // The hardware inputs that feed at least one track.
    [[nodiscard]] std::set<int> usedInputs() const;

    // Adds a track at the end, mono with one channel or stereo with two, with the start values of
    // the config. Returns its id, or nothing if the hardware inputs don't exist.
    std::optional<StripId> addTrack(const juce::String& name, int firstInput, int channels);
    // Unsolos the track first, so that the solo bus plays the master again if it was the last
    // solo.
    void removeTrack(StripId id);
    void renameTrack(StripId id, const juce::String& name);
    // A track that changes between mono and stereo gets a new strip with the same fader, pan, mute
    // and solo. Returns false, and changes nothing, if the hardware inputs don't exist.
    bool setInput(StripId id, int firstInput, int channels);

    void setFader(StripId id, double decibels);
    void setPan(StripId id, double position);
    void setMuted(StripId id, bool muted);

    [[nodiscard]] bool isSoloed(StripId id) const;
    void setSoloed(StripId id, bool soloed);
    [[nodiscard]] bool hasSolo() const;
    void clearSolo();
    [[nodiscard]] SoloMode soloMode() const;
    void setSoloMode(SoloMode mode);

    // The fader of the solo bus.
    [[nodiscard]] double soloLevelDecibels() const;
    void setSoloLevel(double decibels);
    [[nodiscard]] NodeId soloNode() const;
    // For the meters.
    [[nodiscard]] ChannelStrip& soloStrip();

    // The left (side 0) or right (side 1) of the master or the solo bus after its fader, the
    // sources for hardware outputs.
    [[nodiscard]] OutputChannel masterOutput(int side) const;
    [[nodiscard]] OutputChannel soloOutput(int side) const;

private:
    [[nodiscard]] Track* findTrack(StripId id);
    [[nodiscard]] MixerStrip* findStrip(StripId id);
    [[nodiscard]] bool inputsExist(int firstInput, int channels) const;
    // A new strip in the graph with the values of `values`, fed by the inputs and feeding the
    // master. Doesn't commit.
    [[nodiscard]] MixerStrip addStrip(const MixerStrip& values, int firstInput, int channels);

    Graph* graph;
    float panCentre;
    MixerStrip master;
    SoloBus solo;
    std::array<OutputChannel, 2> soloOutputs;
    double soloLevel;
    std::vector<Track> trackList;
    // The start values of new tracks.
    MixerConfig start;
    StripId nextId = masterStrip + 1;
};

} // namespace daw
