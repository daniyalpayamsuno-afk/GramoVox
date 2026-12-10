cmake_minimum_required(VERSION 3.24)
if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS release")
endif()
project(GramoVox VERSION 1.0.0 LANGUAGES C CXX)

option(GRAMOVOX_DSP_ONLY "Build only the standalone DSP verifier" OFF)
option(GRAMOVOX_PREVIEW_APP "Build the native JUCE preview/snapshot application" OFF)
set(GRAMOVOX_JUCE_DIR "" CACHE PATH "Optional local JUCE source checkout")

add_executable(gramovox-dsp-check Tools/DspCheck.cpp)
target_compile_features(gramovox-dsp-check PRIVATE cxx_std_17)
enable_testing()
add_test(NAME gramo-dsp-smoke COMMAND gramovox-dsp-check)
if(GRAMOVOX_DSP_ONLY)
    return()
endif()

if(GRAMOVOX_JUCE_DIR)
    add_subdirectory("${GRAMOVOX_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        URL https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.12
        URL_HASH SHA256=91ceb4b54f9cc763884f6285fcfee4372fbe72d33061a339255cee2957e34ad8
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(gramo_formats VST3)
if(APPLE)
    set(gramo_formats AU)
endif()
juce_add_plugin(GramoVox
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "D.A PRODUCTION"
    BUNDLE_ID "com.daproduction.gramovox"
    PLUGIN_MANUFACTURER_CODE DaPr
    PLUGIN_CODE GmVx
    PRODUCT_NAME "GramoVox"
    DESCRIPTION "Vintage vocal character and historical recording processor"
    FORMATS ${gramo_formats}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Filter Distortion)

file(GLOB gramovox_art CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Runtime/*.png")
juce_add_binary_data(GramoVoxArt SOURCES ${gramovox_art} Assets/Fonts/source-sans-3-bold.ttf)

target_sources(GramoVox PRIVATE Sources/PluginProcessor.cpp Sources/PluginEditor.cpp)
target_compile_features(GramoVox PRIVATE cxx_std_17)
target_compile_definitions(GramoVox PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(GramoVox PRIVATE
    GramoVoxArt juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(GRAMOVOX_PREVIEW_APP)
    juce_add_gui_app(GramoVoxPreview PRODUCT_NAME "GramoVox Preview")
    target_sources(GramoVoxPreview PRIVATE Tools/NativePreview.cpp Sources/PluginProcessor.cpp Sources/PluginEditor.cpp)
    target_compile_features(GramoVoxPreview PRIVATE cxx_std_17)
    target_compile_definitions(GramoVoxPreview PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(GramoVoxPreview PRIVATE
        GramoVoxArt juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
