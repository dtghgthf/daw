# SPDX-License-Identifier: AGPL-3.0-or-later

# The flags apply to every target, JUCE and Catch2 included: ThreadSanitizer reports false races
# for code it cannot see, and AddressSanitizer misses errors inside uninstrumented code.

set(DAW_SANITIZER "" CACHE STRING "Sanitizer for this build: address, thread, realtime or empty")
set_property(CACHE DAW_SANITIZER PROPERTY STRINGS "" address thread realtime)

if(DAW_SANITIZER STREQUAL "")
    return()
endif()

if(DAW_SANITIZER STREQUAL "address")
    set(sanitizerFlags -fsanitize=address,undefined -fno-sanitize-recover=undefined)
elseif(DAW_SANITIZER STREQUAL "thread")
    set(sanitizerFlags -fsanitize=thread)
elseif(DAW_SANITIZER STREQUAL "realtime")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        message(FATAL_ERROR "Apple Clang has no RealtimeSanitizer runtime. Use the rtsan preset, "
                            "which builds with Homebrew LLVM.")
    endif()
    set(sanitizerFlags -fsanitize=realtime)
else()
    message(FATAL_ERROR "Unknown DAW_SANITIZER '${DAW_SANITIZER}'")
endif()

add_compile_options(${sanitizerFlags} -fno-omit-frame-pointer)
add_link_options(${sanitizerFlags})
