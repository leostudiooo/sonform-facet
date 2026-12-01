cmake_minimum_required(VERSION 3.22)
project(Facet VERSION 0.4.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)

add_library(FacetDSP INTERFACE)
target_include_directories(FacetDSP INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

enable_testing()
add_executable(FacetDSPChecks Checks.cpp)
target_link_libraries(FacetDSPChecks PRIVATE FacetDSP)
add_test(NAME facet_dsp COMMAND FacetDSPChecks)

option(FACET_PLUGIN "Build the instrument plug-in formats" ON)
if(FACET_PLUGIN)
    add_subdirectory("JUCE-9.0.2" juce EXCLUDE_FROM_ALL)
    set(FACET_FORMATS VST3 Standalone)
    if(APPLE)
        # Audio Unit (AUv2) is only available on macOS.
        list(APPEND FACET_FORMATS AU)
    endif()
    juce_add_plugin(Facet COMPANY_NAME "WTdusk"
        BUNDLE_ID com.sonform.facet PLUGIN_MANUFACTURER_CODE Hpmd PLUGIN_CODE Tfac
        PRODUCT_NAME "SONFORM Facet" PLUGIN_NAME "SONFORM: Facet" FORMATS ${FACET_FORMATS}
        IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE COPY_PLUGIN_AFTER_BUILD FALSE
        AU_SANDBOX_SAFE TRUE)
    target_sources(Facet PRIVATE Plugin.cpp FacetEditor.h FretboardState.h FacetMpe.h FacetKeyswitchMap.h)
    # Keep the existing standalone device and instrument settings file.
    target_compile_definitions(Facet_Standalone PRIVATE JUCE_STANDALONE_SETTINGS_NAME="SONFORM Telecaster FACGCE")
    target_compile_definitions(Facet PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(Facet PRIVATE FacetDSP juce::juce_audio_utils juce::juce_recommended_config_flags)

    juce_add_console_app(FacetEditorChecks PRODUCT_NAME "Facet Editor Checks")
    target_sources(FacetEditorChecks PRIVATE EditorChecks.cpp)
    target_link_libraries(FacetEditorChecks PRIVATE Facet juce::juce_audio_utils)
    add_test(NAME facet_editor COMMAND FacetEditorChecks)
endif()
