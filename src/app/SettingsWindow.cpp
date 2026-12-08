// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/SettingsWindow.h"

#include "app/ChannelSettings.h"
#include "app/DeviceSettings.h"
#include "app/RoutingMatrix.h"
#include "app/ShortcutSettings.h"
#include "app/ThemeLook.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace daw {

namespace {

// The first size of the window, in pixels.
constexpr int initialWidth = 800;
constexpr int initialHeight = 640;

// The list of pages. An area with sub-pages is a heading that can't be chosen.
class Sidebar final : public juce::Component {
public:
    struct Entry {
        juce::String text;
        std::optional<SettingsPage> page;
        bool child = false;
    };

    Sidebar(const Language& language, const Theme& look, std::function<void(SettingsPage)> choose)
        : theme(&look), onChoose(std::move(choose)) {
        const auto text = [&language](const char* id) { return language.text(id); };
        entries = {
            {.text = text("settings.audio"), .page = std::nullopt, .child = false},
            {.text = text("settings.device"), .page = SettingsPage::device, .child = true},
            {.text = text("settings.channels"), .page = SettingsPage::channels, .child = true},
            {.text = text("settings.routing"), .page = SettingsPage::routing, .child = false},
            {.text = text("settings.shortcuts"), .page = SettingsPage::shortcuts, .child = false},
            {.text = text("settings.appearance"), .page = std::nullopt, .child = false},
            {.text = text("settings.theme"), .page = SettingsPage::theme, .child = true},
        };
    }

    void setChosen(SettingsPage page) {
        chosen = page;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel());
        if (look == nullptr)
            return;
        const ThemeColours& colours = theme->colours;
        const ThemeType& type = theme->type;
        const ThemeSidebar& sidebar = theme->controls.sidebar;
        const int line = static_cast<int>(theme->grid.lineWidth);
        g.setColour(colours.line);
        g.fillRect(getLocalBounds().removeFromRight(line));

        for (std::size_t index = 0; index < entries.size(); ++index) {
            const Entry& entry = entries.at(index);
            const juce::Rectangle<int> row = rowBounds(static_cast<int>(index));
            juce::Colour text = entry.page.has_value() ? colours.text : colours.secondaryText;
            if (entry.page == chosen) {
                g.setColour(colours.selectionSurface);
                g.fillRect(row);
                text = colours.selectionText;
            } else if (entry.page.has_value() && std::cmp_equal(index, hovered)) {
                g.setColour(colours.hover);
                g.fillRect(row);
            }
            const int indent = theme->grid.spacing.at(2) + (entry.child ? sidebar.indent : 0);
            g.setColour(text);
            g.setFont(
                look->textFont(type.smallSize, entry.child ? type.textWeight : type.labelWeight));
            g.drawText(entry.text, row.withTrimmedLeft(indent), juce::Justification::centredLeft,
                       true);
        }
    }

    void mouseDown(const juce::MouseEvent& event) override {
        const int index = entryAt(event.getPosition());
        if (index < 0)
            return;
        const std::optional<SettingsPage> page = entries.at(static_cast<std::size_t>(index)).page;
        if (page.has_value())
            onChoose(*page);
    }

    void mouseMove(const juce::MouseEvent& event) override {
        const int index = entryAt(event.getPosition());
        if (index != hovered) {
            hovered = index;
            repaint();
        }
    }

    void mouseExit([[maybe_unused]] const juce::MouseEvent& event) override {
        hovered = -1;
        repaint();
    }

private:
    [[nodiscard]] juce::Rectangle<int> rowBounds(int index) const {
        const int height = theme->controls.sidebar.rowHeight;
        return {0, theme->grid.spacing.at(1) + (index * height),
                getWidth() - static_cast<int>(theme->grid.lineWidth), height};
    }

    [[nodiscard]] int entryAt(juce::Point<int> position) const {
        for (std::size_t index = 0; index < entries.size(); ++index) {
            if (rowBounds(static_cast<int>(index)).contains(position))
                return static_cast<int>(index);
        }
        return -1;
    }

    const Theme* theme;
    std::function<void(SettingsPage)> onChoose;
    std::vector<Entry> entries;
    SettingsPage chosen = SettingsPage::device;
    int hovered = -1;
};

// The sidebar and the chosen page. Each page is made when it is chosen.
class SettingsView final : public juce::Component {
public:
    SettingsView(AudioEngine& audioEngine, const Mixer& mixerStrips, const Language& texts,
                 const Theme& look, const FaderBehaviour& faderBehaviour,
                 const juce::ApplicationCommandManager& commandManager, juce::File themeFiles,
                 ThemeSettings::ThemeChoice chooseTheme)
        : engine(&audioEngine), mixer(&mixerStrips), language(&texts), theme(&look),
          fader(&faderBehaviour), commands(&commandManager), themeFolder(std::move(themeFiles)),
          onThemeChosen(std::move(chooseTheme)),
          sidebar(texts, look, [this](SettingsPage page) { showPage(page); }) {
        addAndMakeVisible(sidebar);
        showPage(SettingsPage::device);
        setSize(initialWidth, initialHeight);
    }

