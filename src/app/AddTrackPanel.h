// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "app/Language.h"
#include "app/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <set>
#include <vector>

namespace daw {

struct NewTrack {
    juce::String name;
    int firstInput = 0;
    int channels = 1;
};

// The first input of each choice for a track with `channels` channels: every input for mono, every
// pair from the first for stereo.
[[nodiscard]] std::vector<int> inputChoices(int inputs, int channels);

// The first choice none of whose inputs is used, or else the first choice; nothing if there is no
// choice.
[[nodiscard]] std::optional<int> firstFreeInput(int inputs, int channels,
                                                const std::set<int>& used);

// The content of the call-out that adds tracks: mono or stereo, the list of inputs with the used
// ones in the secondary text colour, the name, which follows the input until it is edited, and
// buttons to add one mono track per input, to cancel and to add the track. Each button closes the
// call-out.
class AddTrackPanel final : public juce::Component {
public:
    using TracksChoice = std::function<void(const std::vector<NewTrack>&)>;

    // add is called with the tracks to add, in order. The panel keeps references to texts and
    // look.
    AddTrackPanel(const Language& texts, const Theme& look, int inputs, std::set<int> used,
                  TracksChoice add);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // The rows of the input list.
    class InputRows final : public juce::ListBoxModel {
    public:
        explicit InputRows(AddTrackPanel& owner) : panel(&owner) {}

        int getNumRows() override;
        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height,
                              bool rowIsSelected) override;
        void selectedRowsChanged(int lastRowSelected) override;

    private:
        AddTrackPanel* panel;
    };

    void chooseChannels(int count);
    // Adds the tracks, if any, and closes the call-out.
    void finish(const std::vector<NewTrack>& tracks);
    [[nodiscard]] juce::Font font(float size, int weight) const;

    const Language* language;
    const Theme* theme;
    TracksChoice onAdd;
    InputRows rows{*this};
    int inputCount;
    std::set<int> usedInputs;
    int channels = 1;
    std::vector<int> choices;
    std::optional<int> chosen;
    bool nameEdited = false;

    juce::TextButton monoButton;
    juce::TextButton stereoButton;
    juce::ListBox inputList;
    juce::TextEditor nameEditor;
    juce::TextButton monoTracksButton;
    juce::TextButton cancelButton;
    juce::TextButton addButton;

    // Set by resized().
    juce::Rectangle<int> inputLabel;
    juce::Rectangle<int> nameLabel;
};

} // namespace daw
