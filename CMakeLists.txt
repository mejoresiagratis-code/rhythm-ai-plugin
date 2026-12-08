cmake_minimum_required(VERSION 3.22)
# La versión la pone GitHub Actions (1.0.<número de compilación>); en local, 1.0.0.
set(RHYTHMAI_VERSION "1.0.0" CACHE STRING "Versión del plugin")
project(RhythmAI VERSION ${RHYTHMAI_VERSION})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Usa una copia local de JUCE si se pasa -DJUCE_DIR=..., si no la descarga.
set(JUCE_DIR "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(RhythmAI
    COMPANY_NAME "PabloAudio"
    PLUGIN_MANUFACTURER_CODE Pblo
    PLUGIN_CODE Rhai
    PRODUCT_NAME "Rhythm AI"
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator)

target_sources(RhythmAI PRIVATE
    Source/Song.cpp
    Source/Theory.cpp
    Source/Generator.cpp
    Source/Tweaks.cpp
    Source/Rhythm.cpp
    Source/Melody.cpp
    Source/Mood.cpp
    Source/Description.cpp
    Source/McpFormat.cpp
    Source/McpServer.cpp
    Source/SamplePlayer.cpp
    Source/OllamaGenerator.cpp
    Source/DrumSynth.cpp
    Source/ToneSynth.cpp
    Source/HostedPlugins.cpp
    Source/ProcessorMcp.cpp
    Source/FlpReader.cpp
    Source/ClaudeBridge.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

# El código fuente está en UTF-8 (textos en español).
if(MSVC)
    target_compile_options(RhythmAI PRIVATE /utf-8)
endif()

# En Linux, JUCE usa libcurl para HTTP; en Windows usa WinINet (incluido en el sistema).
if(UNIX AND NOT APPLE)
    find_package(CURL REQUIRED)
    target_link_libraries(RhythmAI PRIVATE CURL::libcurl)
endif()

target_compile_definitions(RhythmAI PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_PLUGINHOST_VST3=1)

target_link_libraries(RhythmAI
    PRIVATE juce::juce_audio_utils juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Pruebas sin interfaz (generadores, teoría, parser de la IA). Opcional.
option(RHYTHMAI_BUILD_TESTS "Compilar las pruebas" OFF)
if(RHYTHMAI_BUILD_TESTS)
    juce_add_console_app(RhythmAITests PRODUCT_NAME "RhythmAITests")
    target_sources(RhythmAITests PRIVATE tests/TestMain.cpp Source/Song.cpp Source/Theory.cpp Source/Generator.cpp Source/Tweaks.cpp Source/Rhythm.cpp Source/Melody.cpp Source/Mood.cpp Source/Description.cpp Source/McpFormat.cpp Source/McpServer.cpp Source/FlpReader.cpp Source/SamplePlayer.cpp Source/OllamaGenerator.cpp)
    target_compile_definitions(RhythmAITests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    if(MSVC)
        target_compile_options(RhythmAITests PRIVATE /utf-8)
    endif()
    target_link_libraries(RhythmAITests PRIVATE juce::juce_audio_basics juce::juce_audio_formats juce::juce_events juce::juce_recommended_config_flags)
    if(UNIX AND NOT APPLE)
        target_link_libraries(RhythmAITests PRIVATE CURL::libcurl)
    endif()
endif()
