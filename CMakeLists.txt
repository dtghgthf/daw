# SPDX-License-Identifier: AGPL-3.0-or-later

cmake_minimum_required(VERSION 3.25)

project(daw VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Sanitizer flags must be set before the third-party code is added so that it is instrumented too.
include(Sanitizers)

# SYSTEM: warnings inside third-party headers must not break our -Werror builds.
add_subdirectory(external/JUCE EXCLUDE_FROM_ALL SYSTEM)
add_subdirectory(external/Catch2 EXCLUDE_FROM_ALL SYSTEM)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/Catch2/extras")

include(CompilerWarnings)
include(JuceLibrary)

add_subdirectory(src/engine)
add_subdirectory(src/platform)
add_subdirectory(src/app)

enable_testing()
add_subdirectory(tests)
