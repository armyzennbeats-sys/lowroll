cmake_minimum_required(VERSION 3.22)

project(LowRoll VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout with -DLOWROLL_JUCE_DIR=/path/to/JUCE, otherwise download it
set(LOWROLL_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout")
if(LOWROLL_JUCE_DIR)
    add_subdirectory(${LOWROLL_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(LOWROLL_FORMATS VST3 AU Standalone)
else()
    set(LOWROLL_FORMATS VST3 Standalone)
endif()

juce_add_plugin(LowRoll
    PRODUCT_NAME "LowRoll"
    COMPANY_NAME "World Is Bond"
    BUNDLE_ID "com.lowroll.bassline"
    PLUGIN_MANUFACTURER_CODE Lwrl
    PLUGIN_CODE LwR1
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    ICON_BIG Resources/app_icon.png
    FORMATS ${LOWROLL_FORMATS})

juce_add_binary_data(LowRollAssets
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES Resources/wordmark.png Resources/icon.png
            Resources/fonts/Yellowtail-Regular.ttf)

target_sources(LowRoll PRIVATE
    Source/Engine.cpp
    Source/Harmony.cpp
    Source/Analyzer.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(LowRoll PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(LowRoll
    PRIVATE
        LowRollAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
