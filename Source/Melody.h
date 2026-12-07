#pragma once
#include "Generator.h"

// ============================================================================
// Tu melodía: cargar un MIDI propio (archivo o grabado desde FL), analizarlo
// y crear variaciones: humanizada, corregida, con segunda voz, con pad de
// acordes, repetida con final, troceada y build + drop.
// Todo en la rejilla fina (96 pasos por compás).
// ============================================================================

namespace Melody
{
    constexpr int kMaxBars = 32;

    struct Source
    {
        std::vector<Note> notes;   // rejilla fina, desde el compás 1
        int bars = 0;
        double bpm = 0.0;          // 0 = desconocido
        juce::String name;
        bool empty() const { return notes.empty(); }
        juce::var toVar() const;
        static Source fromVar (const juce::var&);
    };

    bool loadMidiFile (const juce::File&, Source&, juce::String& error);

    // Notas grabadas: (inicio y fin en negras, nota, velocity).
    struct RecordedNote { double start, end; int pitch, velocity; };
    Source fromRecording (const std::vector<RecordedNote>&, double bpm);

    struct Correction { int step, from, to; };

    struct Analysis
    {
        Theory::Key key;
        Theory::Progression chords;          // un acorde por compás, en semicorcheas
        std::vector<Correction> corrections; // notas que chocan con el acorde o la tonalidad
        juce::String summary() const;
    };

    Analysis analyse (const Source&);
    Analysis analyse (const Source&, const Theory::Key& forcedKey);

    struct Options
    {
        Instrument as = Instrument::Lead;    // qué es tu melodía (pista donde va)
        int buildBars = 8;                   // 8 o 16
        bool useDetectedKey = true;
    };

    // Variaciones listas para la lista del plugin. La primera es el original.
    std::vector<Variation> variations (const Source&, const Analysis&, const Options&, juce::Random&);

    juce::String noteName (int pitch);
}
