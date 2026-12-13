cmake_minimum_required(VERSION 3.22)
# Windows : runtime Visual C++ lié en statique (pas de VCRUNTIME140.dll à installer), JUCE et Monocypher compris.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(SwellBassCharacter VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

include(FetchContent)
# JUCE : copie locale si elle existe, sinon téléchargée automatiquement.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()
FetchContent_Declare(monocypher GIT_REPOSITORY https://github.com/LoupVaillant/Monocypher.git GIT_TAG 4.0.3 GIT_SHALLOW TRUE SOURCE_SUBDIR none)
FetchContent_MakeAvailable(monocypher)
add_library(monocypher STATIC "${monocypher_SOURCE_DIR}/src/monocypher.c" "${monocypher_SOURCE_DIR}/src/optional/monocypher-ed25519.c")
target_include_directories(monocypher PUBLIC "${monocypher_SOURCE_DIR}/src" "${monocypher_SOURCE_DIR}/src/optional")
set_target_properties(monocypher PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(SwellBass
    COMPANY_NAME "Swell-audio"
    BUNDLE_ID "fr.swell-audio.bass-character"
    PLUGIN_MANUFACTURER_CODE Swel
    PLUGIN_CODE SwBc
    FORMATS AU VST3
    PRODUCT_NAME "Swell Bass Character"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(SwellBass PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Licence/SwellLicence.cpp)
juce_add_binary_data(BassCharAssets SOURCES swell-mark.png)

if(MSVC)
  target_compile_options(SwellBass PRIVATE /utf-8)
endif()

target_compile_definitions(SwellBass PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SwellBass
    PRIVATE monocypher juce::juce_cryptography BassCharAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(SWELL_DEV_UNLOCK "Build de test sans licence (ne jamais distribuer)" OFF)
if(SWELL_DEV_UNLOCK)
  target_compile_definitions(SwellBass PRIVATE SWELL_DEV_UNLOCK=1)
  set_target_properties(SwellBass PROPERTIES JUCE_COPY_PLUGIN_AFTER_BUILD FALSE)
endif()
