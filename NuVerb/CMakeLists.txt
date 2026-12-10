cmake_minimum_required(VERSION 3.22)
project(NuVerb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE location (same pattern as NuMic): beside the project, else the shared
# dev-tree checkout. Override: -DJUCE_DIR=...
set(_NUVERB_DEFAULT_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE")
if(NOT EXISTS "${_NUVERB_DEFAULT_JUCE}/CMakeLists.txt")
    set(_NUVERB_DEFAULT_JUCE "/home/hatch/workspace/pro-tools-plugin-src/JUCE")
endif()
set(JUCE_DIR "${_NUVERB_DEFAULT_JUCE}" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(NUVERB_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NUVERB_FORMATS AU)
endif()

set(NUVERB_VST3_MANIFEST_ARG "")
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    set(NUVERB_VST3_MANIFEST_ARG VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NuVerb
    ${NUVERB_VST3_MANIFEST_ARG}
    VERSION 1.0.0
    COMPANY_NAME "NuWorld Inc"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE NuWo
    PLUGIN_CODE NuVb
    FORMATS ${NUVERB_FORMATS}
    PRODUCT_NAME "NuVerb"
    DESCRIPTION "Studio echo-chamber and plate reverb with fitted speakers and carried microphones"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx;Reverb")

juce_generate_juce_header(NuVerb)

# Approved Dec 9 face art (polished 3D faces, Sonny-approved) embedded into
# the plugin. The editor seats each mode's stage art (room / plate) from
# these renders; see Source/PluginEditor.cpp.
juce_add_binary_data(NuVerbAssets SOURCES
    Assets/face_small_room.png
    Assets/face_echo_room_live.png
    Assets/face_echo_room_bypassed.png
    Assets/face_pure_plate.png
    Assets/face_hall.png
    Assets/face_church.png
    Assets/face_concert_hall.png)

target_sources(NuVerb PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NuVerb PRIVATE Source)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(NuVerb PRIVATE -include cstring)
endif()

target_compile_definitions(NuVerb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NuVerb PRIVATE
    NuVerbAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Duke's bench harness.
juce_add_console_app(NuVerbTest PRODUCT_NAME "NuVerbTest")
juce_generate_juce_header(NuVerbTest)
target_sources(NuVerbTest PRIVATE Tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuVerbTest PRIVATE Source)
target_compile_definitions(NuVerbTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuVerbTest PRIVATE
    NuVerbAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Editor snapshot tool for Nia's face check.
juce_add_console_app(NuVerbShot PRODUCT_NAME "NuVerbShot")
juce_generate_juce_header(NuVerbShot)
target_sources(NuVerbShot PRIVATE Tests/EditorShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuVerbShot PRIVATE Source)
target_compile_definitions(NuVerbShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuVerbShot PRIVATE
    NuVerbAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# Offline WAV renderer for A/B prep on the test vocal.
juce_add_console_app(NuVerbRender PRODUCT_NAME "NuVerbRender")
juce_generate_juce_header(NuVerbRender)
target_sources(NuVerbRender PRIVATE Tests/RenderMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuVerbRender PRIVATE Source)
target_compile_definitions(NuVerbRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuVerbRender PRIVATE
    NuVerbAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)
