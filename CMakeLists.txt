# © 2026 Danvion Michael Grant — all rights reserved
# Vocal Filter — FL Studio vocal multi-FX plugin (VST3 / AU / Standalone)
cmake_minimum_required (VERSION 3.22)

set (CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")

project (VocalFilter VERSION 1.0.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory (JUCE)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable (JUCE)
endif()

set (FORMATS VST3 Standalone)
if (APPLE)
    list (APPEND FORMATS AU)
endif()

juce_add_plugin (VocalFilter
    PRODUCT_NAME "Vocal Filter"
    COMPANY_NAME "Danvion Michael Grant"
    COMPANY_COPYRIGHT "Copyright (c) 2026 Danvion Michael Grant - all rights reserved"
    BUNDLE_ID com.dmgrant.vocalfilter
    PLUGIN_MANUFACTURER_CODE Dmgr
    PLUGIN_CODE Vflt
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

juce_add_binary_data (VocalFilterAssets SOURCES Assets/background.jpg)

set (VF_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources (VocalFilter PRIVATE ${VF_SOURCES})

set (VF_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)
target_compile_definitions (VocalFilter PUBLIC ${VF_DEFS})
if (MSVC)
    target_compile_options (VocalFilter PRIVATE /utf-8 /bigobj)
endif()

target_link_libraries (VocalFilter
    PRIVATE
        VocalFilterAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- tests (local only)
option (BUILD_HOST_TEST "Build the engine unit test and the host test" OFF)
if (BUILD_HOST_TEST)
    add_executable (EngineTest Tests/EngineTest.cpp)
    target_compile_features (EngineTest PRIVATE cxx_std_17)

    juce_add_console_app (VocalFilterHostTest PRODUCT_NAME "VocalFilterHostTest")
    target_sources (VocalFilterHostTest PRIVATE Tests/HostTest.cpp ${VF_SOURCES})
    target_compile_definitions (VocalFilterHostTest PRIVATE ${VF_DEFS} JucePlugin_Name="Vocal Filter" JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries (VocalFilterHostTest PRIVATE VocalFilterAssets juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
