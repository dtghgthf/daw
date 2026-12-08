// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/MixerView.h"

#include "app/MixerLabels.h"
#include "app/ThemeLook.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace daw {

namespace {

constexpr std::array viewActions{Action::trackAdd, Action::trackRename, Action::trackDelete,
                                 Action::mixerShowSoloBus};

} // namespace

MixerView::MixerView(AudioEngine& audioEngine, Mixer& mixerToEdit, const Language& texts,
                     const Theme& look, const ControlsConfig& controlsConfig, const Icons& icons,
                     const ShortcutsConfig& shortcutsConfig,
                     juce::ApplicationCommandManager& commandManager, bool showSoloBus)
    : engine(&audioEngine), mixer(&mixerToEdit), language(&texts), theme(&look),
      controls(&controlsConfig), shortcuts(&shortcutsConfig), commands(&commandManager),
      soloBusVisible(showSoloBus), addButton(texts.text("action.track.add"), icons, "plus", look),
      soloView(mixerToEdit, StripKind::solo, daw::masterStrip, texts, look, controlsConfig,
               busEvents()),
      masterView(mixerToEdit, StripKind::master, daw::masterStrip, texts, look, controlsConfig,
                 busEvents()),
      frames(this, [this](double timestamp) { frame(timestamp); }) {
    trackView.setViewedComponent(&trackRow, false);
    trackView.setScrollBarsShown(false, true);
    trackRow.addMouseListener(this, false);
    addAndMakeVisible(trackView);

    addButton.onClick = [this] { performAction(Action::trackAdd, std::nullopt); };
    trackRow.addAndMakeVisible(addButton);
    emptyAddButton.setButtonText(texts.text("action.track.add"));
    emptyAddButton.onClick = [this] { performAction(Action::trackAdd, std::nullopt); };
    trackRow.addChildComponent(emptyAddButton);

    addChildComponent(soloView);
    soloView.setVisible(soloBusVisible);
    addAndMakeVisible(masterView);

    engine->deviceChanges().addChangeListener(this);
    outputCount = engine->outputNames().size();
    rebuildTracks();
    themeChanged();
}

MixerView::~MixerView() { engine->deviceChanges().removeChangeListener(this); }

void MixerView::changeListenerCallback([[maybe_unused]] juce::ChangeBroadcaster* source) {
    outputCount = engine->outputNames().size();
}

void MixerView::themeChanged() {
    const ThemeColours& colours = theme->colours;
    emptyAddButton.setColour(juce::TextButton::buttonColourId, colours.selectionSurface);
    emptyAddButton.setColour(juce::TextButton::textColourOffId, colours.selectionText);
    for (const auto& strip : trackStrips)
        strip->updateLayout();
    soloView.updateLayout();
    masterView.updateLayout();
    resized();
    repaint();
    sendLookAndFeelChange();
}

StripEvents MixerView::busEvents() {
    return {.click = [] {},
            .menu =
                [this](juce::Point<int> position) {
                    showMenu({Action::trackAdd, Action::mixerShowSoloBus}, position);
                },
            .mixerChange = [this] { refreshStrips(); }};
}

void MixerView::rebuildTracks() {
    trackStrips.clear();
    for (const Track& track : mixer->tracks()) {
        const StripId id = track.id;
        StripEvents events{
            .click = [this, id] { select(selected == id ? std::nullopt : std::optional(id)); },
            .menu =
                [this, id](juce::Point<int> position) {
                    select(id);
                    showMenu({Action::trackAdd, Action::trackRename, Action::trackDelete},
                             position);
                },
            .mixerChange = [this] { refreshStrips(); }};
        auto strip = std::make_unique<StripView>(*mixer, StripKind::track, id, *language, *theme,
                                                 *controls, std::move(events));
        strip->setSelected(selected == id);
        trackRow.addAndMakeVisible(*strip);
        trackStrips.push_back(std::move(strip));
    }
    addButton.setVisible(!trackStrips.empty());
    emptyAddButton.setVisible(trackStrips.empty());
    resized();
    repaint();
}

void MixerView::refreshStrips() {
    for (const auto& strip : trackStrips)
        strip->refresh();
    soloView.refresh();
    masterView.refresh();
}

void MixerView::select(std::optional<StripId> track) {
    selected = track;
    for (const auto& strip : trackStrips)
        strip->setSelected(strip->id() == selected);
}

