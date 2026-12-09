# SPDX-License-Identifier: AGPL-3.0-or-later

# The application code without main(), as a library so that the tests can reach it.
add_library(daw_app STATIC
    Actions.cpp
    AddTrackPanel.cpp
    AudioDevice.cpp
    AudioEngine.cpp
    ChannelSettings.cpp
    ConfigFile.cpp
    ControlsConfig.cpp
    DeviceCallback.cpp
    DeviceSettings.cpp
    EngineConfig.cpp
    Fader.cpp
    Icons.cpp
    Language.cpp
    MainMenu.cpp
    MainWindow.cpp
    MeterBallistics.cpp
    MeterView.cpp
    Mixer.cpp
    MixerConfig.cpp
    MixerLabels.cpp
    MixerView.cpp
    PanDial.cpp
    RoutingMatrix.cpp
    SendRow.cpp
    SettingsWindow.cpp
    ShortcutSettings.cpp
    StripView.cpp
    Theme.cpp
    ThemeLook.cpp
    ThemeSettings.cpp
    Typefaces.cpp)

target_link_libraries(daw_app PUBLIC daw_engine daw_juce PRIVATE daw_warnings)

# The text of macOS's microphone request is user-visible, so it comes from the English language
# file.
set(english_language_file "${PROJECT_SOURCE_DIR}/config/languages/en.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${english_language_file}")
file(READ "${english_language_file}" english_language)
string(JSON microphone_text GET "${english_language}" texts app.microphonePermission)

juce_add_gui_app(daw
    PRODUCT_NAME "daw"
    BUNDLE_ID io.github.dtghgthf.daw
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "${microphone_text}")

target_sources(daw PRIVATE Main.cpp)
target_compile_definitions(daw PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:daw,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:daw,JUCE_VERSION>")
target_link_libraries(daw PRIVATE daw_app daw_platform daw_warnings)
juce_add_bundle_resources_directory(daw "${PROJECT_SOURCE_DIR}/config")
juce_add_bundle_resources_directory(daw "${PROJECT_SOURCE_DIR}/resources/fonts")
juce_add_bundle_resources_directory(daw "${PROJECT_SOURCE_DIR}/resources/icons")
