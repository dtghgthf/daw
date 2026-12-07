# SPDX-License-Identifier: AGPL-3.0-or-later

add_executable(daw_tests
    engine/GraphRendererTests.cpp
    engine/GraphTests.cpp
    engine/GraphThreadingTests.cpp
    engine/ProcessingOrderTests.cpp
    engine/RenderPlanTests.cpp
    support/AudioComparison.cpp
    support/AudioComparisonTests.cpp
    support/ReferenceAudio.cpp
    support/ReferenceAudioTests.cpp)

# Test helpers are included with their folder, e.g. "support/TestSignals.h".
target_include_directories(daw_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(daw_tests PRIVATE daw_engine daw_juce daw_warnings Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(daw_tests)
