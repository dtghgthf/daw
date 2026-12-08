// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/ControlsConfig.h"
#include "app/Fader.h"
#include "app/Language.h"
#include "app/MeterView.h"
#include "app/Mixer.h"
#include "app/PanDial.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace daw {

enum class StripKind {
    track,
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
};

// A channel strip of the mixer view, as docs/style-guide.md, section Controls, lays it out. From
// the top: the name, the input (a track), "Main" (the master) or PFL and AFL (the solo bus), and
// the destination; pan, or on the solo bus the button that clears every solo; the fader with the
// stereo meter after it and its value; mute and, on a track, solo.
//
// A double-click on the name of a track renames it. Every change goes to the mixer at once.
class StripView final : public juce::Component {
public:
    // id names a track, or for the master masterStrip; the solo bus ignores it. The strip keeps
    // references to everything passed in.
    StripView(Mixer& mixerToEdit, StripKind kind, StripId id, const Language& texts,
              const Theme& look, const ControlsConfig& controlsConfig, StripEvents stripEvents);

    [[nodiscard]] static int width(StripKind kind, const Theme& theme);

    [[nodiscard]] StripId id() const { return stripId; }
    [[nodiscard]] StripKind kind() const { return stripKind; }

    // Shows the values of the mixer.
    void refresh();
    void setSelected(bool isSelected);
    void setDestination(const juce::String& text);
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
    void showInputMenu();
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

    juce::TextButton inputButton;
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
    juce::Rectangle<int> panValueRow;
    juce::Rectangle<int> valueRow;
};

} // namespace daw
