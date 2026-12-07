# SPDX-License-Identifier: AGPL-3.0-or-later

# JUCE normally compiles its modules into every target that links them. daw_juce compiles them once
# and passes their include paths and definitions on to whoever links daw_juce. The include paths
# are marked SYSTEM so that our warnings don't fire inside JUCE headers.
add_library(daw_juce STATIC)

target_link_libraries(daw_juce PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_utils
    juce::juce_graphics
    juce::juce_gui_basics)

target_include_directories(daw_juce SYSTEM INTERFACE
    $<TARGET_PROPERTY:daw_juce,INCLUDE_DIRECTORIES>)
target_compile_definitions(daw_juce INTERFACE
    $<TARGET_PROPERTY:daw_juce,COMPILE_DEFINITIONS>)
