// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/Actions.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace daw {

namespace {

// The names that version 2 of the shortcuts config files changed, as version 1 wrote them.
constexpr std::array<std::pair<const char*, const char*>, 2> renamedInVersion2{
    {{"track.rename", "strip.rename"}, {"track.delete", "strip.delete"}}};

std::optional<Action> actionNamed(const juce::String& name) {
    const auto* const found = std::ranges::find_if(namedActions, [&name](const NamedAction& named) {
        return name == juce::String(named.name.data(), named.name.size());
    });
    if (found == namedActions.end())
        return std::nullopt;
    return found->action;
}

juce::String nameOf(Action action) {
    const auto* const found = std::ranges::find(namedActions, action, &NamedAction::action);
    return {found->name.data(), found->name.size()};
}

// The key of a description, or nullopt if the description isn't written as loadShortcutsConfig()
// expects. JUCE reads any text as some key, so the key alone has to read back as written.
std::optional<juce::KeyPress> keyOf(const juce::String& description) {
    static constexpr std::array modifiers{"ctrl + ", "shift + ", "option + ", "command + "};
    juce::String key = description;
    for (bool found = true; found;) {
        found = false;
        for (const char* modifier : modifiers) {
            if (key.startsWith(modifier)) {
                key = key.fromFirstOccurrenceOf(modifier, false, false);
                found = true;
            }
        }
    }
    const juce::KeyPress plain = juce::KeyPress::createFromDescription(key);
    if (key.isEmpty() || !plain.getTextDescription().equalsIgnoreCase(key))
        return std::nullopt;
    return juce::KeyPress::createFromDescription(description);
}

} // namespace

ConfigError loadShortcutsConfig(const juce::File& file, ShortcutsConfig& config) {
    juce::var content;
    if (ConfigError error = readConfigFile(file, newestShortcutsConfigVersion, content);
        error.problem != ConfigProblem::none) {
        return error;
    }

    const juce::DynamicObject* const shortcuts = content["shortcuts"].getDynamicObject();
    if (shortcuts == nullptr)
        return {.problem = ConfigProblem::invalidValue, .detail = "shortcuts"};

    const bool firstVersion = static_cast<int>(content["version"]) == 1;
    ShortcutsConfig loaded;
    for (const juce::NamedValueSet::NamedValue& entry : shortcuts->getProperties()) {
        const juce::String name = entry.name.toString();
        juce::String current = name;
        for (const auto& [old, renamed] : renamedInVersion2) {
            if (firstVersion && name == old)
                current = renamed;
        }
        const std::optional<Action> action = actionNamed(current);
        const std::optional<juce::KeyPress> key =
            entry.value.isString() ? keyOf(entry.value.toString()) : std::nullopt;
        const bool taken = key.has_value() && std::ranges::any_of(loaded.keys, [&key](auto& used) {
                               return used.second == *key;
                           });
        if (!action.has_value() || !key.has_value() || taken)
            return {.problem = ConfigProblem::invalidValue, .detail = "shortcuts." + name};
        loaded.keys[*action] = *key;
    }

    config = std::move(loaded);
    return {};
}

juce::ApplicationCommandInfo commandInfo(Action action, const Language& language,
                                         const ShortcutsConfig& shortcuts) {
    const juce::String name = nameOf(action);
    juce::ApplicationCommandInfo info(static_cast<juce::CommandID>(action));
    info.setInfo(language.text("action." + name), {}, name.upToFirstOccurrenceOf(".", false, false),
                 0);
    if (const auto key = shortcuts.keys.find(action); key != shortcuts.keys.end())
        info.addDefaultKeypress(key->second.getKeyCode(), key->second.getModifiers());
    return info;
}

} // namespace daw
