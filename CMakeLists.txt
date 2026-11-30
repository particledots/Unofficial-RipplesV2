cmake_minimum_required(VERSION 3.22)
project(UnofficialRipples2Plugin VERSION 0.1.0)   # raise this with every build that changes the plug-in's inputs/outputs, so Logic re-reads it

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  # The GitHub workflow passes -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" for a universal build.
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.6
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

# The panel's fonts (built into the plugin so it looks and measures the same on every Mac and in the check).
juce_add_binary_data(Ripples2Fonts
  HEADER_NAME AnmFontData.h
  NAMESPACE   AnmFontData
  SOURCES
    fonts/SpaceGrotesk-Regular.ttf
    fonts/SpaceGrotesk-Medium.ttf
    fonts/Marcellus-Regular.ttf)

# The plug-in's name is "Kawanami V2" (it was "Unofficial Ripples V2"). Its identity (type, subtype URv2, manufacturer
# Ptdt) is unchanged, so saved projects find it. The CMake target names keep the old name on purpose.
juce_add_plugin(UnofficialRipples2
  COMPANY_NAME "particledots"
  PLUGIN_MANUFACTURER_CODE Ptdt
  PLUGIN_CODE URv2
  FORMATS ${FORMATS}
  PRODUCT_NAME "Kawanami V2"
  PLUGIN_NAME "Kawanami V2"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(UnofficialRipples2 PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_include_directories(UnofficialRipples2 PRIVATE src)
target_compile_definitions(UnofficialRipples2 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(UnofficialRipples2 PRIVATE
  Ripples2Fonts
  juce::juce_audio_utils
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags)

# --- Test of the filter model (no JUCE):  cmake --build build --target ripples2_test && build/ripples2_test ---
add_executable(ripples2_test EXCLUDE_FROM_ALL tests/ripples2_test.cpp)
target_include_directories(ripples2_test PRIVATE src)

# --- Speed check (no JUCE) ---
add_executable(ripples2_bench EXCLUDE_FROM_ALL tools/bench.cpp)
target_include_directories(ripples2_bench PRIVATE src)

# --- Picture of the panel (used by the build) ---
juce_add_console_app(ripples2_snapshot PRODUCT_NAME "ripples2_snapshot")
set_target_properties(ripples2_snapshot PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(ripples2_snapshot PRIVATE tools/snapshot.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_include_directories(ripples2_snapshot PRIVATE src)
target_compile_definitions(ripples2_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0)
target_link_libraries(ripples2_snapshot PRIVATE Ripples2Fonts juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# --- Whole-plug-in check (sidechain, FM sources, ping, outputs) ---
juce_add_console_app(ripples2_proc_test PRODUCT_NAME "ripples2_proc_test")
set_target_properties(ripples2_proc_test PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(ripples2_proc_test PRIVATE tools/proc_test.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_include_directories(ripples2_proc_test PRIVATE src)
target_compile_definitions(ripples2_proc_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0)
target_link_libraries(ripples2_proc_test PRIVATE Ripples2Fonts juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# --- Ripples2Check: the plug-in layer and the panel without a host (control list, saved projects, panel fit, title
# pixels, drawing cost, pictures of the panel). Runs on Linux too:  cmake --build build --target Ripples2Check ---
juce_add_console_app(Ripples2Check PRODUCT_NAME "Ripples2Check")
set_target_properties(Ripples2Check PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(Ripples2Check PRIVATE check/Check.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_include_directories(Ripples2Check PRIVATE src)
target_compile_definitions(Ripples2Check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
  RIPPLES2_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/check/golden")
target_link_libraries(Ripples2Check PRIVATE Ripples2Fonts juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
