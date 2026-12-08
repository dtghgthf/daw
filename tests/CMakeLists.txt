# SPDX-License-Identifier: AGPL-3.0-or-later

add_executable(daw_tests
    app/ActionsTests.cpp
    app/AddTrackPanelTests.cpp
    app/AudioDeviceTests.cpp
    app/ConfigFileTests.cpp
    app/ControlsConfigTests.cpp
    app/DeviceCallbackTests.cpp
    app/DeviceSettingsTests.cpp
    app/EngineConfigTests.cpp
    app/FaderTests.cpp
    app/IconsTests.cpp
    app/LanguageTests.cpp
    app/MainMenuTests.cpp
    app/MeterBallisticsTests.cpp
    app/MixerConfigTests.cpp
    app/MixerLabelsTests.cpp
    app/MixerTests.cpp
    app/ShortcutSettingsTests.cpp
    app/TestDevice.cpp
    app/ThemeLookTests.cpp
    app/ThemeSettingsTests.cpp
    app/ThemeTests.cpp
    app/TypefacesTests.cpp
    engine/ChannelStripTests.cpp
    engine/ConnectionLevelGraphTests.cpp
    engine/GraphRendererTests.cpp
    engine/GraphRenderTests.cpp
    engine/GraphTests.cpp
    engine/GraphThreadingTests.cpp
    engine/LevelRampTests.cpp
    engine/ProcessingOrderTests.cpp
    engine/RenderPlanTests.cpp
    engine/SoloBusTests.cpp
    support/AudioComparison.cpp
    support/AudioComparisonTests.cpp
    support/ReferenceAudio.cpp
    support/ReferenceAudioTests.cpp)

# Test helpers are included with their folder, e.g. "support/TestSignals.h".
target_include_directories(daw_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(daw_tests PRIVATE daw_app daw_engine daw_juce daw_warnings
    Catch2::Catch2WithMain)

# DAW_CONFIG_DIRECTORY, DAW_FONT_DIRECTORY and DAW_ICON_DIRECTORY let the tests check the shipped
# files. The other two are used by defaultReferenceDirectories() in support/ReferenceAudio.cpp.
target_compile_definitions(daw_tests PRIVATE
    "DAW_CONFIG_DIRECTORY=\"${PROJECT_SOURCE_DIR}/config\""
    "DAW_FONT_DIRECTORY=\"${PROJECT_SOURCE_DIR}/resources/fonts\""
    "DAW_ICON_DIRECTORY=\"${PROJECT_SOURCE_DIR}/resources/icons\""
    "DAW_REFERENCE_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/references\""
    "DAW_RENDER_FAILURE_DIRECTORY=\"${CMAKE_CURRENT_BINARY_DIR}/render-failures\"")

include(Catch)
catch_discover_tests(daw_tests)
