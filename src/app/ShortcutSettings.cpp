// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/ShortcutSettings.h"

#include "app/ThemeLook.h"

namespace daw {

std::vector<ShortcutGroup> shortcutGroups(const juce::ApplicationCommandManager& commands,
                                          const Language& language) {
    std::vector<ShortcutGroup> groups;
    for (const juce::String& category : commands.getCommandCategories()) {
        ShortcutGroup group{.name = language.text("actionGroup." + category), .shortcuts = {}};
        for (const juce::CommandID id : commands.getCommandsInCategory(category)) {
            const juce::Array<juce::KeyPress> keys =
                commands.getKeyMappings()->getKeyPressesAssignedToCommand(id);
            group.shortcuts.push_back({.action = commands.getNameOfCommand(id),
                                       .key = keys.isEmpty()
                                                  ? language.text("settings.noShortcut")
                                                  : keys.getFirst().getTextDescriptionWithIcons(),
                                       .assigned = !keys.isEmpty()});
        }
        groups.push_back(std::move(group));
    }
    return groups;
}

ShortcutSettings::ShortcutSettings(const juce::ApplicationCommandManager& commands,
                                   const Language& language, const Theme& look)
    : theme(&look), groups(shortcutGroups(commands, language)) {}

void ShortcutSettings::paint(juce::Graphics& g) {
    const auto* look = dynamic_cast<const ThemeLook*>(&getLookAndFeel());
    if (look == nullptr)
        return;
    const ThemeGrid& grid = theme->grid;
    const ThemeType& type = theme->type;
    const ThemeColours& colours = theme->colours;
    const int line = static_cast<int>(grid.lineWidth);
    const int rowHeight = grid.textControlHeight + grid.spacing.at(0);
    juce::Rectangle<int> area = getLocalBounds().reduced(grid.spacing.at(3));

    for (const ShortcutGroup& group : groups) {
        const juce::Rectangle<int> label = area.removeFromTop(grid.textControlHeight);
        g.setColour(colours.secondaryText);
        g.setFont(look->textFont(type.labelSize, type.labelWeight)
                      .withExtraKerningFactor(type.labelSpacing));
        g.drawText(group.name.toUpperCase(), label, juce::Justification::centredLeft, true);
        g.setColour(colours.line);
        g.fillRect(label.withTop(label.getBottom() - line));

        for (const Shortcut& shortcut : group.shortcuts) {
            const juce::Rectangle<int> row = area.removeFromTop(rowHeight);
            g.setColour(colours.text);
            g.setFont(look->textFont(type.bodySize, type.textWeight));
            g.drawText(shortcut.action, row, juce::Justification::centredLeft, true);
            g.setColour(shortcut.assigned ? colours.text : colours.secondaryText);
            g.drawText(shortcut.key, row, juce::Justification::centredRight, true);
            g.setColour(colours.lineFaint);
            g.fillRect(row.withTop(row.getBottom() - line));
        }
        area.removeFromTop(grid.spacing.at(4));
    }
}

} // namespace daw
