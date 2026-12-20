cmake_minimum_required(VERSION 3.22)
project(OVNI_VOX VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # runtime statique : pas de DLL VC++ a installer
    add_compile_options(/utf-8)
endif()

if (DEFINED JUCE_DIR)
    add_subdirectory (${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(OVNI_VOX
    COMPANY_NAME "OVNI"
    PLUGIN_MANUFACTURER_CODE Ovni
    PLUGIN_CODE OvVx
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 Standalone
    PRODUCT_NAME "OVNI VOX")

juce_add_binary_data(OvniVoxData NAMESPACE OvniVoxData SOURCES Resources/BlackOpsOne-Regular.ttf)
set_target_properties(OvniVoxData PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(OVNI_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Core/TtsEngine.cpp Source/Core/StudioTts.cpp)
target_sources(OVNI_VOX PRIVATE ${OVNI_SOURCES})

target_compile_definitions(OVNI_VOX PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(OVNI_VOX PRIVATE
    OvniVoxData juce::juce_audio_utils juce::juce_dsp ${CMAKE_DL_LIBS}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Outil de capture d'ecran de l'interface (tests, sans fenetre ni audio)
if (OVNI_BUILD_SNAPSHOT)
    juce_add_console_app(ovni_snapshot PRODUCT_NAME "ovni_snapshot")
    target_sources(ovni_snapshot PRIVATE Tools/snapshot.cpp ${OVNI_SOURCES})
    target_compile_definitions(ovni_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_include_directories(ovni_snapshot PRIVATE Source)
    target_link_libraries(ovni_snapshot PRIVATE OvniVoxData ${CMAKE_DL_LIBS} juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(ovni_audiotest PRODUCT_NAME "ovni_audiotest")
    target_sources(ovni_audiotest PRIVATE Tools/audiotest.cpp ${OVNI_SOURCES})
    target_compile_definitions(ovni_audiotest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_include_directories(ovni_audiotest PRIVATE Source)
    target_link_libraries(ovni_audiotest PRIVATE OvniVoxData ${CMAKE_DL_LIBS} juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
