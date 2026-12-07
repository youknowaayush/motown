cmake_minimum_required(VERSION 3.22)
project(MoTown VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(MOTOWN_WEBVIEW "Use the 3D web view editor" ON)
option(MOTOWN_UNIVERSAL "macOS: build arm64 and x86_64" OFF)
if(APPLE)
  if(MOTOWN_UNIVERSAL)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  else()
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)
  endif()
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
  set(MOTOWN_FORMATS AU VST3)
elseif(WIN32)
  set(MOTOWN_FORMATS VST3)
else()
  set(MOTOWN_FORMATS VST3)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(MOTOWN_WEBVIEW)
  juce_add_binary_data(MoTownUI SOURCES Resources/ui.html Resources/three.min.js)
endif()

set(MOTOWN_WV "")
if(MOTOWN_WEBVIEW)
  set(MOTOWN_WV NEEDS_WEB_BROWSER TRUE)
  if(WIN32)
    list(APPEND MOTOWN_WV NEEDS_WEBVIEW2 TRUE)
  endif()
endif()

juce_add_plugin(MoTown
  COMPANY_NAME "Mo-Town Audio"
  BUNDLE_ID com.motownaudio.motown
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD TRUE
  PLUGIN_MANUFACTURER_CODE Mnas
  PLUGIN_CODE Mtwn
  FORMATS ${MOTOWN_FORMATS}
  PRODUCT_NAME "The Mo-Town"
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  VST3_CATEGORIES Instrument Synth
  ${MOTOWN_WV})
juce_generate_juce_header(MoTown)
target_sources(MoTown PRIVATE Source/Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
if(MOTOWN_WEBVIEW)
  target_compile_definitions(MoTown PUBLIC MOTOWN_WEBVIEW=1 JUCE_WEB_BROWSER=1)
  if(WIN32)
    target_compile_definitions(MoTown PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
  endif()
  target_link_libraries(MoTown PRIVATE MoTownUI)
else()
  target_compile_definitions(MoTown PUBLIC MOTOWN_WEBVIEW=0 JUCE_WEB_BROWSER=0)
endif()
target_compile_definitions(MoTown PUBLIC JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MoTown PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

# offline engine test (Linux CI and local): cmake -DMOTOWN_TESTS=ON
option(MOTOWN_TESTS "Build the offline engine test" OFF)
if(MOTOWN_TESTS)
  juce_add_console_app(MoTownTest PRODUCT_NAME MoTownTest)
  target_sources(MoTownTest PRIVATE Tests/RenderTest.cpp Source/Engine.cpp)
  target_compile_definitions(MoTownTest PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
  target_link_libraries(MoTownTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)
endif()
