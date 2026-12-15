cmake_minimum_required(VERSION 3.22)

# Both must be set before project()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(VoxWaveFlux VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(FATAL_ERROR "JUCE is missing. Run: git submodule update --init")
endif()

add_subdirectory(JUCE EXCLUDE_FROM_ALL)

set(VOXWAVE_FORMATS VST3)
if(APPLE)
    list(APPEND VOXWAVE_FORMATS AU)
endif()

# Factory presets are embedded, so the plugin works without an installer
file(GLOB_RECURSE FLUX_FACTORY_PRESETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Factory Presets/*.flux")
juce_add_binary_data(FluxFactoryData
    HEADER_NAME FluxFactoryData.h
    NAMESPACE FluxFactoryData
    SOURCES ${FLUX_FACTORY_PRESETS})

set(FLUX_DSP_SOURCES
    Source/Params.cpp
    Source/DSP/WavetableData.cpp
    Source/DSP/FactoryWavetables.cpp
    Source/DSP/WavetableOscillator.cpp
    Source/DSP/NoiseEngine.cpp
    Source/DSP/FilterEngine.cpp
    Source/DSP/LFOEngine.cpp
    Source/DSP/ModulationMatrix.cpp
    Source/DSP/EffectsChain.cpp
    Source/DSP/VoiceManager.cpp
    Source/Presets/FluxPreset.cpp
    Source/Presets/VitalPresetLoader.cpp
    Source/Presets/SerumPresetLoader.cpp
    Source/Presets/PresetLibrary.cpp)

set(FLUX_UI_SOURCES
    Source/PluginEditor.cpp
    Source/UI/Widgets.cpp
    Source/UI/WavetableDisplay.cpp
    Source/UI/OscillatorPanel.cpp
    Source/UI/FilterPanel.cpp
    Source/UI/ModulatorPanels.cpp
    Source/UI/ModMatrixPanel.cpp
    Source/UI/EffectsPanel.cpp
    Source/UI/PresetBrowser.cpp)

juce_add_plugin(VoxWaveFlux
    PRODUCT_NAME "VoxWave Flux"
    COMPANY_NAME "VoxWave"
    BUNDLE_ID com.voxwave.flux
    DESCRIPTION "Wavetable synthesizer"
    PLUGIN_MANUFACTURER_CODE Vxwv
    PLUGIN_CODE Vflx
    FORMATS ${VOXWAVE_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(VoxWaveFlux PRIVATE
    Source/PluginProcessor.cpp
    ${FLUX_DSP_SOURCES}
    ${FLUX_UI_SOURCES})

target_compile_definitions(VoxWaveFlux PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VoxWaveFlux
    PRIVATE
        FluxFactoryData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(VOXWAVE_BUILD_TESTS "Build the test program" OFF)

if(VOXWAVE_BUILD_TESTS)
    juce_add_console_app(VoxWaveFluxTests PRODUCT_NAME "VoxWaveFluxTests")

    target_sources(VoxWaveFluxTests PRIVATE
        Tests/FluxTests.cpp
        Source/PluginProcessor.cpp
        ${FLUX_DSP_SOURCES}
        ${FLUX_UI_SOURCES})

    target_compile_definitions(VoxWaveFluxTests PRIVATE
        JucePlugin_Name="VoxWave Flux"
        JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

    target_link_libraries(VoxWaveFluxTests
        PRIVATE
            FluxFactoryData
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

