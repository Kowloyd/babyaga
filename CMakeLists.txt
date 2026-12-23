# BABYAGA — fiftyONE³ · EMF Polyphonic Synth
# One universal codebase → VST3 (Win/macOS/Linux) · AU (macOS) · Standalone (all)
cmake_minimum_required (VERSION 3.22)

# Universal macOS binary (Apple Silicon + Intel). Must be set before project().
if (APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures" FORCE)
endif()
set (CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project (BABYAGA VERSION 0.2.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if present (./JUCE or -DJUCE_DIR=...), otherwise fetch.
# ---------------------------------------------------------------------------
set (BABYAGA_JUCE_TAG "8.0.15" CACHE STRING "JUCE git tag to fetch when no local copy is found")
if (DEFINED JUCE_DIR)
    add_subdirectory (${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
elseif (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt)
    add_subdirectory (JUCE EXCLUDE_FROM_ALL)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${BABYAGA_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable (JUCE)
endif()

# ---------------------------------------------------------------------------
# Plugin formats per platform
# ---------------------------------------------------------------------------
set (BABYAGA_FORMATS VST3 Standalone)
if (APPLE)
    list (APPEND BABYAGA_FORMATS AU)
endif()

juce_add_plugin (BABYAGA
    PRODUCT_NAME              "BABYAGA fiftyONE3"
    COMPANY_NAME              "fiftyONE3"
    BUNDLE_ID                 "com.fiftyone3.babyaga"
    PLUGIN_MANUFACTURER_CODE  F51x
    PLUGIN_CODE               Bbya
    FORMATS                   ${BABYAGA_FORMATS}
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         TRUE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           Instrument Synth
    AU_MAIN_TYPE              kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE)

juce_generate_juce_header (BABYAGA)

juce_add_binary_data (BabyagaAssets SOURCES
    Resources/Fonts/Montserrat-ExtraBold.ttf
    Resources/Fonts/Montserrat-SemiBold.ttf
    Resources/Fonts/Montserrat-Medium.ttf
    Resources/Fonts/Montserrat-Light.ttf
    Resources/Fonts/Montserrat-Thin.ttf)

target_sources (BABYAGA PRIVATE
    Source/plugin/PluginProcessor.cpp
    Source/plugin/Parameters.cpp
    Source/plugin/PresetManager.cpp
    Source/gui/IndustrialLookAndFeel.cpp
    Source/gui/Widgets.cpp
    Source/gui/Panels.cpp
    Source/gui/FxPanel.cpp
    Source/gui/Windows.cpp
    Source/gui/PluginEditor.cpp)

target_include_directories (BABYAGA PRIVATE Source)

target_compile_definitions (BABYAGA PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries (BABYAGA
    PRIVATE
        BabyagaAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Platform-independent DSP tests (no JUCE): ctest -C Release
# ---------------------------------------------------------------------------
enable_testing()
add_executable (babyaga_dsp_tests tests/dsp_tests.cpp)
target_include_directories (babyaga_dsp_tests PRIVATE Source)
add_test (NAME dsp_core COMMAND babyaga_dsp_tests)
add_executable (babyaga_arp_tests tests/arp_tests.cpp)
target_include_directories (babyaga_arp_tests PRIVATE Source)
add_test (NAME arpeggiators COMMAND babyaga_arp_tests)
add_executable (babyaga_looper_tests tests/looper_tests.cpp)
target_include_directories (babyaga_looper_tests PRIVATE Source)
add_test (NAME matrix_looper COMMAND babyaga_looper_tests)
add_executable (babyaga_zed_tests tests/zed_tests.cpp)
target_include_directories (babyaga_zed_tests PRIVATE Source)
add_test (NAME zed_edit_routing COMMAND babyaga_zed_tests)
add_executable (babyaga_fx_tests tests/fx_tests.cpp)
target_include_directories (babyaga_fx_tests PRIVATE Source)
add_test (NAME master_effects COMMAND babyaga_fx_tests)
add_executable (babyaga_patch_tests tests/patch_tests.cpp)
target_include_directories (babyaga_patch_tests PRIVATE Source)
add_test (NAME patch_mpe_split COMMAND babyaga_patch_tests)
add_executable (babyaga_preset_tests tests/preset_tests.cpp)
target_include_directories (babyaga_preset_tests PRIVATE Source tests)
add_test (NAME factory_presets_lock COMMAND babyaga_preset_tests)
