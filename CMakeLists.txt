cmake_minimum_required(VERSION 3.22)
# La versión la pone GitHub Actions (1.0.<número de compilación>); en local, 1.0.0.
set(RHYTHMAI_VERSION "2.0.0" CACHE STRING "Versión del plugin")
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

# Con Ninja (la CI usa Ninja + sccache), /MP sobra (Ninja ya compila en paralelo) y sccache
# no puede guardar en caché lo que se compila con /MP: se quita de los ajustes de JUCE.
if(MSVC AND CMAKE_GENERATOR MATCHES "Ninja")
    get_target_property(_juceOpts juce_recommended_config_flags INTERFACE_COMPILE_OPTIONS)
    if(_juceOpts)
        string(REPLACE "/MP" "" _juceOpts "${_juceOpts}")
        set_target_properties(juce_recommended_config_flags PROPERTIES INTERFACE_COMPILE_OPTIONS "${_juceOpts}")
    endif()
endif()

# ONNX Runtime (Microsoft, licencia MIT) para Basic Pitch: solo se usan sus cabeceras al compilar;
# la biblioteca se copia junto al plugin y se carga al convertir audio a MIDI.
set(ORT_VERSION 1.22.0)
if(WIN32)
    set(ORT_PACKAGE onnxruntime-win-x64-${ORT_VERSION}.zip)
elseif(APPLE)
    set(ORT_PACKAGE onnxruntime-osx-universal2-${ORT_VERSION}.tgz)
else()
    set(ORT_PACKAGE onnxruntime-linux-x64-${ORT_VERSION}.tgz)
