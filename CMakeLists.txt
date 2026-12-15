cmake_minimum_required(VERSION 3.22)
project(AcousticStrummer VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout with -DJUCE_PATH=..., otherwise download it.
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(STRUMMER_FORMATS VST3)
if(APPLE)
    list(APPEND STRUMMER_FORMATS AU)
endif()

juce_add_plugin(AcousticStrummer
    COMPANY_NAME "Custom"
    PLUGIN_MANUFACTURER_CODE Cstm
    PLUGIN_CODE Astm
    FORMATS ${STRUMMER_FORMATS}
    PRODUCT_NAME "Acoustic Strummer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(AcousticStrummer PRIVATE Source/PluginProcessor.cpp)

target_compile_definitions(AcousticStrummer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AcousticStrummer
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Command-line test of the strum engine (no DAW needed)
option(STRUMMER_TESTS "Build engine tests" OFF)
if(STRUMMER_TESTS)
    juce_add_console_app(StrumTest PRODUCT_NAME "StrumTest")
    target_sources(StrumTest PRIVATE Tests/StrumTest.cpp)
    target_include_directories(StrumTest PRIVATE Source)
    target_compile_definitions(StrumTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(StrumTest PRIVATE juce::juce_audio_basics juce::juce_core
        PUBLIC juce::juce_recommended_config_flags)
endif()
