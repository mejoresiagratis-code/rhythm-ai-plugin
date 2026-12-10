# Plugin de prueba de la fase 0 ("RAI Fase 0"): no es Rhythm AI. Sirve para hacer en FL las
# pruebas P-01 a P-08 con el bridge v2 (ver GUIA.md). Se compila aparte del plugin.
cmake_minimum_required(VERSION 3.22)
set(RAI_FASE0_VERSION "0.1.0" CACHE STRING "Versión del plugin de prueba")
project(RAIFase0 VERSION ${RAI_FASE0_VERSION})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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

# Dos versiones con el mismo código: instrumento (Channel Rack) y efecto (slot del mixer, P-08).
foreach(kind Instrumento Efecto)
    if(kind STREQUAL "Instrumento")
        set(target RAIFase0)
        set(name "RAI Fase 0")
        set(code Raf0)
        set(synth TRUE)
        set(cats Instrument)
    else()
        set(target RAIFase0Oido)
        set(name "RAI Fase 0 Oido")
        set(code Raf1)
        set(synth FALSE)
        set(cats Fx Analyzer)
    endif()

    juce_add_plugin(${target}
        COMPANY_NAME "PabloAudio"
        PLUGIN_MANUFACTURER_CODE Pblo
        PLUGIN_CODE ${code}
        PRODUCT_NAME "${name}"
        FORMATS VST3
        IS_SYNTH ${synth}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES ${cats})

    target_sources(${target} PRIVATE
        Source/FlLink.cpp
        Source/Pyscripts.cpp
        Source/WinKeys.cpp
        Source/WinMidi.cpp
        Source/PocProcessor.cpp
        Source/PocEditor.cpp)

    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        RAI_ES_EFECTO=$<IF:$<STREQUAL:${kind},Efecto>,1,0>)

    target_link_libraries(${target}
        PRIVATE juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endforeach()

# Programa auxiliar fuera de FL que abre los puertos de loopMIDI (ver Puente/PuenteMidi.cpp).
# Va junto al .vst3 de cada plugin (Contents/x86_64-win/RAIPuenteMidi.exe). Solo Windows.
if(WIN32)
    add_executable(RAIPuenteMidi WIN32 Puente/PuenteMidi.cpp)
    target_link_libraries(RAIPuenteMidi PRIVATE ws2_32 winmm)
    if(MSVC)
        target_compile_options(RAIPuenteMidi PRIVATE /utf-8 /W3)
    endif()
endif()

# Prueba del protocolo v2 en C++ contra el bridge en Python (tests/protocolo.py). Opcional.
option(RAI_FASE0_TESTS "Compilar la prueba del protocolo" OFF)
if(RAI_FASE0_TESTS)
    juce_add_console_app(RAIFase0Protocolo PRODUCT_NAME "RAIFase0Protocolo")
    target_sources(RAIFase0Protocolo PRIVATE tests/Protocolo.cpp Source/FlLink.cpp Source/Pyscripts.cpp Source/WinMidi.cpp)
    target_compile_definitions(RAIFase0Protocolo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    if(MSVC)
        target_compile_options(RAIFase0Protocolo PRIVATE /utf-8)
    endif()
    target_link_libraries(RAIFase0Protocolo PRIVATE juce::juce_audio_devices juce::juce_recommended_config_flags)
endif()
