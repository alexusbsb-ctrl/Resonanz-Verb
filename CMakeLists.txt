cmake_minimum_required(VERSION 3.22)
project(ResonanzVerb VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ResonanzVerb
    COMPANY_NAME "Resonanz Audio"
    BUNDLE_ID com.resonanzaudio.resonanzverb
    PLUGIN_MANUFACTURER_CODE Rsnz
    PLUGIN_CODE RzVb
    FORMATS VST3 Standalone
    PRODUCT_NAME "Resonanz Verb"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Reverb
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Gera JuceHeader.h, utilizado pelos arquivos em Source/.
juce_generate_juce_header(ResonanzVerb)

target_sources(ResonanzVerb PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/WaveguideReverb.cpp)

target_include_directories(ResonanzVerb PRIVATE Source)

target_compile_definitions(ResonanzVerb PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ResonanzVerb PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
