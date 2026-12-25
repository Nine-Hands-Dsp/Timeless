cmake_minimum_required(VERSION 3.22)

# macOS : binaire universel (Apple Silicon + Intel), macOS 10.13 minimum (avant project())
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

project(Timeless VERSION 1.1.0)

# JUCE 8.0.15 : dossier JUCE/ local, ou -DJUCE_DIR=..., sinon archive zip telechargee (sans git)
set(JUCE_DIR "" CACHE PATH "Dossier JUCE local (facultatif)")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
  add_subdirectory("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(TimelessAssets SOURCES
  logo/NineHandsLogoWhite.svg
  fonts/Poppins-Regular.ttf fonts/Poppins-Medium.ttf fonts/Poppins-Bold.ttf fonts/IBMPlexMono-SemiBold.ttf)

juce_add_plugin(Timeless
  VERSION ${PROJECT_VERSION}
  COMPANY_NAME "Nine Hands DSP"
  PLUGIN_MANUFACTURER_CODE Wiga
  PLUGIN_CODE WgTl
  FORMATS VST3
  VST3_CATEGORIES Fx Delay
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  PRODUCT_NAME "Timeless"
  BUNDLE_ID "com.ninehandsdsp.timeless"
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Timeless PRIVATE PluginProcessor.cpp PluginEditor.cpp)

# verrou de taille de la fenetre du DAW (jamais sous 60 %, jamais au-dela de 150 %)
if(APPLE)
  target_sources(Timeless PRIVATE WindowMinSize.mm)
  target_link_libraries(Timeless PRIVATE "-framework Cocoa")
else()
  target_sources(Timeless PRIVATE WindowMinSize.cpp)
endif()
if(WIN32)
  target_link_libraries(Timeless PRIVATE comctl32 user32)
endif()

target_compile_definitions(Timeless PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Timeless
  PRIVATE
    TimelessAssets
    juce::juce_audio_utils
    juce::juce_dsp
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
