cmake_minimum_required(VERSION 3.22)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# These MUST come before project(): that is where CMake configures the Apple
# toolchain and reads them. Set afterwards, CMAKE_OSX_DEPLOYMENT_TARGET is
# ignored outright and the architectures are unreliable.
#
# 10.13 is JUCE 8's floor. It has to be well below 11.0 or the plugin refuses
# to load on Catalina (10.15); the arm64 slice of a universal build is clamped
# up to 11.0 by the toolchain on its own, so this costs nothing.
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS deployment version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Target architectures")
endif()

# The version is the git tag's (cmake/Version.cmake), nowhere else.
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake)
project(SpectralDede VERSION ${DEDE_VERSION_NUMBER} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE and FxmeTools: sibling clones (../JUCE, ../FxmeTools) or the pinned
# commits; sets JUCE_DIR and FXMETOOLS_DIR, adds JUCE and includes
# FxmeTools.cmake (the module, FxmeCore linked into it, fxmetools_add_clap()).
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Dependencies.cmake)

# The module and FxmeCore are linked directly rather than through
# fxmetools_attach: SpectralDede compiles none of the WDL sources. The band
# splitter runs on fxme::RealFft (so its levels match fxme::SpectrumAnalyzer
# exactly), and the reverb engine it does take from WDL (WDL/verbengine.h,
# included by <FxmeTools/dsp/Reverb.h>) is header-only: FxmeTools' WDL
# submodule only has to be checked out, which FetchContent does.
#
# FxmeTools is split in two: the JUCE module, and FxmeCore, the JUCE-free half
# under core/. Core is a second include root for the very same
# <FxmeTools/...> spelling, carried by the FxmeCore target.

juce_add_plugin(SpectralDede
    COMPANY_NAME                "FX-Mechanics"
    COMPANY_WEBSITE             "www.fx-mechanics.com"
    PLUGIN_MANUFACTURER_CODE    FXME
    PLUGIN_CODE                 DEDE
    FORMATS                     AU VST3 Standalone
    COPY_PLUGIN_AFTER_BUILD     TRUE
    PRODUCT_NAME                "SpectralDede"
    DESCRIPTION                 "FX-Mechanics spectral multi-delay and reverb"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Fx Delay Reverb
    AU_MAIN_TYPE                kAudioUnitType_Effect
    BUNDLE_ID                   "com.FXMechanics.SpectralDede"
)

# CLAP, beside AU/VST3/Standalone (clap-juce-extensions; see
# fxmetools_add_clap in FxmeTools.cmake). The ID is permanent once released.
fxmetools_add_clap(SpectralDede
    ID       "com.fx-mechanics.SpectralDede"
    FEATURES audio-effect delay reverb stereo)

# Source files are discovered recursively so adding a new component does not
# require editing this file. Re-run the CMake configure after adding files.
file(GLOB_RECURSE DEDE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h
)

target_sources(SpectralDede PRIVATE ${DEDE_SOURCES})

# Make every subdirectory under Source/ an include root so headers can be
# included by name regardless of where a component lives.
file(GLOB DEDE_INCLUDE_DIRS LIST_DIRECTORIES true
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*
)
list(FILTER DEDE_INCLUDE_DIRS EXCLUDE REGEX "\\.(c|cc|cpp|cxx|h|hpp|hxx|mm)$")
target_include_directories(SpectralDede PRIVATE ${DEDE_INCLUDE_DIRS})

# The version the window shows, in a generated header (rewritten only when
# it changes, so a new commit recompiles the editor, not the whole plugin);
# version.txt for the release workflow (the macOS installer's version, and
# the check against the tag).
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SpectralDedeVersion.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/SpectralDedeVersion.h @ONLY)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/version.txt "${DEDE_VERSION_NUMBER}\n")
target_include_directories(SpectralDede PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

# Image assets (logo, artwork) and factory preset XML. The global presets
# are APVTS-state XML saved by the plugin; PresetManager keeps every embedded
# "*_xml" resource whose root tag matches the APVTS state type ("Parameters")
# and ignores the rest, so images and presets can share one binary-data blob.
# The region presets (Assets/Regions) are FxmeModulePreset files of module
# "SpectralRegion", kept by the region preset library and ignored by the
# global manager. Binary-data names come from file names only: keep them
# distinct across the two folders.
# DEDE_HAS_BINARY_DATA lets the processor fall back to a user-presets-only
# manager while the Assets folder is still empty.
file(GLOB DEDE_ASSETS CONFIGURE_DEPENDS
                      ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/*.png
                      ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/*.jpg
                      ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/*.xml
                      ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/Regions/*.xml)
if(DEDE_ASSETS)
    juce_add_binary_data(SpectralDedeBinaryData SOURCES ${DEDE_ASSETS})
    set_target_properties(SpectralDedeBinaryData PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION OFF)
    target_link_libraries(SpectralDede PRIVATE SpectralDedeBinaryData)
    target_compile_definitions(SpectralDede PRIVATE DEDE_HAS_BINARY_DATA=1)
else()
    target_compile_definitions(SpectralDede PRIVATE DEDE_HAS_BINARY_DATA=0)
endif()

juce_generate_juce_header(SpectralDede)

# FxmeTools' module preset tests (ModulePresetLibrary / ModulePresetTarget),
# on request: -DDEDE_BUILD_PRESET_TESTS=ON, target FxmeToolsPresetTests.
option(DEDE_BUILD_PRESET_TESTS "Build FxmeTools' module preset tests" OFF)
if(DEDE_BUILD_PRESET_TESTS)
    add_subdirectory(${FXMETOOLS_DIR}/tests/presets FxmeToolsPresetTests)
endif()

target_compile_definitions(SpectralDede
    PUBLIC
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=1
)

target_link_libraries(SpectralDede
    PRIVATE
        FxmeTools
        FxmeCore
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
