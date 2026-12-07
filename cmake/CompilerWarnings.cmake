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
    -Wfunction-effects)
