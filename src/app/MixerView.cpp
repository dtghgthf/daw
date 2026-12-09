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

constexpr std::array viewActions{Action::trackAdd,         Action::busAdd,
                                 Action::stripRename,      Action::stripDelete,
                                 Action::mixerShowSoloBus, Action::mixerFixBuses};
constexpr std::array mixerActions{Action::trackAdd, Action::busAdd, Action::mixerShowSoloBus,
                                  Action::mixerFixBuses};

} // namespace

MixerView::MixerView(AudioEngine& audioEngine, Mixer& mixerToEdit, const Language& texts,
                     const Theme& look, const ControlsConfig& controlsConfig, const Icons& icons,
                     const ShortcutsConfig& shortcutsConfig,
                     juce::ApplicationCommandManager& commandManager, bool showSoloBus,
                     bool fixBuses)
    : engine(&audioEngine), mixer(&mixerToEdit), language(&texts), theme(&look),
      controls(&controlsConfig), shortcuts(&shortcutsConfig), commands(&commandManager),
      soloBusVisible(showSoloBus), busesFixed(fixBuses),
      addButton(texts.text("mixer.addStrip"), icons, "plus", look),
      soloView(mixerToEdit, StripKind::solo, daw::masterStrip, texts, look, controlsConfig,
               fixedEvents()),
      masterView(mixerToEdit, StripKind::master, daw::masterStrip, texts, look, controlsConfig,
                 fixedEvents()),
      frames(this, [this](double timestamp) { frame(timestamp); }) {
    for (juce::Viewport* view : {&trackView, &busView}) {
        view->setScrollBarsShown(false, true);
        addAndMakeVisible(*view);
    }
    trackView.setViewedComponent(&trackRow, false);
    busView.setViewedComponent(&busRow, false);
    trackRow.addMouseListener(this, false);
    busRow.addMouseListener(this, false);

    addButton.onClick = [this] { showAddMenu(); };
    trackRow.addAndMakeVisible(addButton);
    emptyAddButton.setButtonText(texts.text("action.track.add"));
    emptyAddButton.onClick = [this] { performAction(Action::trackAdd, std::nullopt); };
    trackRow.addChildComponent(emptyAddButton);

    backToMixButton.setButtonText(texts.text("mixer.backToMix"));
    backToMixButton.onClick = [this] { setFadersBus(std::nullopt); };
    addChildComponent(backToMixButton);

    addChildComponent(soloView);
    soloView.setVisible(soloBusVisible);
    addAndMakeVisible(masterView);

    engine->deviceChanges().addChangeListener(this);
    outputCount = engine->outputNames().size();
    rebuildStrips();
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
    backToMixButton.setColour(juce::TextButton::buttonColourId, colours.selectionSurface);
    backToMixButton.setColour(juce::TextButton::textColourOffId, colours.selectionText);
    for (StripView* strip : allStrips())
        strip->updateLayout();
    resized();
    repaint();
    sendLookAndFeelChange();
}

StripEvents MixerView::fixedEvents() {
    return {.click = [] {},
            .menu =
                [this](juce::Point<int> position) {
                    showMenu({mixerActions.begin(), mixerActions.end()}, position);
                },
            .mixerChange = [this] { refreshStrips(); },
            .sendsClick = [](bool) {},
            .fadersClick = [] {},
            .showRouting = [] {}};
}

StripEvents MixerView::channelEvents(StripId id) {
    return {.click = [this, id] { select(selected == id ? std::nullopt : std::optional(id)); },
            .menu =
                [this, id](juce::Point<int> position) {
                    select(id);
                    showMenu({Action::trackAdd, Action::busAdd, Action::stripRename,
                              Action::stripDelete},
                             position);
                },
            .mixerChange = [this] { refreshStrips(); },
            .sendsClick = [this, id](bool allStrips) { toggleSends(id, allStrips); },
            .fadersClick =
                [this, id] { setFadersBus(fadersBus == id ? std::nullopt : std::optional(id)); },
            .showRouting =
                [this] {
                    commands->invokeDirectly(static_cast<juce::CommandID>(Action::viewRouting),
                                             true);
                }};
}

