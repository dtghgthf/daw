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
realtime-rules.md).

The code is in `src/engine`. `Graph` is what the control thread edits, `RenderPlan` is what the
audio thread renders, and `GraphRenderer` hands plans from one to the other.

### Nodes and connections

- Every node has numbered mono input and output channels. A connection leads from one output
  channel to one input channel, so a stereo signal needs two. Several connections into one input
  channel are summed; this is how a bus mixes.
- The hardware inputs are the output channels of the hardware input node, and the hardware outputs
  are the input channels of the hardware output node. Both nodes always exist and can't be
  removed. They have no `Node` object: the render plan copies their audio from and to the device.
- The channel counts of the hardware nodes follow the audio device. A connection to a hardware
  channel the device doesn't have stays in the graph and is silent until the channel exists
  again, so that a short change of device or a failing interface doesn't lose the routing. New
  connections can only be made to channels that exist.
- Node ids are integers, unique within a project and never reused, so that automation and saved
  projects can refer to a node across sessions.
- Cycles are rejected: no node receives its own output, directly or through other nodes.
- The processing order puts every node after the nodes it receives audio from. Nodes that don't
  depend on each other are ordered by id, so the same graph always renders the same way. Nodes
  without connections are processed too, so that their state carries on.

### Editing

- All edits run on one control thread. They are collected and take effect together with
  `commit()`, in the same audio block. A change of the hardware channel counts or of the maximum
  block size (`changeSettings`) is an edit like any other. A commit checks the result as a whole.
  If the result is invalid, all edits since the last commit are discarded and the last valid graph
  keeps playing.
- Errors are returned as codes (`GraphResult`), never as text. The application turns them into
  text from the language files.
- Channel counts and the maximum block size come from the audio device and from plugins. Values
  below the smallest valid one are raised to it (0 channels, a block size of 1), so that a faulty
  value can't stop the audio thread. Values above the limits in `EngineLimits.h` (1024 channels per
  node and per hardware direction, a block size of 8192) are lowered to them, so that a render
  plan can't reserve memory without bound.
- A removed node is gone for the edits at once: it can't be connected or removed again. Its
  connections fade out, and it keeps processing until they are silent (see below).
- `feeds` tells whether audio from one node reaches another through the edits so far, so that
  the control thread can refuse a connection before the commit would. A connection that fades out
  counts until it is removed, as it does for the cycle check.

### Connection levels and ramps

- Every connection has a level, a linear factor between 0 and +10 dB (`levelLimit`). The
  engine works with factors only; decibels exist in the user interface and in saved projects.
- Every connection has a `ConnectionId`, an integer unique within a project and never reused, so
  that automation and saved projects can refer to its level across sessions. A connection that is
  connected again while it fades out keeps its id and level.
- A level change takes effect at once, without `commit()`, because a fader or automation changes
  it continuously. It doesn't build a new render plan.
- The graph and every render plan that contains a connection share its `LevelRamp`
  (`std::shared_ptr`, like the nodes). The control thread sets a target through an atomic; the
  audio thread moves towards it in a straight line, computed per sample, over the ramp length,
  starting from the current value. Because the object outlives a plan change, a ramp carries on
  when a new plan takes over.
- A new connection fades in from 0. A disconnected connection fades out and stays in the render
  plan until the audio thread reports that it has reached 0; `Graph::removeFadedOut`, which
  `AudioEngine` calls with the collection of retired plans, then removes it with a new plan,
  together with every removed node that has no connection left. A removed node without
  connections leaves with the next commit. Without audio processing, the connection waits
  silently and fades out from where it was once processing starts again.
- The ramp length comes from the engine config file in milliseconds (`config/engine/`, shipped
  value 10 ms) and reaches the graph in samples with `changeSettings`. 0 switches at once.
- A node gets the ramp length with every call of `process`, from the render plan, so that the
  levels inside a node ramp like the connections and the length changes with the plan. A node
  knows no sample rate and has no preparation step.

### Render plans and their handover

- Every commit builds a new render plan on the control thread. A plan holds the nodes in
  processing order and, for every channel, the buffer it reads or writes. The audio thread only
  renders plans and never sees the graph.
