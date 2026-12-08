# Roadmap

The next steps in order and the open points. The owner decides every step and its place. A step
or point is added when it is decided or found and removed when it is done; finished work is in
the git history.

## Next steps

1. Version 1, a live router: hardware inputs to buses and hardware outputs with sends, a mixer
   with faders, mute, solo and meters, and a setup that is saved and loaded. No recording, no
   plugins, no MIDI. Its remaining steps, in this order:
   1. The mixer view.
   2. Routing to buses and hardware outputs, with sends.
   3. Saving and loading the setup.
   4. The design's motion.
2. Music production: MIDI tracks with VST3 instruments, recording, transport and arrangement. The
   owner sets the order of these parts.

## Open points

Each point says when it has to be solved at the latest, where that is known.

### Engine

- `Node` knows no sample rate and has no preparation step before processing starts; `process()`
  gets only the ramp length. A node in a running plan can't be prepared on the control thread
  without a race with the audio thread. With the first plugin.
- There is no rule for assertions. Audio thread code can't call `jassert` (realtime-rules.md), and
  only invalid graph settings have a defined answer: they are moved to the nearest valid value.
  Before audio settings come from config files.
- A device that is lost, or that the system stops or restarts after a change of its sample rate
  or block size, is cut off without a fade (architecture.md, section The audio device). Nothing
  decides yet whether that is accepted. Before the first live use.
- Before a stop of the audio device, the message thread waits at most 100 ms for the fade-out, so
  a ramp length near or above 100 ms in the engine config is cut short and can click. Nothing
  decides yet whether the wait should follow the ramp length. With the config system.
- A connection that fades out still counts for the cycle check until it is removed (the ramp
  length plus up to 100 ms), so connecting the reverse direction right after a disconnect is
  rejected as a cycle in that time. Solos aren't affected, since the solo bus feeds hardware
  outputs only. With the first view that connects nodes other than hardware channels.
- A commit sets the targets of the connections it fades before the audio thread takes the new
  plan. A connection that fades out can therefore start up to one block earlier than one that fades
  in with the same commit, and a crossfade, such as a switch of the solo mode, dips for that time.
  It doesn't click. Nothing decides yet whether this is accepted. Before the first live use.
- No test fails if `Graph::commit` goes back to collecting retired plans before it submits the new
  plan, the order that 945bab7 fixed. A test would need a hook in the audio code just for testing.
  The owner hasn't decided whether to accept this gap.
- When the system changes the block size, JUCE's CoreAudio device posts a message from the audio
  thread, which locks a `CriticalSection` and can allocate (architecture.md, section The audio
  device). The owner hasn't decided whether to accept it. Before the first live use.
- `Node::process` has no MIDI or timing arguments. With MIDI tracks.
- The channel counts of a `Node` are fixed when it is constructed, but a VST3 plugin can change
  its bus layout. With VST3 instruments.

### Application

- The shortcut ⌘, for Settings… is set in code in the platform layer, because JUCE sets
  shortcuts in the native menu only through its `ApplicationCommandManager`. No config file holds
  shortcuts yet, and nothing decides yet how the application's actions and their shortcuts are
  built. Before a second shortcut is added.
- The device settings show sample rates and block sizes in the text typeface, though the style
  guide asks for the value typeface for every value. `ThemeLook` gives every combo box the text
  typeface, and JUCE asks the look for one font for every popup menu. With the next work on the
  device settings.
- Every theme file holds the twelve track colours, and nothing decides yet whether a track stores
  its colour as a position in that list, so that it follows the theme, or as a value of its own.
  With the first track that has a colour.
- The meter thresholds and ballistics and the mouse bindings of controls beyond a fader's
  double-click value and Shift divisor (such as which key fine-tunes or Alt-click) are values a
  user may want to change, but `config/controls/` doesn't hold them yet. With the meters, and
  with the first control that has another binding.
