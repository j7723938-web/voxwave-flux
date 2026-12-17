cmake_minimum_required(VERSION 3.22)

# Both must be set before project()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(VoxWaveFlux VERSION 2.0.1 LANGUAGES C CXX)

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

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/modules/voxwave-liquid-glass/voxwave_liquid_glass/voxwave_liquid_glass.h")
    message(FATAL_ERROR "The Liquid Glass module is missing. Run: git submodule update --init --recursive")
endif()

# Shared VoxWave Liquid Glass UI (shader-based glass, widgets, theme)
juce_add_module(${CMAKE_CURRENT_SOURCE_DIR}/modules/voxwave-liquid-glass/voxwave_liquid_glass)

# Synthesis engine: the open-source Vital engine (GPLv3), headless parts only.
# Compiled as two unity files into the plugin target (it shares the target's JUCE).
set(VITAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vital")
file(GLOB VITAL_INCLUDE_DIRS LIST_DIRECTORIES true
    "${VITAL_DIR}/src/common" "${VITAL_DIR}/src/common/wavetable"
    "${VITAL_DIR}/src/synthesis/*")
list(FILTER VITAL_INCLUDE_DIRS EXCLUDE REGEX "\\.cpp$|\\.h$")
list(APPEND VITAL_INCLUDE_DIRS "${VITAL_DIR}/src/plugin" "${VITAL_DIR}/third_party" "${VITAL_DIR}/shim")
set(VITAL_SOURCES "${VITAL_DIR}/src/common.cpp" "${VITAL_DIR}/src/synthesis.cpp")

if(MSVC)
    set(VITAL_FLAGS /fp:fast /W0 /bigobj)
else()
    set(VITAL_FLAGS -ffast-math -w)
endif()
set_source_files_properties(${VITAL_SOURCES} PROPERTIES COMPILE_OPTIONS "${VITAL_FLAGS}")

function(flux_use_vital target)
    target_include_directories(${target} PRIVATE ${VITAL_INCLUDE_DIRS})
    target_compile_definitions(${target} PRIVATE HEADLESS=1 NO_AUTH=1)
    if(MSVC)
        # MSVC never defines __SSE2__ (x64 always has it), and juce_dsp.h defines it empty,
        # which breaks the engine's "#elif __SSE2__". A value set here wins over both.
        target_compile_definitions(${target} PRIVATE __SSE2__=1)
    endif()
    target_sources(${target} PRIVATE ${VITAL_SOURCES})
endfunction()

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

set(FLUX_CORE_SOURCES
    Source/PluginProcessor.cpp
    Source/Params.cpp
    Source/DSP/WavetableData.cpp
    Source/DSP/FactoryWavetables.cpp
    Source/DSP/LFOEngine.cpp
    Source/DSP/NoiseEngine.cpp
    Source/DSP/ModulationMatrix.cpp
    Source/Presets/FluxPreset.cpp
    Source/Presets/SerumPresetLoader.cpp
    Source/Presets/VitalConvert.cpp
    Source/Presets/PresetLibrary.cpp)

set(FLUX_UI_SOURCES
    Source/PluginEditor.cpp
    Source/UI/EngineControls.cpp
    Source/UI/WavetableView.cpp
    Source/UI/EnvelopeView.cpp
    Source/UI/LfoView.cpp
    Source/UI/Panels.cpp
    Source/UI/ModMatrix.cpp
    Source/UI/EffectsRack.cpp)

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
    ${FLUX_CORE_SOURCES}
    ${FLUX_UI_SOURCES})
flux_use_vital(VoxWaveFlux)

target_compile_definitions(VoxWaveFlux PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VoxWaveFlux
    PRIVATE
        FluxFactoryData
        juce::juce_audio_utils
        juce::juce_dsp
        voxwave_liquid_glass
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(VOXWAVE_BUILD_TESTS "Build the test program" OFF)

if(VOXWAVE_BUILD_TESTS)
    juce_add_console_app(VoxWaveFluxTests PRODUCT_NAME "VoxWaveFluxTests")

    target_sources(VoxWaveFluxTests PRIVATE
        Tests/FluxTests.cpp
        ${FLUX_CORE_SOURCES}
        ${FLUX_UI_SOURCES})
    flux_use_vital(VoxWaveFluxTests)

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
            voxwave_liquid_glass
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