- Every output channel has a buffer of its own, prepared for the maximum block size. An input
  channel with connections gets a buffer that holds the sum of its sources, each scaled by the
  level of its connection, and one without a connection reads silence. Sources are
  summed in a fixed order, so the result doesn't depend on the order of the edits.
- Atomic pointers hand plans over. The control thread puts a new plan into `pending`. At the
  start of a block the audio thread takes it and puts the previous plan into one of two `retired`
  slots, where the control thread deletes it. The control thread collects the retired plans after
  every new plan. A block still running at that moment can fill at most one slot, so the next
  block can always switch to the new plan. A pending plan the audio thread never took is replaced
  and deleted at once. Neither thread waits for the other, and the audio thread never allocates or
  frees memory.
- Nodes are owned jointly by the graph and by every plan that uses them (`std::shared_ptr`). A
  removed node lives until the last plan that uses it is deleted on the control thread.
- Blocks longer than the maximum block size are rendered in parts. If the device has more or
  fewer channels than the hardware nodes, missing inputs are silent and extra outputs are cleared.
  A null channel pointer from the device is a channel it doesn't use: a null input is silent, a
  null output is skipped.

### The audio device

- The control thread of the graph is JUCE's message thread. `AudioEngine` in `src/app` owns the
  audio device, the graph and the renderer. When it is deleted, it fades out and stops the device
  first, then deletes the graph and the renderer last.
- `AudioDevice` opens the device with JUCE's device types directly, without JUCE's
  `AudioDeviceManager`, whose audio callback locks and allocates. Input and output can be
  different devices of one type, and every channel can be switched on or off. The platform layer
  creates the device types; on macOS that is CoreAudio.
- The hardware nodes have one channel per physical channel of the device, so that a connection
  stays with its socket when channels are switched on or off. JUCE passes only the active
  channels, packed one after the other; `DeviceCallback` puts each one back at its physical
  position and passes null for the inactive ones.
- Whenever the device starts, also when it restarts by itself after the system changed its sample
  rate or block size, `DeviceCallback` sets an atomic flag. A timer on the message thread checks
  it every 100 ms, and the graph takes the new channel counts and block size with
  `changeSettings` and a commit. Until the new plan arrives, the old one plays on; it copes with
  other channel counts and block sizes.
- The outputs fade in over the ramp length of the engine config whenever the device starts, also
  after a restart by the system. Before the application stops the device itself, for another
  device, sample rate, block size or channels or when it quits, `DeviceCallback` fades all
  outputs out with a `LevelRamp` of its own (`LevelRamp::scale`). The message thread waits until
  the audio thread reports silence, at most 100 ms, in case the device stopped calling back
  without saying so; a longer fade is cut short. A device that is lost or that the system stops is cut off without a fade: it
  no longer calls back, or the application learns of the stop afterwards.
- A chosen device that leaves the list of its type is closed. The choice stays, with the sample
  rate, block size and channels the device ran with, and the device opens again with it when it is
  back in the list. The routing stays in the graph meanwhile. The same timer opens a device again
  that stopped by itself, as when it couldn't restart after a change by the system; JUCE doesn't
  report every such stop. A message tells the user when a device is lost and when it runs again.
- The same timer collects retired plans, so that removed nodes are deleted even when no commit
  follows.
- The settings window holds every setting on pages listed in a sidebar: Audio with Device and
  Channels, Routing with the routing matrix, Shortcuts, and Appearance with Theme. Settings… in the
  application menu opens it, View > Routing… and View > Theme… open it on their page. The device
  page shows the device type if there is more than one, the input and output device, sample rate
  and block size, the channel page one switch per channel. Every change opens the device again at
  once.
- JUCE's CoreAudio device locks in its audio callback only with a try-lock that never waits. It
  breaks the real-time rules in one case: when the system changes the block size, it posts a
  message to the message thread from the audio thread, which locks a `CriticalSection` and can
  allocate, once per such change. RealtimeSanitizer doesn't see this, because JUCE's functions
  aren't marked.