void MixerView::rebuildStrips() {
    trackStrips.clear();
    busStrips.clear();
    for (const Track& track : mixer->tracks()) {
        trackStrips.push_back(std::make_unique<StripView>(*mixer, StripKind::track, track.id,
                                                          *language, *theme, *controls,
                                                          channelEvents(track.id)));
        trackRow.addAndMakeVisible(*trackStrips.back());
    }
    for (const Bus& bus : mixer->buses()) {
        busStrips.push_back(std::make_unique<StripView>(*mixer, StripKind::bus, bus.id, *language,
                                                        *theme, *controls, channelEvents(bus.id)));
        (busesFixed ? busRow : trackRow).addAndMakeVisible(*busStrips.back());
    }
    // A strip that was deleted leaves no open sends behind.
    std::erase_if(openSends, [this](StripId id) { return mixer->strip(id) == nullptr; });
    if (fadersBus && mixer->bus(*fadersBus) == nullptr)
        fadersBus.reset();

    const bool empty = trackStrips.empty() && busStrips.empty();
    addButton.setVisible(!empty);
    emptyAddButton.setVisible(empty);
    select(selected);
    updateSends();
    setFadersBus(fadersBus);
}

void MixerView::refreshStrips() {
    for (StripView* strip : allStrips())
        strip->refresh();
    repaint(band);
}

std::vector<StripView*> MixerView::allStrips() {
    std::vector<StripView*> strips;
    strips.reserve(trackStrips.size() + busStrips.size() + 2);
    for (const auto& strip : trackStrips)
        strips.push_back(strip.get());
    for (const auto& strip : busStrips)
        strips.push_back(strip.get());
    strips.push_back(&soloView);
    strips.push_back(&masterView);
    return strips;
}

void MixerView::select(std::optional<StripId> strip) {
    selected = strip;
    for (const auto& view : trackStrips)
        view->setSelected(view->id() == selected);
    for (const auto& view : busStrips)
        view->setSelected(view->id() == selected);
}

StripView* MixerView::selectedStrip() const {
    if (!selected)
        return nullptr;
    for (const auto* strips : {&trackStrips, &busStrips}) {
        const auto found = std::ranges::find_if(
            *strips, [this](const auto& strip) { return strip->id() == selected; });
        if (found != strips->end())
            return found->get();
    }
    return nullptr;
}

void MixerView::toggleSends(StripId id, bool allStrips) {
    if (allStrips) {
        // Alt-click closes every strip's sends if any is open, and opens all of them otherwise.
        const bool open = openSends.empty();
        openSends.clear();
        if (open) {
            for (const Track& track : mixer->tracks())
                openSends.insert(track.id);
            for (const Bus& bus : mixer->buses())
                openSends.insert(bus.id);
        }
    } else if (openSends.erase(id) == 0) {
        openSends.insert(id);
    }
    updateSends();
}

void MixerView::updateSends() {
    // Every strip keeps the rows free while one shows its sends, so that the faders stay level.
    const int rows = openSends.empty() ? 0 : static_cast<int>(mixer->buses().size());
    for (StripView* strip : allStrips())
        strip->setSends(openSends.contains(strip->id()), rows);
    resized();
    repaint();
}

void MixerView::setFadersBus(std::optional<StripId> bus) {
    fadersBus = bus;
    for (StripView* strip : allStrips())
        strip->setFadersBus(bus);
    backToMixButton.setVisible(bus.has_value());
    resized();
    repaint();
}

juce::Rectangle<int> MixerView::emptyTextArea() const {
    const ThemeGrid& grid = theme->grid;
    return trackView.getLocalBounds()
        .reduced(grid.spacing.at(3))
        .withHeight(2 * grid.textControlHeight);
}

