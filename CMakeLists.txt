cmake_minimum_required(VERSION 3.22)
project(MixBusProcessor VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Núcleo DSP sem JUCE (testável isoladamente)
add_library(mbp_dsp STATIC
    src/dsp/LevelMeter.cpp
    src/dsp/MixBusChain.cpp)
target_include_directories(mbp_dsp PUBLIC src)
target_compile_features(mbp_dsp PUBLIC cxx_std_17)
set_target_properties(mbp_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(MixBusProcessor
    COMPANY_NAME "MixBus"
    PLUGIN_MANUFACTURER_CODE Mbus
    PLUGIN_CODE Mbp1
    FORMATS VST3
    PRODUCT_NAME "Mix Bus Processor"
    PLUGIN_NAME "Mix Bus Processor"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Mastering
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(MixBusProcessor)

target_sources(MixBusProcessor PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(MixBusProcessor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MixBusProcessor PRIVATE
    mbp_dsp
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

enable_testing()
add_executable(MixBusTests tests/test_main.cpp)
target_link_libraries(MixBusTests PRIVATE mbp_dsp)
add_test(NAME dsp_unit_tests COMMAND MixBusTests)
