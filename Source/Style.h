#pragma once
#include "Mood.h"

// ============================================================================
// Estilo como datos (Fase 1, #22).
//
// Cada género es un archivo JSON en Resources/estilos/ (embebido en el plugin):
// perfil, batería por pieza (probabilidad y velocity de cada paso), lo que hace
// "Según género" en las opciones de "Más", emociones del género y valores de
// "Variar estilo". Las 20 emociones están en emociones.json y el orden de la
// lista y los alias del texto libre en indice.json.
//
// Los archivos salieron de las tablas de la versión 1 y suenan igual (golden files).
// ============================================================================

namespace Style
{
    struct Lane { juce::String piece; std::array<float, 16> prob {}; int vel = 100; };
    struct Drums { float swing = 0.0f; std::vector<Lane> lanes; };

    // "Según género" de una opción: pista = id de pieza o de instrumento, "kit", "melodicas" o "*".
    struct Rule { juce::String track; int option = 0; int value = 1; };

    // Valores que encajan en el género para "Variar estilo".
    struct Variety { std::vector<int> bass, lead, chords, pluck, synth; juce::StringArray groupings; };

    struct Genre
    {
        juce::String file;
        GenreProfile profile;
        bool hasDrums = false;
        Drums drums;
        std::vector<Rule> rhythm, extras;
        juce::StringArray moods;         // emociones del género; vacío = todas
        Variety variety;
        std::vector<std::vector<int>> minorProgs, majorProgs;   // progresiones del género (grados, 0 = i); vacío = las genéricas
        juce::var reserved;              // campos para la Fase 2 (progresiones, registro, forma)
    };

    const std::vector<Genre>& genres();                 // en el orden de la lista
    const Genre& find (const juce::String& style);      // el género que reconoce el texto (o el de por defecto)
    const Drums& drumsFor (const juce::String& style);  // sin batería propia: la del primer género que la tiene
    const std::vector<const Drums*>& allDrums();        // las de todos los géneros que la tienen (para Libre)

    // Valor de una regla: la de la pista exacta gana a "melodicas", y esta a "*". fallback si no hay ninguna.
    int ruleValue (const std::vector<Rule>&, const juce::String& trackId, bool melodic, int option, int fallback);

    // Progresión automática del género (Fase 2, #34): sortea entre las del género y, si no tiene, usa las genéricas.
    // Gasta un solo nextInt del azar, igual que Theory::automatic.
    Theory::Progression automaticProgression (const SongSettings&, juce::Random&);

    const std::vector<Mood::Profile>& moods();
    juce::StringArray loadErrors();                     // vacío si todos los archivos se leyeron bien

    // Nombres de las opciones de ritmo en los archivos ("figura", "acento"...), en el orden de RhythmOption.
    const juce::StringArray& rhythmKeys();
}