- The sends in the design (style-guide.md, section Controls) leave five questions open: whether a
  send can go above the fader's +6 dB, up to the +10 dB a connection level allows; whether a send
  lowered to −∞ removes its connection; whether one control sets both connections of a stereo send
  alike; whether a mono source sending to a stereo bus before the fader gets a pan, since the
  strip's pan acts only after the fader; and which tap a new send takes by default. The engine
  allows both taps for every send, and in-ear mixes usually need the one before the fader. With
  the first view that sets send levels.
- The owner wants to consider own mouse cursors, for example for dragging values, drawing and
  connecting. Own cursors ignore the macOS pointer colour; whether they follow the pointer size is
  not checked. There is no latest time.
- `MainWindow` and `SettingsWindow` keep their first window size in code, and `RoutingMatrix` the
  height of its level fader. They aren't part of a theme, and nothing decides yet where they
  belong. With the config system.
- The device settings aren't saved; every start opens the system's default device. The language
  and theme files come only from the application bundle, the user can't select other files yet,
  and the theme chosen under View > Theme isn't saved. With the config system, which also decides
  where user files live.
- At start, a theme that stands in for `neutral-dark.json` is used as it is: a file in version 1
  would set only three colours, and its typefaces aren't checked. Today only the shipped themes,
  both in version 2, can stand in. With the config system, when users can add theme files.
- Keyboard focus isn't drawn. The style guide asks for a 1 px outline 2 px away from the control,
  but JUCE draws its focus outline after a mouse click too. With the first own control that takes
  keyboard focus.
- The design's motion isn't built: the theme holds the curve "snap" and its durations, but
  controls change state at once. With version 1.
- The ramp length is read from `config/engine/default.json` at start only, and a change takes
  effect with the next change of device. With the config system.
- The pan law in `config/engine/default.json` is read at start but reaches no channel strip,
  because the application doesn't create strips yet. A new strip starts at 0 dB, not muted and
  centred, and nothing decides yet whether a config file sets these values. With the mixer view.
- The application doesn't create the solo bus yet, and nothing decides yet whether a config file
  sets the solo mode of a new setup. While no solo is on, the solo bus is silent; a console's
  headphone output plays the main mix then and switches to the solo bus with the first solo. That
  needs the master. With the mixer view.
- The routing view must offer only hardware outputs as destinations of the solo bus, and no source
  for its inputs (architecture.md, section Mixer). The graph itself doesn't enforce this. With the
  routing to buses and hardware outputs.
- `RoutingMatrix` and `MainWindow` have no automated tests, because they need a window. The owner
  tested them by hand with a real interface. The switch of themes under View > Theme has none
  either, because it needs the running application, and `ThemeLook` has one only for the fader's
  track: further tests would compare images with reference images, which nothing decides yet.
  Both were checked with screenshots, and the popup menu and the fader also with images drawn
  without a window.
- `AudioEngine` and the device settings are tested with a test device only. How the CoreAudio
  device behaves when it is unplugged, when the system changes its sample rate and when it can't
  start again can only be checked by hand with a real interface, and the owner hasn't done it yet.
  Neither has anyone tried ⌘, for Settings… in the running application, nor listened for clicks
  when a device setting changes or the application quits while sound plays. Before the first
  live use.

### Tests and tooling
- The Stop hook runs clang-tidy only on `.cpp` files. A changed header without a `.cpp` file of
  the same name, such as `src/engine/SampleOperations.h`, isn't checked, and neither are
  Objective-C++ files such as `src/platform/macos/MenuBar.mm`.
- The Stop hook and the plain workflow command don't unset `DAW_UPDATE_REFERENCES`. If it is set
  in the environment, the tests overwrite the references instead of comparing.
- The test presets have no timeout, so a hanging test blocks the whole run.
- Every test runs in its own process, and since the tests link JUCE's GUI modules, each process
  takes about 0.09 s to start. 64 tests take about 6 s, and the time grows with every test.
- Two Claude sessions in the same folder share the working tree and `build/`, so the Stop hook of
  one builds the unfinished work of the other. A worktree per session avoids that, but needs its
  own submodule checkout and a first build that compiles JUCE again.