## Mixer

- A channel strip is a node with a fader, mute, pan, metering, and taps before and after the
  fader. Buses and the master use the same node (`ChannelStrip` in `src/engine`).
- Channel strips are mono or stereo; a stereo strip is one node with two channels. Buses are
  stereo.
- The taps are the strip's output channels: first the tap before the fader, a copy of the input
  with one channel per input channel, then the tap after fader, mute and pan, always left and
  right. A send is a connection from either tap to a bus, and its connection level is the send
  level, so every send can be taken before or after the fader.
- Mute acts after the tap before the fader, together with the fader. Sends taken before the fader
  and listening before the fader go on while the strip is muted.
- A mono strip pans its channel between left and right along a pan law: each side's level is
  cos(angle)^e, with the angle from 0 (left) to π/2 (right) and e chosen so that the centre has
  the level of the engine config file (`panLawDecibels`, shipped value −3 dB, between −6 and
  −3 dB). A stereo strip uses pan as a balance: the side it moves towards stays at its level, the
  other one falls along the same law, scaled to start at its level in the centre.
- Fader, mute and pan act on the level of both sides of the tap after the fader, which ramps like
  a connection level (`LevelRamp`). `panLevels` gives the levels of both sides for a pan position
  without applying them, so that connections can pan along the same law. A new strip fades in from
  silence. The fader is a linear
  factor between 0 and +10 dB (`levelLimit`), like a connection level.
- Every output channel has a meter: the highest magnitude since the control thread last took it
  (an atomic the audio thread raises and the control thread swaps with 0), and a clip flag set by
  a sample above 1 (0 dBFS) that stays until the control thread resets it. How a meter holds and
  falls is the user interface's part.
- The control thread reaches a strip through a `std::shared_ptr<ChannelStrip>` it keeps; the graph
  takes the same pointer with `addNode`.
- Solo is listening on a solo bus, before or after the fader (PFL or AFL); the main mix stays
  unchanged. The solo bus is a stereo channel strip (`SoloBus` in `src/engine`); its fader is the
  listening level. A solo is a pair of connections at level 1 from a strip's tap to the left and
  right input of the bus, so several solos are summed and switching fades over the ramp length.
  A mono strip's tap before the fader feeds both sides at 0 dB, so that the bus meter shows the
  input level; a centred mono strip at 0 dB is 3 dB quieter after the fader, by the pan law.
- One mode applies to every solo. Switching it fades every solo over from one tap to the other in
  one commit.
- While no strip is soloed, the solo bus plays the main mix, like the headphone output of a
  console: the tap after the fader of the master feeds it, and the first solo fades over from it.
- Only solos and the main mix connect to the inputs of the solo bus, and the bus feeds hardware
  outputs only. A solo therefore can't form a cycle, and the cycle check never rejects one. Which
  hardware outputs it feeds is part of the setup.
- `Mixer` in `src/app` builds the mixer of the main window in the graph: the tracks the user adds,
  each a mono or stereo strip fed by one or two hardware inputs; the buses the user adds, stereo
  strips; the master, a stereo strip; and the solo bus. Tracks and buses are addressed by a
  `StripId` that stays when a track changes between mono and stereo and gets a new node.
- The output of a track or bus is the master, a bus or none, fed after its fader. A new track
  feeds the master, a new bus what the mixer config file says. A bus with no output feeds only
  the hardware outputs the routing matrix gives it.
- A track or bus sends to any bus. Each bus sets whether its sends are taken before or after the
  fader; switching fades every send to it over in one commit. A send taken before the fader has
  a pan of its own, which sets the levels of its two connections along the strip's pan law: a
  mono strip pans, a stereo strip balances. Centred, a mono strip feeds both sides at the pan
  law's centre level, so that it matches a centred send after the fader at 0 dB. A send after the
  fader follows the strip's own pan, and the pan of the send waits until the bus takes its sends
  before the fader again; it also stays while the send is at −∞. A changed send level or pan only
  changes the connection levels; a send at −∞ is removed.