    void showPage(SettingsPage page) {
        if (content != nullptr && page == current)
            return;
        current = page;
        sidebar.setChosen(page);
        content = makePage(page);
        addAndMakeVisible(*content);
        resized();
    }

    void setCurrentTheme(const juce::File& file) {
        themeFile = file;
        if (auto* themes = dynamic_cast<ThemeSettings*>(content.get()))
            themes->setCurrentTheme(file);
    }

    void themeChanged() {
        resized();
        if (auto* device = dynamic_cast<DeviceSettings*>(content.get()))
            device->updateLayout();
        else if (auto* channels = dynamic_cast<ChannelSettings*>(content.get()))
            channels->updateLayout();
        else if (auto* themes = dynamic_cast<ThemeSettings*>(content.get()))
            themes->updateLayout();
        else if (matrix != nullptr)
            matrix->updateLayout();
        sendLookAndFeelChange();
    }

    void resized() override {
        juce::Rectangle<int> area = getLocalBounds();
        sidebar.setBounds(area.removeFromLeft(theme->controls.sidebar.width));
        if (content != nullptr)
            content->setBounds(area);
    }

private:
    std::unique_ptr<juce::Component> makePage(SettingsPage page) {
        matrix = nullptr;
        switch (page) {
        case SettingsPage::device:
            return std::make_unique<DeviceSettings>(*engine, *language, *theme);
        case SettingsPage::channels:
            return std::make_unique<ChannelSettings>(*engine, *language, *theme);
        case SettingsPage::routing: {
            auto view = std::make_unique<juce::Viewport>();
            auto owned =
                std::make_unique<RoutingMatrix>(*engine, *mixer, *language, *theme, *fader);
            matrix = owned.get();
            // setViewedComponent takes ownership with the second argument.
            view->setViewedComponent(owned.release(), true);
            return view;
        }
        case SettingsPage::shortcuts:
            return std::make_unique<ShortcutSettings>(*commands, *language, *theme);
        case SettingsPage::theme: {
            auto themes =
                std::make_unique<ThemeSettings>(*language, *theme, themeFolder, onThemeChosen);
            themes->setCurrentTheme(themeFile);
            return themes;
        }
        }
        return std::make_unique<juce::Component>();
    }

    AudioEngine* engine;
    const Mixer* mixer;
    const Language* language;
    const Theme* theme;
    const FaderBehaviour* fader;
    const juce::ApplicationCommandManager* commands;
    juce::File themeFolder;
    juce::File themeFile;
    ThemeSettings::ThemeChoice onThemeChosen;
    Sidebar sidebar;
    SettingsPage current = SettingsPage::device;
    std::unique_ptr<juce::Component> content;
    // The matrix inside the routing page while it is shown.
    RoutingMatrix* matrix = nullptr;
    juce::TooltipWindow tooltips{this};
};

} // namespace

SettingsWindow::SettingsWindow(AudioEngine& engine, const Mixer& mixer, const Language& language,
                               const Theme& theme, const FaderBehaviour& fader,
                               const juce::ApplicationCommandManager& commands,
                               const juce::File& themeFolder,
                               ThemeSettings::ThemeChoice chooseTheme)
    : juce::DocumentWindow(language.text("settings.title"), theme.colours.background,
                           juce::DocumentWindow::closeButton),
      currentTheme(&theme) {
    setUsingNativeTitleBar(true);
    // setContentOwned takes ownership.
    setContentOwned(std::make_unique<SettingsView>(engine, mixer, language, theme, fader, commands,
                                                   themeFolder, std::move(chooseTheme))
                        .release(),
                    true);
    setResizable(true, false);
    centreWithSize(getWidth(), getHeight());
}

void SettingsWindow::showPage(SettingsPage page) {
    if (auto* content = dynamic_cast<SettingsView*>(getContentComponent()))
        content->showPage(page);
}

void SettingsWindow::setCurrentTheme(const juce::File& file) {
    if (auto* content = dynamic_cast<SettingsView*>(getContentComponent()))
        content->setCurrentTheme(file);
}

void SettingsWindow::themeChanged() {
    setBackgroundColour(currentTheme->colours.background);
    if (auto* content = dynamic_cast<SettingsView*>(getContentComponent()))
        content->themeChanged();
}

void SettingsWindow::closeButtonPressed() { setVisible(false); }

} // namespace daw
