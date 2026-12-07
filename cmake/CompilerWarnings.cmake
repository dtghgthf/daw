# SPDX-License-Identifier: AGPL-3.0-or-later

# Warnings for our own targets. JUCE's curated list is the base; third-party code doesn't get these.
add_library(daw_warnings INTERFACE)
target_link_libraries(daw_warnings INTERFACE juce::juce_recommended_warning_flags)
target_compile_options(daw_warnings INTERFACE
    -Werror
    -Wextra
    -Wold-style-cast
    -Wimplicit-fallthrough
    -Wnon-virtual-dtor
    # Implicit float-to-double conversions cost time in audio code and are rarely intended.
    -Wdouble-promotion
    # Reports calls that may allocate or block inside functions marked [[clang::nonblocking]].
    -Wfunction-effects
    # Reports a definition marked [[clang::nonblocking]] without noexcept. Apple Clang turns it on
    # with -Wall, Homebrew LLVM doesn't.
    -Wperf-constraint-implies-noexcept)

# Reports an override that drops [[clang::nonblocking]] from the function it overrides. Homebrew
# LLVM (rtsan preset) knows this warning; Apple Clang 21 doesn't yet.
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-Wfunction-effect-redeclarations DAW_HAS_FUNCTION_EFFECT_REDECLARATIONS)
if(DAW_HAS_FUNCTION_EFFECT_REDECLARATIONS)
    target_compile_options(daw_warnings INTERFACE -Wfunction-effect-redeclarations)
endif()
