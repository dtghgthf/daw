# Code style

## Formatting, analysis, warnings

- `.clang-format` defines the formatting. The PostToolUse hook formats every C++ file Claude edits;
  format other changes with `clang-format -i`.
- `.clang-tidy` defines the static analysis. Every finding is an error. A check disabled in
  `.clang-tidy` needs a comment with the reason, and so does a single suppression (`NOLINT`) in
  code.
- Compiler warnings are errors (`cmake/CompilerWarnings.cmake`). Silencing a warning needs a
  comment with the reason.

## Naming

clang-tidy enforces these rules.

- Types, concepts and type template parameters: PascalCase, e.g. `GainStage`.
- Functions, variables, parameters, members, enum values and constants: camelCase, e.g.
  `numSamples`.
- Members have no prefix. Because `-Wshadow-all` is on, a constructor parameter needs a different
  name from the member it initialises: `GainStage(float initialGain) : gain(initialGain)`.
- Namespaces: lower_case. All project code lives in `daw`.
- Macros: UPPER_CASE with the prefix `DAW_`. Prefer C++ to macros wherever possible.
- Files are named after their main class: `GainStage.h`, `GainStage.cpp`.

## Files

- The first line is `// SPDX-License-Identifier: AGPL-3.0-or-later`, with `#` in CMake files and
  scripts.
- Headers start with `#pragma once`.
- Include order, sorted by clang-format: the file's own header, project headers, JUCE, other
  libraries, standard library. JUCE is included through its module headers, for example
  `<juce_audio_basics/juce_audio_basics.h>`.

## Easy to understand and change

- Write direct code. No interfaces, factories or extra inheritance levels while there is only one
  implementation.
- One responsibility per class and file.
- Dependencies point one way: app to engine. The engine knows nothing about the user interface.
- Choose names that explain rather than comments that have to.
- No hard-coded values that a user might want to change, such as colours, sizes, shortcuts or
  default settings, and no user-visible text in code. They come from config and language files
  (architecture.md, section Customisation).

## Language

- C++20 without compiler extensions.
- Ownership through `std::unique_ptr`; no raw `new` or `delete`. `std::shared_ptr` only where
  ownership is really shared, such as nodes held by the graph and by its render plans.
