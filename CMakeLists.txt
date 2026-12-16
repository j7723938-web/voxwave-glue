cmake_minimum_required(VERSION 3.22)

# Both must be set before project()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(VoxWaveGlue VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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

set(VOXWAVE_FORMATS VST3)
if(APPLE)
    list(APPEND VOXWAVE_FORMATS AU)
endif()

juce_add_plugin(VoxWaveGlue
    PRODUCT_NAME "VoxWave Glue"
    COMPANY_NAME "VoxWave"
    BUNDLE_ID com.voxwave.glue
    DESCRIPTION "VCA bus compressor"
    PLUGIN_MANUFACTURER_CODE Vxwv
    PLUGIN_CODE Vglu
    FORMATS ${VOXWAVE_FORMATS}
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(VoxWaveGlue PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/DSP/GlueCompressor.cpp
    Source/DSP/SidechainFilter.cpp
    Source/DSP/SoftClipper.cpp)

target_compile_definitions(VoxWaveGlue PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VoxWaveGlue
    PRIVATE
        juce::juce_audio_utils
        voxwave_liquid_glass
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
