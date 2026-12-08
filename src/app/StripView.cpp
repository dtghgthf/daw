// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/StripView.h"

#include "app/MixerLabels.h"
#include "app/ThemeLook.h"

#include <set>
#include <utility>

namespace daw {

namespace {

// The radio group of the PFL and AFL buttons.
constexpr int soloModeGroup = 1;

} // namespace

StripView::StripView(Mixer& mixerToEdit, StripKind kind, StripId id, const Language& texts,
                     const Theme& look, const ControlsConfig& controlsConfig,
                     StripEvents stripEvents)
    : mixer(&mixerToEdit), stripKind(kind), stripId(id), language(&texts), theme(&look),
      controls(&controlsConfig), events(std::move(stripEvents)),
      pan(controlsConfig.fader, look.controls.stripFaderHeight), fader(controlsConfig.fader),
      meter(
          look, controlsConfig.meter, [this] { return channelStrip(); },
          texts.text("mixer.resetClip")) {
    fader.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    fader.onValueChange = [this] {
        const double decibels = faderDecibels(controls->fader, fader.getValue());
        if (stripKind == StripKind::solo)
            mixer->setSoloLevel(decibels);
        else
            mixer->setFader(stripId, decibels);
        repaint(valueRow);
    };
    addAndMakeVisible(fader);
    addAndMakeVisible(meter);

    if (kind != StripKind::solo) {
        pan.onValueChange = [this] {
            mixer->setPan(stripId, pan.getValue());
            repaint(panValueRow);
        };
        addAndMakeVisible(pan);
        muteButton.setButtonText(texts.text("mixer.muteButton"));
        muteButton.setClickingTogglesState(true);
        muteButton.onClick = [this] {
            mixer->setMuted(stripId, muteButton.getToggleState());
            repaint(nameRow);
        };
        addAndMakeVisible(muteButton);
    }

    if (kind == StripKind::track) {
        inputButton.onClick = [this] { showInputMenu(); };
        addAndMakeVisible(inputButton);
        soloButton.setButtonText(texts.text("mixer.soloButton"));
        soloButton.setClickingTogglesState(true);
        soloButton.onClick = [this] {
            mixer->setSoloed(stripId, soloButton.getToggleState());
            events.mixerChange();
        };
        addAndMakeVisible(soloButton);
        nameEditor.onReturnKey = [this] { finishRename(true); };
        nameEditor.onEscapeKey = [this] { finishRename(false); };
        nameEditor.onFocusLost = [this] { finishRename(true); };
        addChildComponent(nameEditor);
    }

    if (kind == StripKind::solo) {
        preFaderButton.setButtonText(texts.text("mixer.preFader"));
        postFaderButton.setButtonText(texts.text("mixer.postFader"));
        for (juce::TextButton* button : {&preFaderButton, &postFaderButton}) {
            button->setClickingTogglesState(true);
            button->setRadioGroupId(soloModeGroup);
            addAndMakeVisible(*button);
        }
        preFaderButton.setConnectedEdges(juce::Button::ConnectedOnRight);
        postFaderButton.setConnectedEdges(juce::Button::ConnectedOnLeft);
        preFaderButton.onClick = [this] {
            if (preFaderButton.getToggleState())
                mixer->setSoloMode(SoloMode::preFader);
        };
        postFaderButton.onClick = [this] {
            if (postFaderButton.getToggleState())
                mixer->setSoloMode(SoloMode::postFader);
        };
        clearButton.setButtonText(texts.text("mixer.clearSolo"));
        clearButton.onClick = [this] {
            mixer->clearSolo();
            events.mixerChange();
        };
        addAndMakeVisible(clearButton);
    }

    updateLayout();
    refresh();
}

int StripView::width(StripKind kind, const Theme& theme) {
    return kind == StripKind::master ? theme.controls.masterStripWidth
                                     : theme.controls.channelStripWidth;
}

void StripView::refresh() {
    if (stripKind == StripKind::track) {
        if (const Track* track = mixer->track(stripId))
            inputButton.setButtonText(inputText(*language, track->firstInput, track->channels));
        soloButton.setToggleState(mixer->isSoloed(stripId), juce::dontSendNotification);
    }
    if (stripKind == StripKind::solo) {
        const bool preFader = mixer->soloMode() == SoloMode::preFader;
        preFaderButton.setToggleState(preFader, juce::dontSendNotification);
        postFaderButton.setToggleState(!preFader, juce::dontSendNotification);
        // The button takes the solo colours while something is soloed.
        clearButton.setToggleState(mixer->hasSolo(), juce::dontSendNotification);
    } else if (const MixerStrip* strip = mixer->strip(stripId)) {
        pan.setValue(strip->pan, juce::dontSendNotification);
        muteButton.setToggleState(strip->muted, juce::dontSendNotification);
    }
    fader.setValue(faderPosition(controls->fader, faderLevel()), juce::dontSendNotification);
    repaint();
}

void StripView::setSelected(bool isSelected) {
    if (selected != isSelected) {
        selected = isSelected;
        repaint(nameRow);
    }
}

void StripView::setDestination(const juce::String& text) {
    if (destination != text) {
        destination = text;
        repaint(destinationRow);
    }
}

void StripView::startRename() {
    if (stripKind != StripKind::track)
        return;
    nameEditor.setFont(font(theme->type.smallSize, theme->type.textWeight));
    nameEditor.setText(name(), false);
    nameEditor.setVisible(true);
    nameEditor.grabKeyboardFocus();
    nameEditor.selectAll();
}

void StripView::finishRename(bool keep) {
    if (!nameEditor.isVisible())
        return;
    nameEditor.setVisible(false);
    const juce::String newName = nameEditor.getText().trim();
    if (keep && newName.isNotEmpty())
        mixer->renameTrack(stripId, newName);
    repaint(nameRow);
}

void StripView::updateMeter(double seconds) { meter.update(seconds); }

void StripView::setButtonColours() {
    const ThemeColours& colours = theme->colours;
    muteButton.setColour(juce::TextButton::buttonOnColourId, colours.muteSurface);
    muteButton.setColour(juce::TextButton::textColourOnId, colours.muteText);
    for (juce::TextButton* button : {&soloButton, &clearButton}) {
        button->setColour(juce::TextButton::buttonOnColourId, colours.soloSurface);
        button->setColour(juce::TextButton::textColourOnId, colours.soloText);
    }
}

void StripView::updateLayout() {
    setButtonColours();
    pan.setArc(theme->controls.dialArc);
    pan.setTravel(theme->controls.stripFaderHeight);
    resized();
    repaint();
}

juce::Font StripView::font(float size, int weight) const {
    if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
        return look->textFont(size, weight);
    return {juce::FontOptions(size)};
}

juce::Font StripView::valueFont(float size) const {
    if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
        return look->valueFont(size);
    return {juce::FontOptions(size)};
}

ChannelStrip* StripView::channelStrip() const {
    if (stripKind == StripKind::solo)
        return &mixer->soloStrip();
    const MixerStrip* strip = mixer->strip(stripId);
    return strip != nullptr ? strip->strip.get() : nullptr;
}

juce::String StripView::name() const {
    switch (stripKind) {
    case StripKind::master:
        return language->text("mixer.master");
    case StripKind::solo:
        return language->text("mixer.solo");
    case StripKind::track:
        break;
    }
    const Track* track = mixer->track(stripId);
    return track != nullptr ? track->name : juce::String();
}

bool StripView::muted() const {
    const MixerStrip* strip = stripKind != StripKind::solo ? mixer->strip(stripId) : nullptr;
    return strip != nullptr && strip->muted;
}

double StripView::faderLevel() const {
    if (stripKind == StripKind::solo)
        return mixer->soloLevelDecibels();
    const MixerStrip* strip = mixer->strip(stripId);
    return strip != nullptr ? strip->faderDecibels : 0.0;
}

void StripView::showInputMenu() {
    const Track* track = mixer->track(stripId);
    if (track == nullptr)
        return;
    const int inputs = mixer->hardwareInputs();
    const std::set<int> used = mixer->usedInputs();
    const juce::Colour usedColour = theme->colours.secondaryText;
    // A mono input has the id 1 + input, a stereo pair 1 + inputs + its first input.
    const auto addInput = [&](juce::PopupMenu& menu, int first, int channels) {
        juce::PopupMenu::Item item(inputText(*language, first, channels));
        item.setID(1 + (channels == 2 ? inputs : 0) + first);
        item.setTicked(track->firstInput == first && track->channels == channels);
        if (used.contains(first) || (channels == 2 && used.contains(first + 1)))
            item.setColour(usedColour);
        menu.addItem(std::move(item));
    };
    juce::PopupMenu menu;
    menu.addSectionHeader(language->text("mixer.mono"));
    for (int input = 0; input < inputs; ++input)
        addInput(menu, input, 1);
    menu.addSectionHeader(language->text("mixer.stereo"));
    for (int input = 0; input + 1 < inputs; input += 2)
        addInput(menu, input, 2);

    const juce::Component::SafePointer<StripView> view(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(inputButton),
                       [view, inputs](int result) {
                           if (view == nullptr || result <= 0)
                               return;
                           const int index = result - 1;
                           const int channels = index < inputs ? 1 : 2;
                           const int first = index < inputs ? index : index - inputs;
                           if (view->mixer->setInput(view->stripId, first, channels)) {
                               view->refresh();
                               view->events.mixerChange();
                           }
                       });
}

void StripView::resized() {
    const ThemeGrid& grid = theme->grid;
    const ThemeControls& look = theme->controls;
    const std::array<int, 6>& space = grid.spacing;
    const int inset = space.at(0);
    juce::Rectangle<int> area = getLocalBounds();

    nameRow = area.removeFromTop(grid.stateControlHeight);
    nameEditor.setBounds(nameRow.reduced(static_cast<int>(grid.lineWidth)));

    juce::Rectangle<int> io = area.removeFromTop((2 * grid.stripControlHeight) + space.at(1))
                                  .reduced(inset, 0)
                                  .withTrimmedTop(space.at(0) / 2);
    labelRow = io.removeFromTop(grid.stripControlHeight);
    destinationRow = io.removeFromTop(grid.stripControlHeight);
    inputButton.setBounds(labelRow);
    const int switchWidth = labelRow.getWidth() / 2;
    const int overlap = static_cast<int>(grid.lineWidth);
    preFaderButton.setBounds(labelRow.withWidth(switchWidth + overlap));
    postFaderButton.setBounds(labelRow.withTrimmedLeft(switchWidth));

    const int dial = look.dialDiameters.at(1);
    juce::Rectangle<int> panArea = area.removeFromTop(dial + grid.stripControlHeight + space.at(1))
                                       .withTrimmedTop(space.at(0));
    pan.setBounds(panArea.removeFromTop(dial).withSizeKeepingCentre(dial, dial));
    panValueRow = panArea.removeFromTop(grid.stripControlHeight);
    clearButton.setBounds(
        juce::Rectangle<int>(labelRow.getWidth(), grid.stripControlHeight)
            .withCentre(pan.getBounds().getCentre().withX(getLocalBounds().getCentreX())));

    const juce::Rectangle<int> faderArea =
        area.removeFromTop(look.stripFaderHeight + space.at(1) + space.at(0))
            .withTrimmedTop(space.at(1))
            .withHeight(look.stripFaderHeight);
    const int meterWidth = MeterView::width(*theme);
    const int groupWidth = look.faderWidth + space.at(0) + meterWidth;
    juce::Rectangle<int> group = faderArea.withSizeKeepingCentre(groupWidth, faderArea.getHeight());
    fader.setBounds(group.removeFromLeft(look.faderWidth));
    meter.setBounds(group.removeFromRight(meterWidth));

    valueRow = area.removeFromTop(grid.stripControlHeight);

    const juce::Rectangle<int> buttons = area.removeFromTop(grid.stripControlHeight + space.at(1))
                                             .withTrimmedTop(space.at(0))
                                             .withHeight(grid.stripControlHeight);
    const int buttonWidth = grid.stateControlHeight;
    if (stripKind == StripKind::track) {
        const int both = (2 * buttonWidth) + space.at(0);
        juce::Rectangle<int> row = buttons.withSizeKeepingCentre(both, buttons.getHeight());
        muteButton.setBounds(row.removeFromLeft(buttonWidth));
        soloButton.setBounds(row.removeFromRight(buttonWidth));
    } else {
        muteButton.setBounds(buttons.withSizeKeepingCentre(buttonWidth, buttons.getHeight()));
    }
}

void StripView::paint(juce::Graphics& g) {
    const ThemeColours& colours = theme->colours;
    const ThemeType& type = theme->type;
    const int line = static_cast<int>(theme->grid.lineWidth);
    const int inset = theme->grid.spacing.at(0);

    g.setColour(colours.lineFaint);
    if (stripKind != StripKind::master)
        g.fillRect(getLocalBounds().removeFromRight(line));
    g.fillRect(destinationRow.getX() - inset, destinationRow.getBottom() + (inset / 2),
               getWidth() - line, line);

    if (!nameEditor.isVisible()) {
        juce::Colour text = muted() ? colours.secondaryText : colours.text;
        if (selected) {
            g.setColour(colours.selectionSurface);
            g.fillRect(nameRow.withTrimmedRight(stripKind != StripKind::master ? line : 0));
            text = colours.selectionText;
        }
        g.setColour(text);
        g.setFont(font(type.smallSize,
                       stripKind == StripKind::track ? type.textWeight : type.headingWeight));
        g.drawText(name(), nameRow.reduced(inset, 0), juce::Justification::centredLeft, true);
    }

    g.setFont(font(type.labelSize, type.textWeight));
    g.setColour(colours.secondaryText);
    if (stripKind == StripKind::master)
        g.drawText(language->text("mixer.main"), labelRow, juce::Justification::centredLeft, true);
    const juce::String target =
        stripKind == StripKind::track ? language->text("mixer.master") : destination;
    g.drawText(language->text("mixer.destination").replace("{destination}", target), destinationRow,
               juce::Justification::centredLeft, true);

    if (stripKind != StripKind::solo) {
        g.setFont(valueFont(type.labelSize));
        g.drawText(panText(*language, pan.getValue()), panValueRow, juce::Justification::centred,
                   false);
    }

    g.setColour(colours.text);
    g.setFont(valueFont(type.smallSize));
    g.drawText(levelText(*language, faderDecibels(controls->fader, fader.getValue())), valueRow,
               juce::Justification::centred, false);
}

void StripView::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu()) {
        events.menu(event.getScreenPosition());
    } else if (event.getNumberOfClicks() == 1) {
        events.click();
    }
}

void StripView::mouseDoubleClick(const juce::MouseEvent& event) {
    if (stripKind == StripKind::track && nameRow.contains(event.getPosition()))
        startRename();
}

} // namespace daw
