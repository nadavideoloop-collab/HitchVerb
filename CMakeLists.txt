cmake_minimum_required(VERSION 3.22)

project(HitchVerb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if given (-DJUCE_DIR=path), otherwise download it
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to an existing JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

option(HITCHVERB_BUILD_TOOLS "Build the offline render / snapshot test tool" OFF)

set(HV_FORMATS VST3)
if(APPLE)
    list(APPEND HV_FORMATS AU)
endif()

juce_add_plugin(HitchVerb
    COMPANY_NAME "Hitch Audio"
    PLUGIN_MANUFACTURER_CODE Htch
    PLUGIN_CODE Hvrb
    FORMATS ${HV_FORMATS} Standalone
    PRODUCT_NAME "HitchVerb"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect)

juce_add_binary_data(HitchVerbAssets
    SOURCES
        Assets/panel.png
        Assets/body_function.png
        Assets/body_size.png
        Assets/ind_damping.png
        Assets/ind_decay.png
        Assets/ind_diffusion.png
        Assets/ind_doubling.png
        Assets/ind_early.png
        Assets/ind_highcut.png
        Assets/ind_late.png
        Assets/ind_lowcut.png
        Assets/ind_mix.png
        Assets/ind_predelay.png
        Assets/ind_trim.png
        Assets/toggle_up_power.png
        Assets/toggle_up_input.png)

set(HV_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(HitchVerb PRIVATE ${HV_SOURCES})
target_include_directories(HitchVerb PRIVATE Source)

target_compile_definitions(HitchVerb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(HitchVerb
    PRIVATE
        HitchVerbAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(HITCHVERB_BUILD_TOOLS)
    juce_add_console_app(HitchVerbTool PRODUCT_NAME "HitchVerbTool")
    target_sources(HitchVerbTool PRIVATE Tools/TestTool.cpp ${HV_SOURCES})
    target_include_directories(HitchVerbTool PRIVATE Source)
    target_compile_definitions(HitchVerbTool PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 HV_TOOL=1
        JucePlugin_Name="HitchVerb" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(HitchVerbTool PRIVATE
        HitchVerbAssets juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
