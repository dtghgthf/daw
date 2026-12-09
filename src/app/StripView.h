// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"
#include "app/Fader.h"
#include "app/Language.h"
#include "app/MeterView.h"
#include "app/Mixer.h"
#include "app/PanDial.h"
#include "app/SendRow.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace daw {

enum class StripKind {
    track,
    bus,
    master,
    solo,
};

// What a strip tells the mixer view.
struct StripEvents {
    // A free spot of the strip was clicked.
    std::function<void()> click;
    // A free spot of the strip was right-clicked at a position on the screen.
    std::function<void(juce::Point<int> screenPosition)> menu;
    // The strip changed the mixer in a way other strips show, such as a solo or an input.
    std::function<void()> mixerChange;
    // The row "Sends" was clicked, with allStrips set for an Alt-click.
    std::function<void(bool allStrips)> sendsClick;
    // The button "On faders" of a bus was clicked.
    std::function<void()> fadersClick;
    // The output menu chose "Routing…".
    std::function<void()> showRouting;
};

// A channel strip of the mixer view, as docs/style-guide.md, section Controls, lays it out. From
// the top: the name; the input (a track), the tap of the sends (a bus), "Main" (the master) or PFL
// and AFL (the solo bus); the output, a menu on a track and a bus; the row "Sends" with the sends
// of a track or bus below it while they are open; the button "On faders" (a bus); pan, or on the
// solo bus the button that clears every solo; the fader with the stereo meter after it and its
// value; mute and, on a track and a bus, solo.
//
// While the faders set the sends to a bus, the fader of a strip that can send to it sets that send
// and the strip's own level shows below the value. Strips that can't keep their own level. While
// that bus takes its sends before the fader, pan sets the send's pan in the same way.
//
// A double-click on the name of a track or bus renames it. Every change goes to the mixer at once.
class StripView final : public juce::Component {
public:
    // id names a track or a bus, or for the master masterStrip; the solo bus ignores it. The strip
    // keeps references to everything passed in.
    StripView(Mixer& mixerToEdit, StripKind kind, StripId id, const Language& texts,
              const Theme& look, const ControlsConfig& controlsConfig, StripEvents stripEvents);

    [[nodiscard]] static int width(StripKind kind, const Theme& theme);

    [[nodiscard]] StripId id() const { return stripId; }
    [[nodiscard]] StripKind kind() const { return stripKind; }

    // Shows the values of the mixer.
    void refresh();
    void setSelected(bool isSelected);
    // The hardware outputs the master, the solo bus or a bus without output feeds.
    void setDestination(const juce::String& text);
    // Whether the sends of this strip show, and how many rows of sends every strip keeps free.
    void setSends(bool open, int rows);
    // The bus whose sends the faders set, or none.
    void setFadersBus(std::optional<StripId> bus);
    // Opens a field over the name of a track.
    void startRename();
    // Takes the peaks of the strip's meters, seconds after the last update.
    void updateMeter(double seconds);
    // Takes the sizes of the current theme.
    void updateLayout();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;

private:
    [[nodiscard]] juce::Font font(float size, int weight) const;
    [[nodiscard]] juce::Font valueFont(float size) const;
    [[nodiscard]] ChannelStrip* channelStrip() const;
    [[nodiscard]] juce::String name() const;
    [[nodiscard]] bool muted() const;
    [[nodiscard]] double faderLevel() const;
    // The faders bus while the fader sets this strip's send to it.
    [[nodiscard]] std::optional<StripId> sendBus() const;
    // The faders bus while pan sets the pan of this strip's send to it.
    [[nodiscard]] std::optional<StripId> panSendBus() const;
    [[nodiscard]] bool hasSends() const;
    [[nodiscard]] juce::String outputName() const;
    void setUpChannel();
    void setUpTapButtons();
    void paintSendsHeader(juce::Graphics& g) const;
    void showInputMenu();
    void showOutputMenu();
    void finishRename(bool keep);
    void setButtonColours();

    Mixer* mixer;
    StripKind stripKind;
    StripId stripId;
    const Language* language;
    const Theme* theme;
    const ControlsConfig* controls;
    StripEvents events;
    bool selected = false;
    juce::String destination;
    bool sendsOpen = false;
    int sendRows = 0;
    std::optional<StripId> fadersBus;

    juce::TextButton inputButton;
    juce::TextButton outputButton;
    juce::TextButton fadersButton;
    std::vector<std::unique_ptr<SendRow>> sends;
    juce::TextButton preFaderButton;
    juce::TextButton postFaderButton;
    juce::TextButton clearButton;
    PanDial pan;
    Fader fader;
    MeterView meter;
    juce::TextButton muteButton;
    juce::TextButton soloButton;
    juce::TextEditor nameEditor;

    // Set by resized().
    juce::Rectangle<int> nameRow;
    juce::Rectangle<int> labelRow;
    juce::Rectangle<int> destinationRow;
    juce::Rectangle<int> sendsRow;
    juce::Rectangle<int> sendsArea;
    juce::Rectangle<int> panValueRow;
    juce::Rectangle<int> valueRow;
    juce::Rectangle<int> ownLevelRow;
    juce::Rectangle<int> ownPanRow;
};

} // namespace daw
