cmake_minimum_required(VERSION 3.22)

project(VoxStack VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(VOXSTACK_FORMATS "VST3;AU" CACHE STRING "Plugin formats to build")

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VoxStack
    COMPANY_NAME                "OndraCozy"
    COMPANY_WEBSITE             "https://github.com/OndraCozy"
    PLUGIN_MANUFACTURER_CODE    Ocoz
    PLUGIN_CODE                 Vxst
    FORMATS                     ${VOXSTACK_FORMATS}
    PRODUCT_NAME                "VoxStack"
    DESCRIPTION                 "Backing Vocal Processor"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Dynamics
    AU_MAIN_TYPE                kAudioUnitType_Effect
    BUNDLE_ID                   com.ondracozy.voxstack
)

target_sources(VoxStack PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_include_directories(VoxStack PRIVATE Source)

target_compile_definitions(VoxStack PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(VoxStack
    PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_plugin_client
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

option(VOXSTACK_TESTS "Build offline DSP/GUI sanity test" OFF)
if (VOXSTACK_TESTS)
    add_executable(VoxTest Tests/VoxTest.cpp)
    target_include_directories(VoxTest PRIVATE Source $<TARGET_PROPERTY:VoxStack,INCLUDE_DIRECTORIES>)
    target_compile_definitions(VoxTest PRIVATE $<TARGET_PROPERTY:VoxStack,COMPILE_DEFINITIONS>)
    target_link_libraries(VoxTest PRIVATE VoxStack)
endif()
