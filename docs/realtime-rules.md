# Real-time rules in detail

The rules are listed in CLAUDE.md. This document explains why they exist, where the usual traps
are and how they are enforced.

## Why

The audio interface asks for the next block of samples at a fixed rate, for example 128 samples
at 48 kHz every 2.7 ms. If the audio thread misses that deadline, the result is a dropout: an
audible click or gap. Only the worst case counts. An operation whose duration has no upper bound
can cause a dropout even if it is fast nearly every time.

## What runs on the audio thread

The audio device callback and everything it calls: graph processing, every node, plugin
processing. The offline renderer runs the same code, so render tests exercise the same paths.

## Traps

### Memory allocation and release

Allocators may take locks and may ask the operating system for memory, both without a time limit.

- `std::vector::push_back`, `resize` or `insert` beyond the reserved capacity
- `std::string`, `juce::String`, `std::format`, `std::to_string`
- `std::function` storing a callable that doesn't fit its internal buffer
- `new`, `delete`, `std::make_unique`, `std::make_shared`
- releasing the last `std::shared_ptr` to an object, which runs its destructor and `delete`
- `juce::AudioBuffer::setSize` beyond the allocated size, `juce::Array::add`
- throwing an exception, which allocates the exception object

Memory prepared before processing starts, for example buffers sized when the audio device starts,
can be used freely.

### Locks and waiting

A lock held by another thread makes the audio thread wait as long as that thread holds it, and
the other thread may be paused by the scheduler at exactly that moment (priority inversion).

- `std::mutex`, `juce::CriticalSection`, `juce::SpinLock` (spinning is waiting too)
- `juce::MessageManagerLock`, `std::condition_variable`, waiting on a `std::future`
- `std::atomic<T>` for a `T` that is not lock-free, which uses a hidden lock

### File, network and console access, logging

These go through the operating system and can block on a slow disk, the network or a full output
pipe.

- `DBG`, `juce::Logger`, `printf`, `std::cout`
- reading audio or config files on demand

### System calls of unpredictable duration

- sleeping, creating or joining threads
- opening devices or querying hardware
- mapping or locking memory

## Talking to other threads

Only through:

- lock-free single-producer, single-consumer FIFOs with a preallocated buffer, such as
  `juce::AbstractFifo`
- `std::atomic` for values that fit, checked with `static_assert(std::atomic<T>::is_always_lock_free)`

Objects the audio thread stops using are handed to another thread, which frees them.

## Enforcement

- Compile time: functions that run on the audio thread are marked `[[clang::nonblocking]]`. With
  `-Wfunction-effects`, an error in our builds, the compiler reports calls inside them that may
  allocate, lock or block, as far as it can see the called code. Marked functions are also
  `noexcept`. The compiler reports a definition without it, but not a declaration alone, such as a
  pure virtual function. A definition outside the class repeats the mark, which the compiler
  requires:
  `void process(int numSamples) noexcept [[clang::nonblocking]];`
- The compiler accepts a call only if the called function is marked too or if it can see and check
  its definition. JUCE marks none of its functions and defines most of its audio functions in
  `.cpp` files, so even `AudioBuffer::clear` is reported, and in debug builds every `jassert`.
  Audio thread code in the engine therefore doesn't call JUCE. It uses plain pointers to the
  samples and its own sample loops.
- A call the compiler can't check, but that is known to be real-time safe, goes into a small
  boundary function. The function is marked `[[clang::nonblocking]]`, switches the warning off for
  that call only and says in a comment why the call is safe. RealtimeSanitizer still checks it at
  run time.

  ```cpp
  void boundaryFunction() [[clang::nonblocking]] {
  #pragma clang diagnostic push
  #pragma clang diagnostic ignored "-Wfunction-effects" // Reason why the call is safe.
      callTheCompilerCannotCheck();
  #pragma clang diagnostic pop
  }
  ```

- An override of a `[[clang::nonblocking]]` virtual function is marked as well. Only Homebrew LLVM
  reports a missing mark (`-Wfunction-effect-redeclarations`), so the `rtsan` preset catches it and
  Apple Clang builds don't.
- Run time: the `rtsan` preset builds with RealtimeSanitizer. It stops the program at the first
  allocation, lock or blocking system call inside a `[[clang::nonblocking]]` function. This
  includes code the compiler can't see, such as JUCE internals, the operating system and plugins.
- Data races: the `tsan` preset finds unsynchronised access between the audio thread and other
  threads.
- Review: the rules are part of the definition of done in workflow.md.
