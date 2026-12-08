# Workflow

## Requirements

- macOS on Apple Silicon with the Xcode Command Line Tools (Apple Clang)
- CMake 3.25 or newer and Ninja
- Homebrew LLVM (`brew install llvm`), tested with LLVM 23. It provides clang-format, clang-tidy
  and the compiler for the `rtsan` preset. clang-format output can change between LLVM versions;
  `brew pin llvm` keeps the installed version until it is updated on purpose.

Clone with submodules:

```
git clone --recurse-submodules <repository>
```

In an existing checkout: `git submodule update --init`.

## Building and testing

Every preset builds into `build/<preset>`. A workflow preset configures, builds and runs all tests:

```
cmake --workflow --preset debug
```

| Preset | Compiler | Purpose |
|---|---|---|
| `debug` | Apple Clang | Everyday development; the Stop hook uses it |
| `release` | Apple Clang | Optimised build; render tests must pass here too |
| `asan` | Apple Clang | AddressSanitizer and UndefinedBehaviorSanitizer: memory errors and undefined behaviour |
| `tsan` | Apple Clang | ThreadSanitizer: data races between threads |
| `rtsan` | Homebrew LLVM | RealtimeSanitizer: real-time rule violations in `[[clang::nonblocking]]` functions |

Single steps: `cmake --preset debug`, `cmake --build --preset debug`, `ctest --preset debug`.

Personal presets go into `CMakeUserPresets.json`, which git ignores.

## Render tests and reference audio

Render tests render audio offline and compare the result with a stored reference. The tools are
in `tests/support`:

- `compareAudio` (`AudioComparison.h`) compares two buffers sample by sample against a tolerance.
  The default is 1e-6, about -120 dBFS. A NaN or infinite sample never matches.
- `checkAgainstReference` (`ReferenceAudio.h`) compares a render with a reference stored as a
  32-bit float WAV file. If they differ, it writes `<name>.actual.wav` and `<name>.diff.wav` so the
  difference can be listened to.
- `defaultReferenceDirectories` (`ReferenceAudio.h`) points to the references in
  `tests/references` and writes the files of failed comparisons to
  `build/<preset>/tests/render-failures`.
- Engine render tests feed audio through the graph in blocks of changing size, as an audio device
  does (`renderInBlocks` in `tests/engine/GraphTestHelpers.h`). Before a render is compared with
  its reference, the test checks it against a computed expectation where possible, so that an
  updated reference is known to be right.
- With `DAW_UPDATE_REFERENCES=1`, read by `referenceModeFromEnvironment`, render tests rewrite
  their references instead of comparing:

  ```
  DAW_UPDATE_REFERENCES=1 ctest --preset debug
  ```

  New or changed references show up in git as changed WAV files. Listen to each of them before
  committing it.

## Hooks

`.claude/settings.json` registers two hooks. Claude Code loads them when a session starts.

- After every Edit or Write by Claude, `.claude/hooks/format-file.sh` formats the file with
  clang-format if it is C++ code of this project (not in `external/` or `build/`).
- When Claude is about to end a task, `.claude/hooks/verify.sh` builds the debug preset, runs all
  tests and runs clang-tidy on the `.cpp` files changed since its last successful run. A changed
  header selects the `.cpp` file of the same name. The hook is skipped when no build input changed:
  CMake files, presets, `cmake/`, `config/`, `resources/`, `src/`, `tests/`, `.clang-tidy` and the
  submodule commits.
- If a check fails, Claude has to fix the problem before ending the task. If the checks fail again
  after that, the task ends with a warning instead of looping. The log is `build/debug/verify.log`.

The sanitizer presets are not part of the hook. Run them on purpose, once on the final state of a
step that changes the engine, before committing it.

## Definition of done

A task is done when:

- [ ] the debug build has no warnings and all tests pass (the Stop hook checks this)
- [ ] after a change to the engine, the `release`, `asan`, `tsan` and `rtsan` workflows pass
- [ ] code on the audio thread follows the real-time rules and is marked `[[clang::nonblocking]]`
- [ ] no hard-coded values or user-visible text that belong in a config or language file
- [ ] visible text and design follow the style guide
- [ ] no planned feature is blocked (list in architecture.md)
- [ ] the module directory in architecture.md and the other documents are up to date
- [ ] roadmap.md no longer lists the finished step and solved points, and lists every open point
  found during the step

The review agent in `.claude/agents/quality-review.md` checks a step against this list. Claude
runs it before asking the owner to approve a commit only where a review is worth its cost: larger
changes to the engine, to code on the audio thread or to threading. For small or mechanical
changes, such as documents, renames and small fixes, the build, the presets, clang-tidy and
Claude's own reading are enough, and the report says that the agent didn't run. Claude passes the
agent the change and the planned commit messages. The agent itself runs the checks that fit the
change, reports only blockers and points that should be fixed, and changes nothing. Claude tells the
owner in German what the agent checked and found. Its findings are fixed only after the owner
approves. Problems the Stop hook reports too (a failing debug build, test or clang-tidy check)
are the exception: Claude fixes them at once and tells the owner.

## Git

- Commit messages: `area: imperative summary`, for example `build: add sanitizer presets`.
  Current areas: `repo`, `deps`, `build`, `tooling`, `engine`, `app`, `config`, `tests`, `docs`.
- Every commit builds on its own. The last commit of a step passes all tests and, after a change
  to the engine, the sanitizer presets; the commits before it are built, not tested.

### Updating a dependency

```
git -C external/JUCE fetch --tags
git -C external/JUCE checkout <tag>
git add external/JUCE
```

Read the release notes first (JUCE: `BREAKING_CHANGES.md`). Run all workflow presets and commit the
update on its own, with the new version in the message.
