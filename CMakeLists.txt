cmake_minimum_required(VERSION 3.22)

project(ACNA_PHRAZ3 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if (MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus /MP /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
endif()

add_subdirectory(external/JUCE)

# ---------------------------------------------------------------------------
# Shared engine. Declared INTERFACE so every final target compiles the same
# sources against the same JUCE modules, which keeps the plugin and the
# standalone app bit-identical in behaviour without duplicate symbol games.
# ---------------------------------------------------------------------------

file(GLOB_RECURSE PHRAZ3_ENGINE_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/engine/*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/engine/*.h)

add_library(phraz3_engine INTERFACE)
target_sources(phraz3_engine INTERFACE ${PHRAZ3_ENGINE_SOURCES})
target_include_directories(phraz3_engine INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/engine)
target_link_libraries(phraz3_engine INTERFACE
    juce::juce_audio_basics
    juce::juce_audio_formats
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events)
target_compile_definitions(phraz3_engine INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

file(GLOB PHRAZ3_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)

juce_add_console_app(PHRAZ3Tests PRODUCT_NAME "PHRAZ3 Tests")

target_sources(PHRAZ3Tests PRIVATE ${PHRAZ3_TEST_SOURCES})
target_link_libraries(PHRAZ3Tests PRIVATE
    phraz3_engine
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

enable_testing()
add_test(NAME phraz3_engine_tests COMMAND PHRAZ3Tests)

# ---------------------------------------------------------------------------
# Standalone app and VST3 plugin share the same UI and engine.
# ---------------------------------------------------------------------------

option(PHRAZ3_BUILD_APPS "Build the standalone application and VST3 plugin" ON)

if (PHRAZ3_BUILD_APPS)

set(PHRAZ3_UI_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/PhrazLookAndFeel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/Meters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/WaveformDisplay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/SliceStrip.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/WaveformSequencer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/LayerConstellation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/KeyboardMap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/MainComponent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/AppState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/SourceView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/SliceView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/PerformView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/LayersView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/DesignView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/FxView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/views/ExportView.cpp)

add_library(phraz3_ui INTERFACE)
target_sources(phraz3_ui INTERFACE ${PHRAZ3_UI_SOURCES})
target_include_directories(phraz3_ui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/ui)
target_link_libraries(phraz3_ui INTERFACE
    phraz3_engine
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_gui_extra)

juce_add_gui_app(PHRAZ3Standalone
    PRODUCT_NAME "ACNA PHRAZ3"
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.phraz3"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "PHRAZ3 records audio from your input device."
    DOCUMENT_EXTENSIONS "phraz3"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

target_sources(PHRAZ3Standalone PRIVATE apps/standalone/Main.cpp)
target_link_libraries(PHRAZ3Standalone PRIVATE
    phraz3_ui
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(PHRAZ3Standalone PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_WRAPPER=0
    JucePlugin_Name="ACNA PHRAZ3")

juce_add_plugin(PHRAZ3
    FORMATS VST3
    PRODUCT_NAME "ACNA PHRAZ3"
    DESCRIPTION "Generative audio phrase workstation"
    PLUGIN_CATEGORY "Instrument"
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.phraz3"
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcP3
    IS_SYNTH FALSE
    IS_MIDI_EFFECT FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Instrument"
    AU_MAIN_TYPE kAudioUnitType_Generator
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

target_sources(PHRAZ3 PRIVATE
    apps/plugin/PluginProcessor.cpp
    apps/plugin/PluginEditor.cpp)

target_link_libraries(PHRAZ3 PRIVATE
    phraz3_ui
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# PHRAZ3 ships as VST3 only, so it must not claim to replace a VST2 version.
target_compile_definitions(PHRAZ3 PRIVATE JUCE_VST3_CAN_REPLACE_VST2=0)

endif()

# ---------------------------------------------------------------------------
# Tiny VST3 host: loads the built plug-in exactly like a DAW would, so the
# plug-in path is exercised for real (and can be screenshotted).
# ---------------------------------------------------------------------------

option(PHRAZ3_BUILD_PLUGIN_HOST "Build the VST3 test host" ON)
option(PHRAZ3_SANITIZE "Build the plug-in and host with AddressSanitizer" OFF)

if (PHRAZ3_BUILD_APPS AND PHRAZ3_BUILD_PLUGIN_HOST)

juce_add_gui_app(PHRAZ3PluginHost
    PRODUCT_NAME "PHRAZ3 Plugin Host"
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.phraz3host")

target_sources(PHRAZ3PluginHost PRIVATE apps/pluginhost/Main.cpp)

target_link_libraries(PHRAZ3PluginHost PRIVATE
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

target_compile_definitions(PHRAZ3PluginHost PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_AU=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

if (PHRAZ3_SANITIZE)
    target_compile_options(PHRAZ3 PRIVATE /fsanitize=address /Zi)
    target_link_options(PHRAZ3 PRIVATE /INCREMENTAL:NO /DEBUG)

    target_compile_options(PHRAZ3PluginHost PRIVATE /fsanitize=address /Zi)
    target_link_options(PHRAZ3PluginHost PRIVATE /INCREMENTAL:NO /DEBUG)

    if (TARGET PHRAZ3_VST3)
        target_compile_options(PHRAZ3_VST3 PRIVATE /fsanitize=address /Zi)
        target_link_options(PHRAZ3_VST3 PRIVATE /INCREMENTAL:NO /DEBUG)
    endif()
endif()

endif()
