cmake_minimum_required(VERSION 3.22)
cmake_policy(SET CMP0091 NEW)
project(VENOM VERSION 0.2.0)

# Static MSVC runtime on Windows: the .vst3 then loads even on PCs without
# the matching Visual C++ redistributable installed.
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(VENOM
    COMPANY_NAME "D1NUBEATS"
    PLUGIN_MANUFACTURER_CODE D1nu
    PLUGIN_CODE Venm
    FORMATS VST3 Standalone
    PRODUCT_NAME "VENOM"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx" "Modulation" "Distortion")

juce_generate_juce_header(VENOM)

target_sources(VENOM PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(VENOM PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VENOM PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
