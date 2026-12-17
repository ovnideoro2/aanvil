cmake_minimum_required(VERSION 3.22)

# Runtime de C++ enlazado estaticamente: el .vst3 no pide instalar nada extra (VC++ Redistributable).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(Anvil VERSION 1.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Anvil
    COMPANY_NAME             "Stephane Schmitz"
    PLUGIN_MANUFACTURER_CODE Schm
    PLUGIN_CODE              SkAV
    FORMATS                  VST3
    PRODUCT_NAME             "Anvil"
    IS_SYNTH                 TRUE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        FALSE
    VST3_CATEGORIES          Instrument Drum
    COPY_PLUGIN_AFTER_BUILD  FALSE)

target_sources(Anvil PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

# las imagenes y el diseno de las paginas van en skins.zip (un solo archivo para subir a GitHub) y dentro del .vst3
set(SKINS_DIR "${CMAKE_BINARY_DIR}/skins")
file(ARCHIVE_EXTRACT INPUT "${CMAKE_CURRENT_SOURCE_DIR}/skins.zip" DESTINATION "${SKINS_DIR}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/skins.zip")
file(GLOB ANVIL_SKINS "${SKINS_DIR}/*.png" "${SKINS_DIR}/TUI.json")
juce_add_binary_data(AnvilSkins SOURCES ${ANVIL_SKINS} Source/panel.jpg)
set_target_properties(AnvilSkins PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_compile_definitions(Anvil PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_options(Anvil PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_link_libraries(Anvil
    PRIVATE
        AnvilSkins
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
