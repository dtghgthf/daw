# SPDX-License-Identifier: AGPL-3.0-or-later

add_executable(daw_tests
    engine/ProcessingOrderTests.cpp
    support/AudioComparison.cpp
    support/AudioComparisonTests.cpp
    support/ReferenceAudio.cpp
    support/ReferenceAudioTests.cpp)

target_link_libraries(daw_tests PRIVATE daw_engine daw_juce daw_warnings Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(daw_tests)
