# Architecture

This document records the architecture decisions that are fixed. A decision is added when it is
made, not before.

## Audio graph

The audio engine is a graph. Tracks, plugins, buses, the master and the hardware inputs and
outputs of the audio interface are nodes. Connections between nodes can be made freely: any
source, hardware inputs included, can feed any bus or hardware output. All routing builds on this
graph, and it has to work in live use.

A routing change never edits the graph while the audio thread processes it. The change is
prepared on another thread and handed over in a way that follows the real-time rules (see
realtime-rules.md). The handover mechanism is decided together with the graph implementation.

## Planned features that must stay possible

These features are not built yet. Every design decision is checked against them, so that none of
them gets blocked. How they are implemented is decided when they are built.

- MIDI output to external devices.
- MIDI clock.
- Parameter automation. Every parameter of a node needs an identifier that stays valid across
  sessions, from volume and pan to sends, routing levels and plugin parameters. Its value must be
  able to change over time, and the audio thread must be able to read automation data without
  locks or memory allocation. Whether automation is evaluated per block or per sample is open.
- Automated workflows (macros, scripts). User actions do not live in UI code. Every action can be
  triggered without the UI, so that keyboard shortcuts, MIDI controllers, macros and scripts can
  all trigger the same actions. The mechanism and a possible scripting language are open.

## Customisation

- Config files are JSON. JUCE reads and writes them, including versioned serialisation
  (`juce_core/json`); no extra library is needed.
- Each area of customisation has its own folder of config files. The user selects one file per
  area and can swap and share single files. Profiles that select a file for every area at once can
  be added on top of this later without changing it.
- The defaults that ship with the application are config files as well. The code holds no second
  copy of these values.
- User-visible text comes from language files, one JSON file per language, in their own config
  area. English is the source language and ships first; German follows. A new language is a new
  file and needs no code change.
- Every config file carries a version number. Older versions are migrated when loaded, newer
  versions are rejected with a message.
- Config files are never loaded or validated on the audio thread. Values that affect the engine
  reach it through the same real-time-safe handover as routing changes.
- An invalid config file never crashes the application. The last valid state stays active, and the
  error is reported with file and position. A typing error must not stop a live performance.
- The platform layer decides where config files live. On macOS this is
  `~/Library/Application Support/<product name>/`.

## Modules

Dependencies between modules point one way only.

- `src/engine`: the audio engine, a static library without any GUI dependency, so that it can be
  tested offline and run headless.
- `src/platform/<os>`: everything that differs between operating systems, behind platform-neutral
  interfaces. No code outside this folder is platform-specific.
- `src/app`: the application and its user interface. Depends on engine and platform.

These folders are created with the first code that belongs in them.

### Module directory

One line per existing target. Add a line whenever a target is added.

| Target | Purpose | Depends on |
|---|---|---|
| `daw_juce` | JUCE modules, compiled once: `juce_core`, `juce_audio_basics`, `juce_audio_formats` | JUCE |
| `daw_warnings` | Warning flags for our own targets, all warnings are errors | JUCE's recommended warning flags |
| `daw_engine` | The audio graph: nodes, connections, processing order | nothing but the standard library |
| `daw_tests` | All tests, including the reference audio comparison in `tests/support` | `daw_engine`, `daw_juce`, Catch2 |

## Platforms

- macOS on Apple Silicon (arm64) first. Minimum version is macOS 14. Development, testing and
  design target macOS 26 and later. APIs newer than macOS 14 are used only behind an availability
  check with a fallback; the compiler turns an unchecked use into an error.
- Windows follows later. Build settings specific to macOS live in the macOS presets in
  `CMakePresets.json`.

## Dependencies

Both are git submodules pinned to a release tag.

| Library | Version | Path | Licence |
|---|---|---|---|
| JUCE | 9.0.7 | `external/JUCE` | AGPLv3 or commercial; this project uses it under AGPLv3 |
| Catch2 | 3.16.1 | `external/Catch2` | BSL-1.0, only used by the tests |