void MixerView::resized() {
    const ThemeGrid& grid = theme->grid;
    const int line = static_cast<int>(grid.lineWidth);
    juce::Rectangle<int> area = getLocalBounds();

    band = fadersBus ? area.removeFromTop(grid.textControlHeight + (2 * grid.spacing.at(0)))
                     : juce::Rectangle<int>();
    const juce::Rectangle<int> bandContent = band.reduced(grid.spacing.at(1), grid.spacing.at(0));
    const juce::Font buttonFont = backToMixButton.getLookAndFeel().getTextButtonFont(
        backToMixButton, bandContent.getHeight());
    backToMixButton.setBounds(bandContent.withTrimmedLeft(
        bandContent.getWidth() -
        juce::GlyphArrangement::getStringWidthInt(buttonFont, backToMixButton.getButtonText()) -
        (2 * grid.spacing.at(2))));

    masterView.setBounds(area.removeFromRight(StripView::width(StripKind::master, *theme)));
    if (soloBusVisible)
        soloView.setBounds(area.removeFromRight(StripView::width(StripKind::solo, *theme)));
    area.removeFromRight(line);

    const int stripWidth = StripView::width(StripKind::track, *theme);
    const auto placeRow = [](juce::Viewport& view, juce::Component& row, int contentWidth) {
        const bool scrolls = contentWidth > view.getWidth();
        const int height = view.getHeight() - (scrolls ? view.getScrollBarThickness() : 0);
        row.setSize(std::max(contentWidth, view.getWidth()), height);
        return height;
    };

    // Fixed buses take at most half of the room left of the solo bus, and scroll beyond it.
    const auto buses = static_cast<int>(busStrips.size());
    busView.setVisible(busesFixed && buses > 0);
    if (busView.isVisible()) {
        busView.setBounds(area.removeFromRight(std::min(buses * stripWidth, area.getWidth() / 2)));
        area.removeFromRight(line);
        const int height = placeRow(busView, busRow, buses * stripWidth);
        int left = 0;
        for (const auto& strip : busStrips) {
            strip->setBounds(left, 0, stripWidth, height);
            left += stripWidth;
        }
    }
    trackView.setBounds(area);

    const int addColumn = grid.textControlHeight + (2 * grid.spacing.at(1));
    const auto rowStrips = static_cast<int>(trackStrips.size()) + (busesFixed ? 0 : buses);
    const bool empty = trackStrips.empty() && busStrips.empty();
    const int height =
        placeRow(trackView, trackRow, (rowStrips * stripWidth) + (empty ? 0 : addColumn));
    int left = 0;
    for (const auto& strip : trackStrips) {
        strip->setBounds(left, 0, stripWidth, height);
        left += stripWidth;
    }
    if (!busesFixed) {
        for (const auto& strip : busStrips) {
            strip->setBounds(left, 0, stripWidth, height);
            left += stripWidth;
        }
    }
    addButton.setBounds(left + grid.spacing.at(1), 0, grid.textControlHeight,
                        grid.textControlHeight);

    const juce::Rectangle<int> text = emptyTextArea();
    const juce::Font emptyFont =
        emptyAddButton.getLookAndFeel().getTextButtonFont(emptyAddButton, grid.textControlHeight);
    const int buttonWidth =
        juce::GlyphArrangement::getStringWidthInt(emptyFont, emptyAddButton.getButtonText()) +
        (2 * grid.spacing.at(2));
    emptyAddButton.setBounds(text.getX(), text.getBottom() + grid.spacing.at(2), buttonWidth,
                             grid.textControlHeight);
}

void MixerView::paint(juce::Graphics& g) {
    const ThemeColours& colours = theme->colours;
    const ThemeType& type = theme->type;
    const int line = static_cast<int>(theme->grid.lineWidth);
    const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel());
    g.fillAll(colours.background);
    g.setColour(colours.line);
    g.fillRect(trackView.getRight(), trackView.getY(), line, trackView.getHeight());
    if (busView.isVisible())
        g.fillRect(busView.getRight(), busView.getY(), line, busView.getHeight());

    if (fadersBus) {
        if (const Bus* bus = mixer->bus(*fadersBus); bus != nullptr && look != nullptr) {
            g.setColour(colours.selectionSurface);
            g.fillRect(band);
            const juce::String before =
                language->text("mixer.fadersBus").upToFirstOccurrenceOf("{bus}", false, false);
            const juce::String after =
                language->text("mixer.fadersBus").fromFirstOccurrenceOf("{bus}", false, false);
            juce::AttributedString text;
            const juce::Font regular = look->textFont(type.bodySize, type.textWeight);
            text.append(before, regular, colours.selectionText);
            text.append(bus->name, look->textFont(type.bodySize, type.headingWeight),
                        colours.selectionText);
            text.append(after, regular, colours.selectionText);
            text.setJustification(juce::Justification::centredLeft);
            text.draw(g, band.reduced(theme->grid.spacing.at(1), 0)
                             .withTrimmedRight(backToMixButton.getWidth())
                             .toFloat());
        }
    }

    if (trackStrips.empty() && busStrips.empty()) {
        if (look != nullptr)
            g.setFont(look->textFont(type.bodySize, type.textWeight));
        g.setColour(colours.text);
        g.drawFittedText(language->text("mixer.empty"),
                         emptyTextArea().translated(trackView.getX(), trackView.getY()),
                         juce::Justification::topLeft, 2);
    }
}