StripView* MixerView::selectedStrip() const {
    const auto found = std::ranges::find_if(
        trackStrips, [this](const auto& strip) { return strip->id() == selected; });
    return found != trackStrips.end() ? found->get() : nullptr;
}

juce::Rectangle<int> MixerView::emptyTextArea() const {
    const ThemeGrid& grid = theme->grid;
    return trackView.getLocalBounds()
        .reduced(grid.spacing.at(3))
        .withHeight(2 * grid.textControlHeight);
}

void MixerView::resized() {
    const ThemeGrid& grid = theme->grid;
    juce::Rectangle<int> area = getLocalBounds();
    masterView.setBounds(area.removeFromRight(StripView::width(StripKind::master, *theme)));
    if (soloBusVisible)
        soloView.setBounds(area.removeFromRight(StripView::width(StripKind::solo, *theme)));
    area.removeFromRight(static_cast<int>(grid.lineWidth));
    trackView.setBounds(area);

    int left = 0;
    const int stripWidth = StripView::width(StripKind::track, *theme);
    const int addColumn = grid.textControlHeight + (2 * grid.spacing.at(1));
    const int contentWidth =
        (static_cast<int>(trackStrips.size()) * stripWidth) + (trackStrips.empty() ? 0 : addColumn);
    const bool scrolls = contentWidth > area.getWidth();
    const int height = area.getHeight() - (scrolls ? trackView.getScrollBarThickness() : 0);
    trackRow.setSize(std::max(contentWidth, area.getWidth()), height);
    for (const auto& strip : trackStrips) {
        strip->setBounds(left, 0, stripWidth, height);
        left += stripWidth;
    }
    addButton.setBounds(left + grid.spacing.at(1), 0, grid.textControlHeight,
                        grid.textControlHeight);

    const juce::Rectangle<int> text = emptyTextArea();
    const juce::Font buttonFont =
        emptyAddButton.getLookAndFeel().getTextButtonFont(emptyAddButton, grid.textControlHeight);
    const int buttonWidth =
        juce::GlyphArrangement::getStringWidthInt(buttonFont, emptyAddButton.getButtonText()) +
        (2 * grid.spacing.at(2));
    emptyAddButton.setBounds(text.getX(), text.getBottom() + grid.spacing.at(2), buttonWidth,
                             grid.textControlHeight);
}

void MixerView::paint(juce::Graphics& g) {
    g.fillAll(theme->colours.background);
    g.setColour(theme->colours.line);
    g.fillRect(trackView.getRight(), 0, static_cast<int>(theme->grid.lineWidth), getHeight());
    if (trackStrips.empty()) {
        const ThemeType& type = theme->type;
        if (const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel()))
            g.setFont(look->textFont(type.bodySize, type.textWeight));
        g.setColour(theme->colours.text);
        g.drawFittedText(language->text("mixer.empty"), emptyTextArea(),
                         juce::Justification::topLeft, 2);
    }
}

void MixerView::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu())
        showMenu({Action::trackAdd, Action::mixerShowSoloBus}, event.getScreenPosition());
}

juce::ApplicationCommandTarget* MixerView::getNextCommandTarget() { return nullptr; }

void MixerView::getAllCommands(juce::Array<juce::CommandID>& ids) {
    for (const Action action : viewActions)
        ids.add(static_cast<juce::CommandID>(action));
}

bool MixerView::isActive(Action action) const {
    return (action != Action::trackRename && action != Action::trackDelete) ||
           selectedStrip() != nullptr;
}

bool MixerView::isTicked(Action action) const {
    return action == Action::mixerShowSoloBus && soloBusVisible;
}

void MixerView::getCommandInfo(juce::CommandID id, juce::ApplicationCommandInfo& info) {
    const auto action = static_cast<Action>(id);
    info = commandInfo(action, *language, *shortcuts);
    info.setActive(isActive(action));
    info.setTicked(isTicked(action));
}

bool MixerView::perform(const InvocationInfo& info) {
    const auto action = static_cast<Action>(info.commandID);
    if (std::ranges::find(viewActions, action) == viewActions.end())
        return false;
    performAction(action, std::nullopt);
    return true;
}

