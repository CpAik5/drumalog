cmake_minimum_required(VERSION 3.22)

# macOS: build universal binaries (Apple Silicon + Intel) so hosts running under
# Rosetta (e.g. Ableton Live 10) can load the plugin too.
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()

project(Drumalog VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(DRUMALOG_BUILD_TESTS "Build the offline render / sanity test tool" ON)
option(DRUMALOG_COPY_PLUGIN "Copy the VST3 / AU to the user plugin folders after build" OFF)

# ---------------------------------------------------------------------------
# JUCE
#   * By default JUCE is downloaded with FetchContent.
#   * To use a local checkout:  -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

set(DRUMALOG_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DRUMALOG_FORMATS AU)   # Audio Unit for Logic, GarageBand and Live 10
endif()

juce_add_plugin(Drumalog
    COMPANY_NAME                "Drumalog"
    PLUGIN_MANUFACTURER_CODE    Drml
    PLUGIN_CODE                 Drm1
    FORMATS                     ${DRUMALOG_FORMATS}
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    PRODUCT_NAME                "Drumalog"
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${DRUMALOG_COPY_PLUGIN}
    VST3_CATEGORIES             Instrument Drum
    BUNDLE_ID                   com.drumalog.drumalog)

set(DRUMALOG_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/Sequencer.cpp
    Source/Presets.cpp
    Source/dsp/Voices.cpp
    Source/dsp/MasterBus.cpp
    Source/ui/LookAndFeel.cpp
    Source/ui/StepGrid.cpp
    Source/ui/Panels.cpp)

target_sources(Drumalog PRIVATE ${DRUMALOG_SOURCES})

target_include_directories(Drumalog PRIVATE Source)

target_compile_definitions(Drumalog PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Drumalog
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Offline render test: renders every voice + a demo pattern to WAV, checks
# for NaN/denormals/clipping and measures real-time CPU load.
# ---------------------------------------------------------------------------
if(DRUMALOG_BUILD_TESTS)
    juce_add_console_app(DrumalogRenderTest PRODUCT_NAME "DrumalogRenderTest")
    target_sources(DrumalogRenderTest PRIVATE tests/RenderTest.cpp ${DRUMALOG_SOURCES})
    target_include_directories(DrumalogRenderTest PRIVATE Source)
    target_compile_definitions(DrumalogRenderTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(DrumalogRenderTest PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)

    # Loads the built VST3 through JUCE's hosting layer and stress-tests it.
    juce_add_console_app(DrumalogHostTest PRODUCT_NAME "DrumalogHostTest")
    target_sources(DrumalogHostTest PRIVATE tests/HostTest.cpp)
    target_compile_definitions(DrumalogHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(DrumalogHostTest PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags)
endif()
