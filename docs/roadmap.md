# Roadmap

The next steps in order and the open points. The owner decides every step and its place. A step
or point is added when it is decided or found and removed when it is done; finished work is in
the git history.

## Next steps

1. Application with a real audio device: a hardware input is routed live to a hardware output, so
   that the engine runs under real conditions. The details are decided at the start of the step.
   The step settles the open points due with the application; the points under "Tests and
   tooling" are not part of it. One question for it concerns JUCE's ready-made device selector
   (`AudioDeviceSelectorComponent`): most of its text goes through JUCE's `TRANS()`, which a
   mapping from our language files can reach. A few strings can't be translated, and several
   don't follow the style guide.

The goals in CLAUDE.md get a place in this list once the owner sets their order.

## Open points

Each point says when it has to be solved at the latest, where that is known.

### Engine

- `Node` knows no sample rate and has no preparation step before processing starts, only
  `process()`. With the application.
- There is no rule for assertions. Audio thread code can't call `jassert` (realtime-rules.md), and
  only invalid graph settings have a defined answer: they are moved to the nearest valid value.
  Before audio settings come from config files.
- Routing changes can click; ramps are planned in architecture.md. Before the first live use.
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

### Tests and tooling

- The Stop hook runs clang-tidy only on `.cpp` files. A changed header without a `.cpp` file of
  the same name, such as `src/engine/SampleOperations.h`, isn't checked.
- The Stop hook and the plain workflow command don't unset `DAW_UPDATE_REFERENCES`. If it is set
  in the environment, the tests overwrite the references instead of comparing.
- The test presets have no timeout, so a hanging test blocks the whole run.
- Two Claude sessions in the same folder share the working tree and `build/`, so the Stop hook of
  one builds the unfinished work of the other. A worktree per session avoids that, but needs its
  own submodule checkout and a first build that compiles JUCE again.
- Nobody has listened to `tests/references/graph-routing-change.wav`, as workflow.md asks for
  every new reference. The render test compares it with a computed expectation. The owner decides
  whether that is enough.
