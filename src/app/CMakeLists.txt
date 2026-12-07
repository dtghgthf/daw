# SPDX-License-Identifier: AGPL-3.0-or-later

# The application code without main(), as a library so that the tests can reach it.
add_library(daw_app STATIC
    AudioEngine.cpp
    ConfigFile.cpp
    DeviceCallback.cpp
    Language.cpp
    Theme.cpp)

target_link_libraries(daw_app PUBLIC daw_engine daw_juce PRIVATE daw_warnings)