juce::PopupMenu::Item MixerView::actionItem(Action action) const {
    const auto id = static_cast<juce::CommandID>(action);
    juce::PopupMenu::Item item(commandInfo(action, *language, *shortcuts).shortName);
    item.setID(id);
    item.setEnabled(isActive(action));
    item.setTicked(isTicked(action));
    const juce::Array<juce::KeyPress> keys =
        commands->getKeyMappings()->getKeyPressesAssignedToCommand(id);
    if (!keys.isEmpty())
        item.shortcutKeyDescription = keys.getFirst().getTextDescriptionWithIcons();
    return item;
}

void MixerView::showMenu(const std::vector<Action>& actions, juce::Point<int> screenPosition) {
    juce::PopupMenu menu;
    for (std::size_t index = 0; index < actions.size(); ++index) {
        // The first item, "Add track", stands apart from the rest.
        if (index == 1)
            menu.addSeparator();
        menu.addItem(actionItem(actions.at(index)));
    }
    const juce::Component::SafePointer<MixerView> view(this);
    const juce::Rectangle<int> anchor(screenPosition, screenPosition.translated(1, 1));
    menu.showMenuAsync(juce::PopupMenu::Options(), [view, anchor](int result) {
        if (view != nullptr && result > 0)
            view->performAction(static_cast<Action>(result), anchor);
    });
}

void MixerView::performAction(Action action, std::optional<juce::Rectangle<int>> anchor) {
    switch (action) {
    case Action::trackAdd:
        if (!anchor.has_value()) {
            trackView.setViewPositionProportionately(1.0, 0.0);
            anchor = trackStrips.empty() ? emptyAddButton.getScreenBounds()
                                         : addButton.getScreenBounds();
        }
        openAddTrack(*anchor);
        return;
    case Action::trackRename:
        if (StripView* strip = selectedStrip())
            strip->startRename();
        return;
    case Action::trackDelete:
        if (const StripView* strip = selectedStrip()) {
            mixer->removeTrack(strip->id());
            selected.reset();
            rebuildTracks();
            refreshStrips();
        }
        return;
    case Action::mixerShowSoloBus:
        setSoloBusVisible(!soloBusVisible);
        return;
    case Action::appSettings:
    case Action::viewRouting:
    case Action::viewTheme:
        return;
    }
}

void MixerView::openAddTrack(juce::Rectangle<int> screenArea) {
    // JUCE's modal manager owns the call-out and may delete it after the view.
    const juce::Component::SafePointer<MixerView> view(this);
    auto panel = std::make_unique<AddTrackPanel>(*language, *theme, mixer->hardwareInputs(),
                                                 mixer->usedInputs(),
                                                 [view](const std::vector<NewTrack>& tracks) {
                                                     if (view != nullptr)
                                                         view->addTracks(tracks);
                                                 });
    juce::Component* const window = getTopLevelComponent();
    juce::CallOutBox::launchAsynchronously(std::move(panel),
                                           window->getLocalArea(nullptr, screenArea), window);
}

void MixerView::addTracks(const std::vector<NewTrack>& tracks) {
    for (const NewTrack& track : tracks) {
        if (const std::optional<StripId> id =
                mixer->addTrack(track.name, track.firstInput, track.channels))
            selected = id;
    }
    rebuildTracks();
    trackView.setViewPositionProportionately(1.0, 0.0);
}

void MixerView::setSoloBusVisible(bool visible) {
    soloBusVisible = visible;
    soloView.setVisible(visible);
    resized();
    repaint();
}

void MixerView::frame(double timestamp) {
    const double seconds = lastFrame.has_value() ? std::max(0.0, timestamp - *lastFrame) : 0.0;
    lastFrame = timestamp;
    for (const auto& strip : trackStrips)
        strip->updateMeter(seconds);
    masterView.updateMeter(seconds);
    masterView.setDestination(destinationOf(mixer->masterOutput(0), mixer->masterOutput(1)));
    // The hidden solo bus takes its peaks too, so that it starts from the present when it shows.
    soloView.updateMeter(seconds);
    if (soloBusVisible)
        soloView.setDestination(destinationOf(mixer->soloOutput(0), mixer->soloOutput(1)));
}

juce::String MixerView::destinationOf(OutputChannel left, OutputChannel right) const {
    std::vector<int> outputs;
    for (int output = 0; output < outputCount; ++output) {
        if (engine->isConnected(left, output) || engine->isConnected(right, output))
            outputs.push_back(output);
    }
    return outputsText(*language, outputs);
}

} // namespace daw