endif()
include(FetchContent)
FetchContent_Declare(onnxruntime
    URL https://github.com/microsoft/onnxruntime/releases/download/v${ORT_VERSION}/${ORT_PACKAGE}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(onnxruntime)
set(ORT_INCLUDE ${onnxruntime_SOURCE_DIR}/include)
if(WIN32)
    set(ORT_LIBRARY ${onnxruntime_SOURCE_DIR}/lib/onnxruntime.dll)
    set(ORT_TARGET_NAME RhythmAI-onnxruntime.dll)
elseif(APPLE)
    set(ORT_LIBRARY ${onnxruntime_SOURCE_DIR}/lib/libonnxruntime.dylib)
    set(ORT_TARGET_NAME libonnxruntime.dylib)
else()
    set(ORT_LIBRARY ${onnxruntime_SOURCE_DIR}/lib/libonnxruntime.so)
    set(ORT_TARGET_NAME libonnxruntime.so)
endif()

# Modelo de Basic Pitch (Spotify, Apache 2.0) y archivos de estilo (un JSON por género, #22) dentro del plugin.
file(GLOB RHYTHMAI_ESTILOS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/estilos/*.json)
juce_add_binary_data(RhythmAIData SOURCES Resources/basic_pitch_nmp.onnx Resources/mcp/herramientas.json ${RHYTHMAI_ESTILOS})
if(UNIX)
    set_target_properties(RhythmAIData PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

juce_add_plugin(RhythmAI
    COMPANY_NAME "PabloAudio"
    PLUGIN_MANUFACTURER_CODE Pblo
    PLUGIN_CODE Rhai
    # Nombre en FL = "Rhythm AI" (el de la 1) para que los proyectos viejos lo encuentren;
    # dentro del plugin se ve "Rhythm AI 2" (rai::kAppName). Pablo, 12 dic 2026 (ADR 0009).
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
    Source/Arrange.cpp
    Source/Tweaks.cpp
    Source/Rhythm.cpp
    Source/Melody.cpp
    Source/Mood.cpp
    Source/Style.cpp
    Source/Engine.cpp
    Source/Compose.cpp
    Source/ScreenFit.cpp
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
    Source/FlLink.cpp
    Source/FlProject.cpp
    Source/FlSend.cpp
    Source/FlSender.cpp
    Source/FlKeys.cpp
    Source/WinMidi.cpp
    Source/ClaudeBridge.cpp
    Source/AudioToMidi.cpp
    Source/AudioDecodeWin.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

# El código fuente está en UTF-8 (textos en español).
if(MSVC)
    target_compile_options(RhythmAI PRIVATE /utf-8)
endif()

# FL Link (#28): winmm para los puertos y RAIPuenteMidi.exe (fase0/Puente) cuando JUCE no puede
# abrirlos porque FL ya los tiene. La CI lo copia dentro del .vst3 (Contents/x86_64-win).
if(WIN32)
    target_link_libraries(RhythmAI PRIVATE winmm user32)
    add_executable(RAIPuenteMidi WIN32 fase0/Puente/PuenteMidi.cpp)
    target_link_libraries(RAIPuenteMidi PRIVATE ws2_32 winmm)
    if(MSVC)
        target_compile_options(RAIPuenteMidi PRIVATE /utf-8 /W3)
    endif()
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

target_include_directories(RhythmAI PRIVATE ${ORT_INCLUDE})

target_link_libraries(RhythmAI
    PRIVATE RhythmAIData ${CMAKE_DL_LIBS} juce::juce_audio_utils juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Optimización al enlazar (LTO): binario algo más pequeño y rápido, pero en Windows tarda
# unos 7 minutos (VST3 + Standalone). La CI la activa solo en main (versiones publicadas).
option(RHYTHMAI_LTO "Optimizar al enlazar (LTO)" ON)
if(RHYTHMAI_LTO)
    target_link_libraries(RhythmAI PUBLIC juce::juce_recommended_lto_flags)
endif()

# ONNX Runtime junto al binario del VST3 (dentro de la carpeta .vst3) y del Standalone.
foreach(format VST3 Standalone)
    if(TARGET RhythmAI_${format})
        add_custom_command(TARGET RhythmAI_${format} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIBRARY}" "$<TARGET_FILE_DIR:RhythmAI_${format}>/${ORT_TARGET_NAME}")
    endif()
endforeach()

# Pruebas sin interfaz (generadores, teoría, parser de la IA). Opcional.
option(RHYTHMAI_BUILD_TESTS "Compilar las pruebas" OFF)
if(RHYTHMAI_BUILD_TESTS)
    juce_add_console_app(RhythmAITests PRODUCT_NAME "RhythmAITests")
    target_sources(RhythmAITests PRIVATE tests/TestMain.cpp tests/Golden.cpp Source/Song.cpp Source/Theory.cpp Source/Generator.cpp Source/Arrange.cpp Source/Tweaks.cpp Source/Rhythm.cpp Source/Melody.cpp Source/Mood.cpp Source/Style.cpp Source/Engine.cpp Source/Compose.cpp Source/FlSend.cpp Source/Description.cpp Source/McpFormat.cpp Source/McpServer.cpp Source/FlpReader.cpp Source/SamplePlayer.cpp Source/OllamaGenerator.cpp Source/AudioToMidi.cpp Source/AudioDecodeWin.cpp)
    target_include_directories(RhythmAITests PRIVATE ${ORT_INCLUDE})
    target_compile_definitions(RhythmAITests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=1 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    if(MSVC)
        target_compile_options(RhythmAITests PRIVATE /utf-8)
    endif()
    target_link_libraries(RhythmAITests PRIVATE RhythmAIData ${CMAKE_DL_LIBS} juce::juce_audio_basics juce::juce_audio_formats juce::juce_events juce::juce_recommended_config_flags)
    if(UNIX AND NOT APPLE)
        target_link_libraries(RhythmAITests PRIVATE CURL::libcurl)
    endif()

    # Host simulado (A5): carga el procesador entero sin interfaz, genera, comprueba la salida MIDI
    # y que guardar -> cargar -> guardar da el mismo estado.
    add_executable(RhythmAIHostQA tests/HostQA.cpp)
    target_link_libraries(RhythmAIHostQA PRIVATE RhythmAI)
    target_include_directories(RhythmAIHostQA PRIVATE $<TARGET_PROPERTY:RhythmAI,INCLUDE_DIRECTORIES>)
    target_compile_definitions(RhythmAIHostQA PRIVATE $<TARGET_PROPERTY:RhythmAI,COMPILE_DEFINITIONS>)
    if(MSVC)
        target_compile_options(RhythmAIHostQA PRIVATE /utf-8)
    endif()
endif()
