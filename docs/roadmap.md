# Roadmap

The next steps in order and the open points. The owner decides every step and its place. A step
or point is added when it is decided or found and removed when it is done; finished work is in
the git history.

## Next steps

1. Design: choose the typeface and the default colours (style-guide.md, section Design), before
   the user interface grows beyond the development build. The step moves the sizes that
   `RoutingMatrix` and `MainWindow` keep in code into the theme, together with the colours that
   still come from JUCE's dark scheme: the surfaces of controls and the text colour. With the
   owner's background #1A2FBF, JUCE's control surfaces (#263238) stand out from it only by 1.4:1.
   Decided so far: Space Grotesk for names, headings and text, Necto Mono for values; both are
   under the SIL Open Font License and can ship with the application. Space Grotesk is a typeface
   generated designs keep choosing (style-guide.md, Patterns to avoid). The owner keeps it for its
   licence, and because Necto Mono for values and the Console theme give the pair a look of its
   own. The reason moves to the style guide when this step ends. Two themes are designed first:
   Console, #1A2FBF on every surface with white marks, and a neutral dark theme.

The goals in CLAUDE.md get a place in this list once the owner sets their order.

## Open points

Each point says when it has to be solved at the latest, where that is known.

### Engine

- `Node` knows no sample rate and has no preparation step before processing starts, only
  `process()`. With the first node that processes audio.
- There is no rule for assertions. Audio thread code can't call `jassert` (realtime-rules.md), and
  only invalid graph settings have a defined answer: they are moved to the nearest valid value.
  Before audio settings come from config files.
- Removing a node removes its connections without a fade, and a change of audio device drops
  connections to missing channels at once; both can click. Before the first live use.
- A connection that fades out still counts for the cycle check until it is removed (the ramp
  length plus up to 100 ms), so connecting the reverse direction right after a disconnect is
  rejected as a cycle in that time. With the first view that connects nodes other than hardware
  channels.
- No test fails if `Graph::commit` goes back to collecting retired plans before it submits the new
  plan, the order that 945bab7 fixed. A test would need a hook in the audio code just for testing.
  The owner hasn't decided whether to accept this gap.
- JUCE's `AudioDeviceManager` locks a `CriticalSection`, allocates and frees memory in its audio
  callback (architecture.md, section The audio device). It happens only when the device starts,
  the block size or the number of outputs grows, the test tone plays or the default MIDI output
  changes. An own device handling without `AudioDeviceManager` in the audio path avoids it, but
  also loses JUCE's device selector. Before MIDI output to external devices, which in JUCE goes
  through the same lock, and at the latest before the first live use.
- `Node::process` has no MIDI or timing arguments. With MIDI tracks.
- The channel counts of a `Node` are fixed when it is constructed, but a VST3 plugin can change
  its bus layout. With VST3 instruments.

### Application

- JUCE's device selector builds some texts in code, which our language files can't reach:
  "<< none >>" around the translatable "none", " Hz" and " samples (… ms)". The button "Hide/Show
  advanced settings..." is too, but it is switched off. `TRANS("OK")` is left unmapped because
  every JUCE dialog shares it. An own device view solves this. Before the German language file.
- The device settings aren't saved; every start opens the system's default device. The language
  and theme files come only from the application bundle, and the user can't select others yet.
  With the config system, which also decides where user files live.
- The ramp length is read from `config/engine/default.json` at start only, and a change takes
  effect with the next change of device. With the config system.
- `AudioEngine`, `RoutingMatrix` and `MainWindow` have no automated tests, because they need a
  real audio device or a window. The owner tested them by hand with a real interface.

### Tests and tooling

- The Stop hook runs clang-tidy only on `.cpp` files. A changed header without a `.cpp` file of
  the same name, such as `src/engine/SampleOperations.h`, isn't checked.
- The Stop hook and the plain workflow command don't unset `DAW_UPDATE_REFERENCES`. If it is set
  in the environment, the tests overwrite the references instead of comparing.
- The test presets have no timeout, so a hanging test blocks the whole run.
- Every test runs in its own process, and since the tests link JUCE's GUI modules, each process
  takes about 0.09 s to start. 64 tests take about 6 s, and the time grows with every test.
- Two Claude sessions in the same folder share the working tree and `build/`, so the Stop hook of
  one builds the unfinished work of the other. A worktree per session avoids that, but needs its
  own submodule checkout and a first build that compiles JUCE again.
- Nobody has listened to `tests/references/graph-routing-change.wav`, as workflow.md asks for
  every new reference. The render test compares it with a computed expectation. The owner decides
  whether that is enough.
