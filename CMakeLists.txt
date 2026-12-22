cmake_minimum_required(VERSION 3.22)

project(Planets
    VERSION   1.0.0
    LANGUAGES C CXX
    DESCRIPTION "Planets - four-oscillator synthesizer with eight engines and orbital modulation")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /bigobj)
    # Static CRT: the plugin carries its own runtime, so it loads on any machine
    # without the Visual C++ Redistributable installed.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# JUCE: fetched automatically, or point PLANETS_JUCE_PATH at a local checkout.
# ---------------------------------------------------------------------------
set(PLANETS_JUCE_PATH "" CACHE PATH "Path to an existing JUCE checkout")
set(PLANETS_JUCE_TAG  "9.0.7" CACHE STRING "JUCE tag to fetch")

if(PLANETS_JUCE_PATH)
    add_subdirectory(${PLANETS_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${PLANETS_JUCE_TAG}
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Embedded resources: planet surfaces, height maps, cloud layers, fonts.
# ---------------------------------------------------------------------------
file(GLOB PLANETS_RESOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/planets/*.jpg
    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/planets/*.png
    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/*.ttf)

juce_add_binary_data(PlanetsData
    HEADER_NAME BinaryData.h
    NAMESPACE   BinaryData
    SOURCES     ${PLANETS_RESOURCES})

if(NOT MSVC)
    set_target_properties(PlanetsData PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

file(GLOB_RECURSE PLANETS_ENGINE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/engine/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/lab/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/fx/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/presets/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/planets/*.cpp)

file(GLOB_RECURSE PLANETS_UI_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/ui/*.cpp)

set(PLANETS_COMMON_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_USE_XINPUT=0)

# ---------------------------------------------------------------------------
# The plugin
# ---------------------------------------------------------------------------
set(PLANETS_FORMATS VST3 Standalone CACHE STRING "Plugin formats to build")

# The bundle ID and four-character plug-in codes identify existing sessions.
juce_add_plugin(Planets
    COMPANY_NAME                "HenokHabtamu-72"
    COMPANY_WEBSITE             "https://github.com/HenokHabtamu-72/Planets"
    BUNDLE_ID                   "com.pxfaudio.planets"
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Pxfa
    PLUGIN_CODE                 Plnt
    VST3_CATEGORIES             "Instrument" "Synth"
    FORMATS                     ${PLANETS_FORMATS}
    PRODUCT_NAME                "Planets")

target_sources(Planets PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${PLANETS_ENGINE_SOURCES}
    ${PLANETS_UI_SOURCES})

target_include_directories(Planets PRIVATE Source)
target_compile_definitions(Planets PUBLIC ${PLANETS_COMMON_DEFS})

target_link_libraries(Planets
    PRIVATE
        PlanetsData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Offline tools (render presets to WAV, render UI screenshots). Not shipped.
# ---------------------------------------------------------------------------
option(PLANETS_BUILD_TOOLS "Build offline render / screenshot tools" OFF)

if(PLANETS_BUILD_TOOLS)
    juce_add_console_app(planets_render PRODUCT_NAME "planets_render")
    target_sources(planets_render PRIVATE
        tools/RenderTool.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        ${PLANETS_ENGINE_SOURCES}
        ${PLANETS_UI_SOURCES})
    target_include_directories(planets_render PRIVATE Source)
    target_compile_definitions(planets_render PRIVATE ${PLANETS_COMMON_DEFS}
        JUCE_STANDALONE_APPLICATION=1 PLANETS_OFFLINE_TOOL=1)
    if(WIN32 AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tools/DevTools.h)
        target_compile_definitions(planets_render PRIVATE JUCE_PLUGINHOST_VST3=1)
    endif()
    target_link_libraries(planets_render
        PRIVATE
            PlanetsData
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
