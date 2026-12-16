cmake_minimum_required(VERSION 3.22)
project(AcousticStrummer VERSION 0.2.0)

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

# VST3: an instrument with a silent stereo output and MIDI out.
# Cubase, Studio One, Reaper and Bitwig route its MIDI output to another instrument track.
juce_add_plugin(AcousticStrummer
    COMPANY_NAME "Custom"
    PLUGIN_MANUFACTURER_CODE Cstm
    PLUGIN_CODE Astm
    FORMATS VST3
    PRODUCT_NAME "Acoustic Strummer"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Generator
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(STRUMMER_TARGETS AcousticStrummer)

# AU (Mac): a MIDI FX plugin for Logic.
if(APPLE)
    juce_add_plugin(AcousticStrummerAU
        COMPANY_NAME "Custom"
        PLUGIN_MANUFACTURER_CODE Cstm
        PLUGIN_CODE Astf
        FORMATS AU
        PRODUCT_NAME "Acoustic Strummer"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    list(APPEND STRUMMER_TARGETS AcousticStrummerAU)
endif()

foreach(t IN LISTS STRUMMER_TARGETS)
    target_sources(${t} PRIVATE Source/PluginProcessor.cpp)
    target_compile_definitions(${t} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(${t}
        PRIVATE
            juce::juce_audio_processors
            juce::juce_gui_basics
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endforeach()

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