void MixerView::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu())
        showMenu({mixerActions.begin(), mixerActions.end()}, event.getScreenPosition());
}

juce::ApplicationCommandTarget* MixerView::getNextCommandTarget() { return nullptr; }

void MixerView::getAllCommands(juce::Array<juce::CommandID>& ids) {
    for (const Action action : viewActions)
        ids.add(static_cast<juce::CommandID>(action));
}

bool MixerView::isActive(Action action) const {
    return (action != Action::stripRename && action != Action::stripDelete) ||
           selectedStrip() != nullptr;
}

bool MixerView::isTicked(Action action) const {
    return (action == Action::mixerShowSoloBus && soloBusVisible) ||
           (action == Action::mixerFixBuses && busesFixed);
}

juce::String MixerView::actionName(Action action) const {
    const bool bus = selected && mixer->bus(*selected) != nullptr;
    if (action == Action::stripRename)
        return language->text(bus ? "mixer.renameBus" : "mixer.renameTrack");
    if (action == Action::stripDelete)
        return language->text(bus ? "mixer.deleteBus" : "mixer.deleteTrack");
    return commandInfo(action, *language, *shortcuts).shortName;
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
    juce::PopupMenu::Item item(actionName(action));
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
        if (index == 2)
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

void MixerView::showAddMenu() {
    juce::PopupMenu menu;
    menu.addItem(actionItem(Action::trackAdd));
    menu.addItem(actionItem(Action::busAdd));
    const juce::Component::SafePointer<MixerView> view(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addButton),
                       [view](int result) {
                           if (view != nullptr && result > 0)
                               view->performAction(static_cast<Action>(result), std::nullopt);
                       });
}

void MixerView::performAction(Action action, std::optional<juce::Rectangle<int>> anchor) {
    switch (action) {
    case Action::trackAdd:
        if (!anchor.has_value()) {
            trackView.setViewPositionProportionately(1.0, 0.0);
            anchor = trackStrips.empty() && busStrips.empty() ? emptyAddButton.getScreenBounds()
                                                              : addButton.getScreenBounds();
        }
        openAddTrack(*anchor);
        return;
    case Action::busAdd:
        addBus();
        return;
    case Action::stripRename:
        if (StripView* strip = selectedStrip())
            strip->startRename();
        return;
    case Action::stripDelete:
        if (const StripView* strip = selectedStrip()) {
            mixer->removeStrip(strip->id());
            selected.reset();
            rebuildStrips();
        }
        return;
    case Action::mixerShowSoloBus:
        setSoloBusVisible(!soloBusVisible);
        return;
    case Action::mixerFixBuses:
        busesFixed = !busesFixed;
        rebuildStrips();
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
    rebuildStrips();
    trackView.setViewPositionProportionately(1.0, 0.0);
}

void MixerView::addBus() {
    juce::StringArray names;
    for (const Bus& bus : mixer->buses())
        names.add(bus.name);
    selected = mixer->addBus(newBusName(*language, names));
    rebuildStrips();
    (busesFixed ? busView : trackView).setViewPositionProportionately(1.0, 0.0);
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
    for (const auto& strip : busStrips) {
        strip->updateMeter(seconds);
        // A bus without output feeds hardware outputs only.
        const MixerStrip* mix = mixer->strip(strip->id());
        if (mix != nullptr && !mix->output)
            strip->setDestination(
                destinationOf(mixer->busOutput(strip->id(), 0), mixer->busOutput(strip->id(), 1)));
    }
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
