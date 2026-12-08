// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Actions.h"
#include "app/AddTrackPanel.h"
#include "app/AudioEngine.h"
#include "app/ControlsConfig.h"
#include "app/Icons.h"
#include "app/Language.h"
#include "app/Mixer.h"
#include "app/StripView.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <optional>
#include <vector>

namespace daw {

// The mixer of the main window: the tracks side by side in a row that scrolls, with a plus button
// after the last, and the solo bus and the master fixed at the right edge. Without tracks the row
// says so and offers "Add track".
//
// A click on a free spot of a track selects it; a right-click there opens the track's menu, and
// on the rest of the mixer the mixer's menu. The view is the command target of the actions of
// tracks and the mixer. The meters update with every frame of the display.
// JUCE finds the command target of the focused component by casting the component, so the view is
// both.
class MixerView final : public juce::Component, // NOLINT(misc-multiple-inheritance)
                        public juce::ApplicationCommandTarget,
                        private juce::ChangeListener {
public:
    // The view keeps references to everything passed in. showSoloBus is whether the solo bus shows
    // at the start.
    MixerView(AudioEngine& audioEngine, Mixer& mixerToEdit, const Language& texts,
              const Theme& look, const ControlsConfig& controlsConfig, const Icons& icons,
              const ShortcutsConfig& shortcutsConfig,
              juce::ApplicationCommandManager& commandManager, bool showSoloBus);
    ~MixerView() override;

    MixerView(const MixerView&) = delete;
    MixerView& operator=(const MixerView&) = delete;
    MixerView(MixerView&&) = delete;
    MixerView& operator=(MixerView&&) = delete;

    // Redraws the view with the sizes and colours the theme now holds.
    void themeChanged();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;

    juce::ApplicationCommandTarget* getNextCommandTarget() override;
    void getAllCommands(juce::Array<juce::CommandID>& ids) override;
    void getCommandInfo(juce::CommandID id, juce::ApplicationCommandInfo& info) override;
    bool perform(const InvocationInfo& info) override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    // The events of the solo bus and the master.
    [[nodiscard]] StripEvents busEvents();
    // Makes the strips of the tracks again, after a track was added or deleted.
    void rebuildTracks();
    void refreshStrips();
    void select(std::optional<StripId> track);
    [[nodiscard]] StripView* selectedStrip() const;
    // Rename and delete need a selected track; "Show solo bus" is ticked while it shows.
    [[nodiscard]] bool isActive(Action action) const;
    [[nodiscard]] bool isTicked(Action action) const;
    // An action of the view as a menu item, with its state and key.
    [[nodiscard]] juce::PopupMenu::Item actionItem(Action action) const;
    void showMenu(const std::vector<Action>& actions, juce::Point<int> screenPosition);
    // Starts an action; the call-out of "Add track" points at anchor, an area on the screen, or
    // without one at the plus button.
    void performAction(Action action, std::optional<juce::Rectangle<int>> anchor);
    void openAddTrack(juce::Rectangle<int> screenArea);
    void addTracks(const std::vector<NewTrack>& tracks);
    void setSoloBusVisible(bool visible);
    void frame(double timestamp);
    // The hardware outputs that the left or right side of a source feeds.
    [[nodiscard]] juce::String destinationOf(OutputChannel left, OutputChannel right) const;
    [[nodiscard]] juce::Rectangle<int> emptyTextArea() const;

    AudioEngine* engine;
    Mixer* mixer;
    const Language* language;
    const Theme* theme;
    const ControlsConfig* controls;
    const ShortcutsConfig* shortcuts;
    juce::ApplicationCommandManager* commands;
    std::optional<StripId> selected;
    bool soloBusVisible;
    int outputCount = 0;
    std::optional<double> lastFrame;

    juce::Viewport trackView;
    juce::Component trackRow;
    std::vector<std::unique_ptr<StripView>> trackStrips;
    IconButton addButton;
    juce::TextButton emptyAddButton;
    StripView soloView;
    StripView masterView;
    juce::TooltipWindow tooltips{this};
    juce::VBlankAttachment frames;
};

} // namespace daw
