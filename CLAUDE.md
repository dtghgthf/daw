# daw

An open-source digital audio workstation, licensed AGPL-3.0-or-later and built on JUCE.
Goals: MIDI tracks driving VST3 instruments, recording and monitoring several hardware
inputs at once, free routing modelled on the Behringer Wing (any source to any bus or
hardware output, also for live use), a strong mixer and master rack, and one consistent
design. Version 1 is a live router; after it the focus is music production, and live use of
the routing must stay possible. Every user can adapt the application to their own way of
working.

## Fixed rules

Customisation: anything a user may reasonably want to change comes from JSON config
files, never from hard-coded values. Each area has its own files; the user selects one
file per area and can swap and share them. Built-in defaults are shipped config files
too. User-visible text comes from language files, English first. Details:
docs/architecture.md.

Understandable code: the codebase must stay easy to read and change. Customisation comes
from data in config files, not from extra abstraction layers. Details: docs/code-style.md.

Architecture: the audio engine is a graph. Tracks, plugins, buses, master and hardware
inputs and outputs are nodes with freely connectable connections; all routing builds on
it. Routing changes are prepared off the audio thread and applied in a real-time-safe way.
Planned features that no design may block (details in docs/architecture.md): MIDI output
to external devices, MIDI clock, parameter automation, and automated workflows (macros,
scripts).

Code running on the audio thread must not:
- allocate or free memory
- lock a mutex or wait on another thread
- access files, network or console, or log
- make system calls of unpredictable duration

It communicates with other threads only through lock-free queues and atomics.

Stack: C++20, JUCE 9 as git submodule, CMake + Ninja, no Projucer, no Xcode.
macOS on Apple Silicon first, Windows later; platform-specific code stays encapsulated.

Working with the project owner:
- The owner decides. For every decision not fixed in this repository, propose 2-3
  options with pros and cons and wait for the owner's choice.
- Explain every decision and new concept so the owner can follow and judge it.
- Code, comments and docs are in English. Talk to the owner in German, in this style:
  @docs/chat-style.md
- Priorities: correctness, real-time safety and performance of the engine, then
  readability, then everything else.
- No unnecessary abstractions, no placeholders or TODOs, no unrequested features or
  files, no comments that restate the code; keep changes small and reviewable.
- Small self-contained commits with clear messages. Never commit without approval. Run the
  quality-review agent before asking for it only where a review is worth its cost
  (docs/workflow.md).
- Everything a user or reader sees follows docs/style-guide.md.

## Documents

- docs/architecture.md: before changing engine structure, routing, threads or module layout
- docs/realtime-rules.md: before writing or reviewing anything that runs on the audio thread
- docs/code-style.md: before writing C++ or CMake
- docs/workflow.md: for building, testing, sanitizers, hooks, reference audio and git
- docs/style-guide.md: before writing UI text, language files, docs, comments or commit
  messages, and before any design work
- docs/roadmap.md: at the start of a step, and whenever a step ends or an open point is found
  or solved