- The mixer refuses an output or send that would form a cycle (`canFeed`, built on `feeds`), so
  the commit never has to. The master can always be fed. A strip reaches a bus through its output
  or through a send, not both: an output and a send after the fader would be the same connection
  of the graph.
- When a bus is removed, the strips that fed it feed the master, and the sends to it are removed,
  in one commit.
- Tracks and buses can be soloed; the master can't, since the solo bus plays it while nothing is
  soloed.
- Where the master, the buses and the solo bus go is set in the routing matrix, which offers the
  left and right side of each after its fader as sources and hardware outputs only as
  destinations. It follows when a bus is added, renamed or removed (`Mixer::busChanges`).
- `MixerView` shows the strips. Its meters take the peaks of each strip's tap after the fader with
  every frame of the display (JUCE's `VBlankAttachment`) and hold and fall as the controls config
  sets. While the faders set the sends to a bus, a fader sets its strip's send to it, and the
  strip's own level shows below; strips that can't send to it keep their own level. While that
  bus takes its sends before the fader, pan sets the pan of the send in the same way.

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
- Live use of the routing. No design after version 1 may make the routing unfit for the stage:
  routing changes stay free of clicks, and a failing or changed device doesn't lose the routing.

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
- A language file has two sections. `texts` holds our own texts by id, such as `routing.inputs`,
  so that correcting an English text leaves the other languages valid. `juce` holds JUCE's
  built-in texts, keyed by JUCE's English original; they reach JUCE through `TRANS()`. A text
  missing from the file shows its id. A message about a config file that can't be loaded names the
  file and the position even then, so that a broken language file can still be found.
- A theme file (version 3) has seven sections, filled from style-guide.md, section Design:
  `colours` with one entry per colour role, `trackColours` with the twelve track colours, `type`
  with the text and value typefaces by family name and their sizes, weights and label spacing,
  `grid` with the base unit, spacing steps, control heights, corners and line width, `controls`
  with the sizes of each control (fader width, track and cap, dial diameters, arc and stroke, track
  header height and stripe, channel strip and master widths, the height of a strip's fader, the
  heights of the row "Sends" and of a send row, the width of the hover outline, the width and
  distance of the focus outline and of the selected clip's outline, the cells, headers and
  connection marks of the routing matrix, the bars, segments and clip indicator of a meter, and the
  width, row height and indent of the settings sidebar), `icons` with the size and the stroke width
  on Lucide's grid, and `motion` with named curves and durations. Colours are written as
  `#RRGGBB`, or `#RRGGBBAA` where a role is translucent. Older files are migrated. A version 1
  file sets the background, its accent becomes the selection surface and its text on accent the
  selection text; a version 2 file sets everything but the strip's fader height, the meter, the
  sidebar and the icons. Every value a file doesn't set comes from the default theme,
  `neutral-dark.json`. If that file can't be loaded at start, the first other
  shipped theme that can takes its place until the application quits.
- `ThemeLook`, a subclass of JUCE's `LookAndFeel_V4`, draws JUCE's controls with the theme, and
  the theme page of the settings window switches between the theme files in `config/themes/`.
- The application ships Space Grotesk and Necto Mono and registers them at start. A theme that
  names a typeface that isn't available gets the default theme's typeface for that role. The theme
  still applies, and the substitution is reported with the file and the position of the name.
- The shipped config files are in `config/`, one folder per area: `controls/`, `engine/`,
  `languages/`, `mixer/`, `shortcuts/` and `themes/`.
- A controls file holds how controls behave, as opposed to how they look, which is the theme's
  part: for a fader the position of 0 dB, the level at the top, how fast the level falls below
  0 dB, the level a double-click sets and how much Shift slows a drag; for a meter the bottom of
  its scale, where the high colour starts, how long the highest level stays lit and how fast the
  level falls. Version 2 added the meter.
- A mixer file holds how a new setup starts: fader, pan and mute of a new track; fader, send tap
  and output of a new bus; the master's fader, the solo mode and level, whether the solo bus shows
  and whether the buses stay at the right edge. Version 2 added the new bus and where the buses
  stand.
- The application's actions are named, such as `strip.delete` (`Actions.h`). The name is the key
  of the action in a shortcuts file and, after `action.`, of its text in the language file; the
  part before the dot is its group, named after `actionGroup.`. JUCE's `ApplicationCommandManager`
  is filled from them, so that menus, keys and the shortcuts page show the same keys. A key is
  written as JUCE describes it on macOS, such as `command + ,`, and two actions can't share one.
  The application is the command target of its own actions, the mixer view of those of tracks,
  buses and the mixer, so that ⌫ deletes a track or bus only while the main window has the focus.
  Version 2 of the shortcuts files renamed `track.rename` and `track.delete` to `strip.rename` and
  `strip.delete`, which act on tracks and buses.
- Every config file carries a version number (`"version": 1`). Older versions are migrated when
  loaded, newer versions are rejected with a message.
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
  interfaces whose headers are in `src/platform`. No code outside `src/platform/<os>` is
  platform-specific.
- `src/app`: the application and its user interface. Depends on engine and platform.

These folders are created with the first code that belongs in them.

### Module directory

One line per existing target. Add a line whenever a target is added.

| Target | Purpose | Depends on |
|---|---|---|
| `daw_juce` | JUCE modules, compiled once: `juce_core`, `juce_audio_basics`, `juce_audio_devices`, `juce_audio_formats`, `juce_audio_utils`, `juce_graphics`, `juce_gui_basics` and the modules they depend on | JUCE |
| `daw_warnings` | Warning flags for our own targets, all warnings are errors | JUCE's recommended warning flags |
| `daw_engine` | The audio graph: nodes, connections with levels and ramps, channel strips, the solo bus, processing order, render plans and their handover to the audio thread | nothing but the standard library |
| `daw_platform` | Platform layer: where the shipped config files, typefaces and icons are, the menu bar and the audio device types | `daw_juce` |
| `daw_app` | The application without `main()`: config files, language files, themes and the look drawn from them, the shipped typefaces and icons, the controls, engine, mixer and shortcuts configs, the actions, the own audio device handling, the mixer and the main window that shows it, the menu, and the settings window with device, channels, routing matrix, shortcuts and theme | `daw_engine`, `daw_juce` |
| `daw` | The application bundle with `main()`, the shipped config files, typefaces and icons | `daw_app`, `daw_platform` |
| `daw_tests` | All tests, including the reference audio comparison in `tests/support` | `daw_app`, `daw_engine`, `daw_juce`, Catch2 |

## Platforms

- macOS on Apple Silicon (arm64) first. Minimum version is macOS 14. Development, testing and
  design target macOS 26 and later. APIs newer than macOS 14 are used only behind an availability
  check with a fallback; the compiler turns an unchecked use into an error.
- Windows follows later. Build settings specific to macOS live in the macOS presets in
  `CMakePresets.json`.

## Dependencies

The libraries are git submodules pinned to a release tag.

| Library | Version | Path | Licence |
|---|---|---|---|
| JUCE | 9.0.7 | `external/JUCE` | AGPLv3 or commercial; this project uses it under AGPLv3 |
| Catch2 | 3.16.1 | `external/Catch2` | BSL-1.0, only used by the tests |

The typefaces are copied into the repository with their licence texts, only in the weights the
design uses (style-guide.md, section Type).

| Typeface | Version | Files | Licence |
|---|---|---|---|
| Space Grotesk | 2.000 | `resources/fonts/SpaceGrotesk-*.otf`: Regular, Medium, SemiBold | SIL OFL 1.1, `resources/fonts/OFL-SpaceGrotesk.txt` |
| Necto Mono | 1.500 | `resources/fonts/NectoMono-Regular.otf` | SIL OFL 1.1, `resources/fonts/OFL-NectoMono.txt` |

The icons are copied from Lucide into the repository as SVG files, only those the application
uses, with the licence text (style-guide.md, section Icons).

| Icon set | Version | Files | Licence |
|---|---|---|---|
| Lucide | 1.89.0 | `resources/icons/*.svg`: plus | ISC, with MIT for the icons derived from Feather, `resources/icons/LICENSE-Lucide.txt` |
