# SPDX-License-Identifier: AGPL-3.0-or-later

# Platform-neutral headers in this folder, one implementation per operating system below it.
if(APPLE)
    add_library(daw_platform STATIC macos/AudioDeviceTypes.cpp macos/MenuBar.cpp
        macos/ShippedFiles.cpp)
else()
    message(FATAL_ERROR "The platform layer exists only for macOS so far.")
endif()

target_include_directories(daw_platform PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(daw_platform PUBLIC daw_juce PRIVATE daw_warnings)
