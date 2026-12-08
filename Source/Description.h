#pragma once
#include "Generator.h"

// ============================================================================
// Descripción con palabras clave: funciona siempre, sin IA.
//
// Lee el texto ("oscuro, bajo rodante, lead en galope a 150 bpm en Fa menor")
// y lo convierte en cambios concretos ("Emoción: Oscuro", "Bajo: rodante",
// "Lead: galope", "Tempo: 150", "Tonalidad: Fa menor"). La interfaz los enseña
// como etiquetas que se pueden quitar.
//
// - Tempo, tonalidad, compases y pistas que se encienden o apagan se pasan a los
//   ajustes visibles al pulsar Generar (applyGlobals).
// - El resto (opciones de pistas, emoción, densidad, swing) se aplica sobre la
//   copia que se usa al generar y solo donde la opción sigue en "Según género":
//   lo que eliges a mano manda (applyToCopy).
// ============================================================================

namespace Description
{
    enum class Kind { Mood, Tempo, Key, Scale, Bars, TrackOn, TrackOff, Density, Octave, Swing, Energy,
                      OptionA, OptionB, Rhythm, Extra, Part };

    struct Target { int instrument; int piece; };   // piece >= 0 = pieza de percusión (instrument = 0)

    struct Intent
    {
        Kind kind = Kind::Mood;
        juce::String key;          // clave única (para quitarla): "bajo:mov", "tempo", "emocion"
        juce::String label;        // "Bajo: rodante"
        juce::String words;        // palabras del texto que lo activaron
        std::vector<Target> targets;
        int field = 0;             // opción (Rhythm/Extra)
        int value = 0;             // valor de la opción (con "Según género" = 0 delante) o raíz / escala
        double number = 0.0;       // tempo, compases, desplazamiento de densidad...
        juce::String text;         // nombre de la emoción
        bool global() const { return kind == Kind::Tempo || kind == Kind::Key || kind == Kind::Scale || kind == Kind::Bars
                                     || kind == Kind::TrackOn || kind == Kind::TrackOff || kind == Kind::Part; }
    };

    std::vector<Intent> parse (const juce::String& text);
    // Lo entendido, sin lo que el usuario quitó.
    std::vector<Intent> active (const SongSettings&);

    // Cambia tempo, tonalidad, compases y pistas en los ajustes. Devuelve lo que cambió ("Tempo 150", ...).
    juce::StringArray applyGlobals (SongSettings&);
    // Opciones de pistas, emoción, energía, densidad y swing sobre la copia que se genera.
    void applyToCopy (SongSettings&);

    // ¿Se aplica de verdad? (false si la opción ya está elegida a mano, p. ej.).
    bool isEffective (const Intent&, const SongSettings&);

    // Texto corto para la barra de estado: "Entendido: Oscuro, bajo rodante, 150 BPM".
    juce::String summary (const SongSettings&);
    juce::StringArray examples();
    // Palabras que entiende, para autocompletar.
    juce::StringArray vocabulary();
    // Minúsculas y sin tildes (para comparar).
    juce::String plain (const juce::String&);
    // Sugerencias para la palabra a medio escribir (al final del texto); máx. "count".
    juce::StringArray suggestions (const juce::String& text, int count);
    // Palabras clave agrupadas para el menú de ideas: (grupo, palabras).
    std::vector<std::pair<juce::String, juce::StringArray>> vocabularyGroups();
}
