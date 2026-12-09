// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/MixerConfig.h"
#include "engine/ChannelStrip.h"
#include "engine/Graph.h"
#include "engine/GraphModel.h"
#include "engine/SoloBus.h"

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace daw {

// Identifies a strip of the mixer: the master, or a track or a bus by a number it keeps while it
// exists. Tracks and buses never share a number.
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
    // The strip that the tap after the fader feeds: the master or a bus, or none. The master has
    // none; it feeds hardware outputs.
    std::optional<StripId> output;
    // The level of every send above minus infinity, by bus.
    std::map<StripId, double> sendDecibels;
    // The pan of the sends by bus, from −1 to 1; a bus not listed is centred. A pan stays while its
    // send is at minus infinity.
    std::map<StripId, double> sendPans;
};

struct Track {
    StripId id = masterStrip;
    juce::String name;
    // The hardware inputs that feed the track: firstInput, and on a stereo track the next one.
    int firstInput = 0;
    int channels = 1;
    MixerStrip mix;
};

// A stereo strip that tracks and other buses feed through their output or their sends.
struct Bus {
    StripId id = masterStrip;
    juce::String name;
    // Where every send to the bus is taken from.
    SendTap sendTap = SendTap::preFader;
    MixerStrip mix;
};

// The mixer of the main window in the graph: the tracks and buses the user adds, the master and
// the solo bus. Every track and bus feeds the master, a bus or nothing after its fader, and sends
// to buses from the tap each bus chooses. What the master, the buses and the solo bus feed besides
// is routed in the routing matrix. While no strip is soloed, the solo bus plays the master.
//
// A send or an output that would let a bus feed itself is refused, and so is a second way to the
// same bus: a send to the strip's output, or an output to a bus the strip sends to (canFeed).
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
    [[nodiscard]] const std::vector<Bus>& buses() const;
    // nullptr if no track or bus has this id.
    [[nodiscard]] const Track* track(StripId id) const;
    [[nodiscard]] const Bus* bus(StripId id) const;
    // The master, a track or a bus, or nullptr if none has this id.
    [[nodiscard]] const MixerStrip* strip(StripId id) const;
    // Tells its listeners after a bus was added, renamed or removed.
    // Listening doesn't change the mixer, so a view that only reads it can listen too.
    [[nodiscard]] juce::ChangeBroadcaster& busChanges() const;
    // The number of hardware inputs a track can take.
    [[nodiscard]] int hardwareInputs() const;
    // The hardware inputs that feed at least one track.
    [[nodiscard]] std::set<int> usedInputs() const;

    // Adds a track at the end, mono with one channel or stereo with two, with the start values of
    // the config and the master as its output. Returns its id, or nothing if the hardware inputs
    // don't exist.
    std::optional<StripId> addTrack(const juce::String& name, int firstInput, int channels);
    // Adds a bus at the end with the start values of the config.
    StripId addBus(const juce::String& name);
    // Removes a track or a bus, unsoloed first so that the solo bus plays the master again if it
    // was the last solo. The strips whose output was a removed bus feed the master instead, and
    // the sends to it go.
    void removeStrip(StripId id);
    void renameStrip(StripId id, const juce::String& name);
    // A track that changes between mono and stereo gets a new strip with the same values, output,
    // sends and solo. Returns false, and changes nothing, if the hardware inputs don't exist.
    bool setInput(StripId id, int firstInput, int channels);

    void setFader(StripId id, double decibels);
    void setPan(StripId id, double position);
    void setMuted(StripId id, bool muted);

    // Whether a track or a bus may feed destination, the master or a bus, through a new output or
    // send: not a bus that feeds it already, directly or through others, nor itself, nor a bus it
    // feeds already through its output or a send. A connection that fades out still counts
    // (Graph::feeds).
    [[nodiscard]] bool canFeed(StripId source, StripId destination) const;
    // The master, a bus or nothing. Returns false, and changes nothing, if canFeed refuses it.
    bool setOutput(StripId id, std::optional<StripId> output);
    // Minus infinity if the strip doesn't send to the bus.
    [[nodiscard]] double sendDecibels(StripId source, StripId bus) const;
    // Minus infinity removes the send. Returns false, and changes nothing, if canFeed refuses a
    // new send.
    bool setSend(StripId source, StripId bus, double decibels);
    // The pan of a send, from −1 (left) to 1 (right). It acts while the bus takes its sends before
    // the fader, as the strip's pan law sets: a mono strip pans, a stereo strip balances. After
    // the fader a send follows the strip's own pan.
    [[nodiscard]] double sendPan(StripId source, StripId bus) const;
    // Values outside −1 to 1 are moved to the nearest limit, NaN is centre. A pan can be set
    // without a send; it acts once there is one.
    void setSendPan(StripId source, StripId bus, double pan);
    // Fades every send to the bus over to the other tap.
    void setSendTap(StripId bus, SendTap tap);

    // Tracks and buses can be soloed, the master can't.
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

    // The left (side 0) or right (side 1) after the fader of the master, a bus or the solo bus, the
    // sources for hardware outputs.
    [[nodiscard]] OutputChannel masterOutput(int side) const;
    // The bus must exist.
    [[nodiscard]] OutputChannel busOutput(StripId id, int side) const;
    [[nodiscard]] OutputChannel soloOutput(int side) const;

private:
    // A connection of an output or a send. Every one is a pair, for the left and right input of the
    // destination.
    struct Link {
        OutputChannel source;
        InputChannel destination;
        // The level of the connection relative to the send level.
        float factor = 1.0f;
    };
    using Links = std::array<Link, 2>;

    [[nodiscard]] Track* findTrack(StripId id);
    [[nodiscard]] Bus* findBus(StripId id);
    // A track or a bus, not the master.
    [[nodiscard]] MixerStrip* findSource(StripId id);
    [[nodiscard]] const MixerStrip* source(StripId id) const;
    [[nodiscard]] MixerStrip* findStrip(StripId id);
    [[nodiscard]] bool inputsExist(int firstInput, int channels) const;
    // The tap after the fader of source into destination.
    [[nodiscard]] static Links outputLinks(const MixerStrip& source, const MixerStrip& destination);
    // A send from source to a bus. A mono tap before the fader feeds both sides at the pan law's
    // centre, so that it has the level of the tap after a centred fader at 0 dB.
    [[nodiscard]] static Links sendLinks(const MixerStrip& source, const Bus& destination);
    // Connects both, at the level of decibels. Doesn't commit.
    void connect(const Links& links, double decibels);
    // Sets the level of connections that exist, without a commit.
    void setLevels(const Links& links, double decibels);
    void disconnect(const Links& links);
    // Connects the output and the sends of mix as its values say. Doesn't commit.
    void connectRoutes(const MixerStrip& mix);
    // A new strip in the graph with the values, output and sends of values. Doesn't commit.
    [[nodiscard]] MixerStrip addStrip(const MixerStrip& values, int channels);

    Graph* graph;
    float panCentre;
    MixerStrip master;
    SoloBus solo;
    std::array<OutputChannel, 2> soloOutputs;
    double soloLevel;
    std::vector<Track> trackList;
    std::vector<Bus> busList;
    // The start values of new tracks and buses.
    MixerConfig start;
    StripId nextId = masterStrip + 1;
    mutable juce::ChangeBroadcaster busBroadcaster;
};

} // namespace daw
