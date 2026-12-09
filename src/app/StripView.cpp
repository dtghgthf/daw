// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/StripView.h"

#include "app/MixerLabels.h"
#include "app/ThemeLook.h"

#include <cmath>
#include <cstddef>
#include <set>
#include <utility>

namespace daw {

namespace {

// The radio group of the PFL and AFL buttons, and of a bus's Pre and Post.
constexpr int tapGroup = 1;

// The ids of the output menu; a bus has busOutputs plus its position in the mixer.
constexpr int masterOutputItem = 1;
constexpr int noOutputItem = 2;
constexpr int routingItem = 3;
constexpr int busOutputs = 10;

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
        if (stripKind == StripKind::solo) {
            mixer->setSoloLevel(decibels);
        } else if (const std::optional<StripId> bus = sendBus()) {
            // A send the mixer refuses stays at minus infinity.
            if (!mixer->setSend(stripId, *bus, decibels))
                fader.setValue(0.0, juce::dontSendNotification);
            // The send rows and the count of sends show it, and so do the rows it blocks.
            events.mixerChange();
        } else {
            mixer->setFader(stripId, decibels);
        }
        repaint(valueRow);
    };
    addAndMakeVisible(fader);
    addAndMakeVisible(meter);

    if (kind != StripKind::solo) {
        pan.onValueChange = [this] {
            if (const std::optional<StripId> bus = panSendBus())
                mixer->setSendPan(stripId, *bus, pan.getValue());
            else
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

    if (hasSends())
        setUpChannel();
    if (kind == StripKind::solo || kind == StripKind::bus)
        setUpTapButtons();

    if (kind == StripKind::solo) {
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

void StripView::setUpChannel() {
    outputButton.onClick = [this] { showOutputMenu(); };
    addAndMakeVisible(outputButton);
    soloButton.setButtonText(language->text("mixer.soloButton"));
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

    if (stripKind == StripKind::track) {
        inputButton.onClick = [this] { showInputMenu(); };
        addAndMakeVisible(inputButton);
    }

    if (stripKind == StripKind::bus) {
        fadersButton.setButtonText(language->text("mixer.onFaders"));
        fadersButton.onClick = [this] { events.fadersClick(); };
        addAndMakeVisible(fadersButton);
    }
}

void StripView::setUpTapButtons() {
    const bool solo = stripKind == StripKind::solo;
    preFaderButton.setButtonText(language->text(solo ? "mixer.preFader" : "mixer.sendsPre"));
    postFaderButton.setButtonText(language->text(solo ? "mixer.postFader" : "mixer.sendsPost"));
    for (juce::TextButton* button : {&preFaderButton, &postFaderButton}) {
        button->setClickingTogglesState(true);
        button->setRadioGroupId(tapGroup);
        addAndMakeVisible(*button);
    }
    preFaderButton.setConnectedEdges(juce::Button::ConnectedOnRight);
    postFaderButton.setConnectedEdges(juce::Button::ConnectedOnLeft);
    preFaderButton.onClick = [this, solo] {
        if (!preFaderButton.getToggleState())
            return;
        if (solo) {
            mixer->setSoloMode(SoloMode::preFader);
        } else {
            mixer->setSendTap(stripId, SendTap::preFader);
            events.mixerChange();
        }
    };
    postFaderButton.onClick = [this, solo] {
        if (!postFaderButton.getToggleState())
            return;
        if (solo) {
            mixer->setSoloMode(SoloMode::postFader);
        } else {
            mixer->setSendTap(stripId, SendTap::postFader);
            events.mixerChange();
        }
    };
}

int StripView::width(StripKind kind, const Theme& theme) {
    return kind == StripKind::master ? theme.controls.masterStripWidth
                                     : theme.controls.channelStripWidth;
}

bool StripView::hasSends() const {
    return stripKind == StripKind::track || stripKind == StripKind::bus;
}

std::optional<StripId> StripView::sendBus() const {
    if (!fadersBus || !hasSends() || stripId == *fadersBus)
        return std::nullopt;
    const StripId bus = *fadersBus;
    if (std::isinf(mixer->sendDecibels(stripId, bus)) && !mixer->canFeed(stripId, bus))
        return std::nullopt;
    return bus;
}

std::optional<StripId> StripView::panSendBus() const {
    const std::optional<StripId> bus = sendBus();
    if (!bus)
        return std::nullopt;
    const Bus* found = mixer->bus(*bus);
    return found != nullptr && found->sendTap == SendTap::preFader ? bus : std::nullopt;
}

void StripView::refresh() {
    if (stripKind == StripKind::track) {
        if (const Track* track = mixer->track(stripId))
            inputButton.setButtonText(inputText(*language, track->firstInput, track->channels));
    }
    if (hasSends()) {
        soloButton.setToggleState(mixer->isSoloed(stripId), juce::dontSendNotification);
        outputButton.setButtonText(
            language->text("mixer.destination").replace("{destination}", outputName()));
        fadersButton.setToggleState(fadersBus == stripId, juce::dontSendNotification);
    }
    if (stripKind == StripKind::bus) {
        if (const Bus* bus = mixer->bus(stripId)) {
            const bool preFader = bus->sendTap == SendTap::preFader;
            preFaderButton.setToggleState(preFader, juce::dontSendNotification);
            postFaderButton.setToggleState(!preFader, juce::dontSendNotification);
        }
    }
    if (stripKind == StripKind::solo) {
        const bool preFader = mixer->soloMode() == SoloMode::preFader;
        preFaderButton.setToggleState(preFader, juce::dontSendNotification);
        postFaderButton.setToggleState(!preFader, juce::dontSendNotification);
        // The button takes the solo colours while something is soloed.
        clearButton.setToggleState(mixer->hasSolo(), juce::dontSendNotification);
    } else if (const MixerStrip* strip = mixer->strip(stripId)) {
        const std::optional<StripId> bus = panSendBus();
        pan.setValue(bus ? mixer->sendPan(stripId, *bus) : strip->pan, juce::dontSendNotification);
        muteButton.setToggleState(strip->muted, juce::dontSendNotification);
    }
    fader.setValue(faderPosition(controls->fader, faderLevel()), juce::dontSendNotification);
    for (const auto& send : sends)
        send->repaint();
    repaint();
}

void StripView::setSelected(bool isSelected) {
    if (selected != isSelected) {
        selected = isSelected;
        repaint(nameRow);
    }
}

void StripView::setDestination(const juce::String& text) {
    if (destination == text)
        return;
    destination = text;
    if (hasSends())
        refresh();
    else
        repaint(destinationRow);
}

void StripView::setSends(bool open, int rows) {
    sendsOpen = open && hasSends();
    sendRows = rows;
    sends.clear();
    if (sendsOpen) {
        for (const Bus& bus : mixer->buses()) {
            // A bus leaves its own row empty.
            if (bus.id == stripId) {
                sends.push_back(nullptr);
                continue;
            }
            auto row = std::make_unique<SendRow>(*mixer, stripId, bus.id, *language, *theme,
                                                 controls->fader, [this] {
                                                     repaint(sendsRow);
                                                     events.mixerChange();
                                                 });
            addAndMakeVisible(*row);
            sends.push_back(std::move(row));
        }
    }
    resized();
    repaint();
}

void StripView::setFadersBus(std::optional<StripId> bus) {
    fadersBus = bus;
    refresh();
    resized();
}

void StripView::startRename() {
    if (!hasSends())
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
    if (keep && newName.isNotEmpty()) {
        mixer->renameStrip(stripId, newName);
        events.mixerChange();
    }
    repaint(nameRow);
}

void StripView::updateMeter(double seconds) { meter.update(seconds); }

void StripView::setButtonColours() {
    const ThemeColours& colours = theme->colours;
    // An active "On faders" is inverted like an active mute.
    for (juce::TextButton* button : {&muteButton, &fadersButton}) {
        button->setColour(juce::TextButton::buttonOnColourId, colours.muteSurface);
        button->setColour(juce::TextButton::textColourOnId, colours.muteText);
    }
    for (juce::TextButton* button : {&soloButton, &clearButton}) {
        button->setColour(juce::TextButton::buttonOnColourId, colours.soloSurface);
        button->setColour(juce::TextButton::textColourOnId, colours.soloText);
    }
    outputButton.setColour(juce::TextButton::textColourOffId, colours.secondaryText);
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
    case StripKind::bus:
        if (const Bus* bus = mixer->bus(stripId))
            return bus->name;
        return {};
    case StripKind::track:
        break;
    }
    const Track* track = mixer->track(stripId);
    return track != nullptr ? track->name : juce::String();
}

juce::String StripView::outputName() const {
    const MixerStrip* strip = mixer->strip(stripId);
    if (strip == nullptr)
        return {};
    if (!strip->output)
        return stripKind == StripKind::bus ? destination : language->text("mixer.noOutput");
    if (*strip->output == masterStrip)
        return language->text("mixer.master");
    const Bus* bus = mixer->bus(*strip->output);
    return bus != nullptr ? bus->name : juce::String();
}

bool StripView::muted() const {
    const MixerStrip* strip = stripKind != StripKind::solo ? mixer->strip(stripId) : nullptr;
    return strip != nullptr && strip->muted;
}

double StripView::faderLevel() const {
    if (stripKind == StripKind::solo)
        return mixer->soloLevelDecibels();
    if (const std::optional<StripId> bus = sendBus())
        return mixer->sendDecibels(stripId, *bus);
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

void StripView::showOutputMenu() {
    const MixerStrip* strip = mixer->strip(stripId);
    if (strip == nullptr)
        return;
    juce::PopupMenu menu;
    menu.addItem(masterOutputItem, language->text("mixer.master"), true,
                 strip->output == masterStrip);
    const std::vector<Bus>& buses = mixer->buses();
    if (buses.size() > (stripKind == StripKind::bus ? 1U : 0U))
        menu.addSectionHeader(language->text("mixer.buses"));
    for (std::size_t index = 0; index < buses.size(); ++index) {
        const Bus& bus = buses.at(index);
        if (bus.id == stripId)
            continue;
        // A bus that feeds this strip can't be its output.
        menu.addItem(busOutputs + static_cast<int>(index), bus.name,
                     strip->output == bus.id || mixer->canFeed(stripId, bus.id),
                     strip->output == bus.id);
    }
    menu.addSeparator();
    menu.addItem(noOutputItem, language->text("mixer.noOutput"), true, !strip->output);
    menu.addSeparator();
    menu.addItem(routingItem, language->text("action.view.routing"));

    const juce::Component::SafePointer<StripView> view(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(outputButton),
                       [view](int result) {
                           if (view == nullptr || result <= 0)
                               return;
                           if (result == routingItem) {
                               view->events.showRouting();
                               return;
                           }
                           std::optional<StripId> output;
                           if (result == masterOutputItem) {
                               output = masterStrip;
                           } else if (result >= busOutputs) {
                               const std::vector<Bus>& all = view->mixer->buses();
                               const auto index = static_cast<std::size_t>(result - busOutputs);
                               if (index >= all.size())
                                   return;
                               output = all.at(index).id;
                           }
                           if (view->mixer->setOutput(view->stripId, output)) {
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
    outputButton.setBounds(destinationRow);
    const int switchWidth = labelRow.getWidth() / 2;
    const int overlap = static_cast<int>(grid.lineWidth);
    preFaderButton.setBounds(labelRow.withWidth(switchWidth + overlap));
    postFaderButton.setBounds(labelRow.withTrimmedLeft(switchWidth));

    // Every strip keeps the rows of the sends, so that the faders stay at one height.
    sendsRow = area.removeFromTop(look.sendsRowHeight);
    sendsArea = area.removeFromTop(sendRows * look.sendRowHeight);
    juce::Rectangle<int> rows = sendsArea;
    for (const auto& send : sends) {
        const juce::Rectangle<int> row = rows.removeFromTop(look.sendRowHeight);
        if (send != nullptr)
            send->setBounds(row);
    }
    const juce::Rectangle<int> fadersRow =
        area.removeFromTop(grid.stripControlHeight + (2 * space.at(0)));
    fadersButton.setBounds(fadersRow.reduced(inset, space.at(0)));

    const int dial = look.dialDiameters.at(1);
    // While the faders set sends, every strip keeps a row for its own pan below the value.
    const int ownPan = fadersBus ? grid.stripControlHeight : 0;
    juce::Rectangle<int> panArea =
        area.removeFromTop(dial + grid.stripControlHeight + ownPan + space.at(1))
            .withTrimmedTop(space.at(0));
    pan.setBounds(panArea.removeFromTop(dial).withSizeKeepingCentre(dial, dial));
    panValueRow = panArea.removeFromTop(grid.stripControlHeight);
    ownPanRow = panArea.removeFromTop(ownPan);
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
    ownLevelRow = area.removeFromTop(fadersBus ? grid.stripControlHeight : 0);

    const juce::Rectangle<int> buttons = area.removeFromTop(grid.stripControlHeight + space.at(1))
                                             .withTrimmedTop(space.at(0))
                                             .withHeight(grid.stripControlHeight);
    const int buttonWidth = grid.stateControlHeight;
    if (hasSends()) {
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
    const int lineLength = getWidth() - line;

    g.setColour(colours.lineFaint);
    if (stripKind != StripKind::master)
        g.fillRect(getLocalBounds().removeFromRight(line));
    for (const int y : {sendsRow.getY(), sendsRow.getBottom(), sendsArea.getBottom()})
        g.fillRect(juce::Rectangle<int>(0, y - line, lineLength, line));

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
    if (!hasSends()) {
        g.drawText(language->text("mixer.destination").replace("{destination}", destination),
                   destinationRow, juce::Justification::centredLeft, true);
    }

    if (hasSends())
        paintSendsHeader(g);

    if (stripKind != StripKind::solo) {
        g.setColour(colours.secondaryText);
        g.setFont(valueFont(type.labelSize));
        g.drawText(panText(*language, pan.getValue()), panValueRow, juce::Justification::centred,
                   false);
    }

    g.setColour(colours.text);
    g.setFont(valueFont(type.smallSize));
    g.drawText(levelText(*language, faderDecibels(controls->fader, fader.getValue())), valueRow,
               juce::Justification::centred, false);
    const MixerStrip* strip = mixer->strip(stripId);
    if (strip != nullptr && sendBus()) {
        g.setColour(colours.secondaryText);
        g.setFont(valueFont(type.labelSize));
        g.drawText(levelText(*language, strip->faderDecibels), ownLevelRow,
                   juce::Justification::centred, false);
        if (panSendBus())
            g.drawText(panText(*language, strip->pan), ownPanRow, juce::Justification::centred,
                       false);
    }
}

void StripView::paintSendsHeader(juce::Graphics& g) const {
    const ThemeColours& colours = theme->colours;
    const ThemeType& type = theme->type;
    const int inset = theme->grid.spacing.at(0);
    const juce::Rectangle<int> row = sendsRow.reduced(inset, 0);
    g.setColour(sendsOpen ? colours.text : colours.secondaryText);
    g.setFont(font(type.labelSize, type.labelWeight).withExtraKerningFactor(type.labelSpacing));
    g.drawText(language->text("mixer.sends").toUpperCase(), row, juce::Justification::centredLeft,
               true);
    int count = 0;
    for (const Bus& bus : mixer->buses()) {
        if (!std::isinf(mixer->sendDecibels(stripId, bus.id)))
            ++count;
    }
    if (count > 0) {
        g.setColour(colours.text);
        g.setFont(valueFont(type.labelSize));
        g.drawText(juce::String(count), row, juce::Justification::centredRight, false);
    }
}

void StripView::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu()) {
        events.menu(event.getScreenPosition());
    } else if (hasSends() && sendsRow.contains(event.getPosition())) {
        events.sendsClick(event.mods.isAltDown());
    } else if (event.getNumberOfClicks() == 1) {
        events.click();
    }
}

void StripView::mouseDoubleClick(const juce::MouseEvent& event) {
    if (hasSends() && nameRow.contains(event.getPosition()))
        startRename();
}

} // namespace daw
