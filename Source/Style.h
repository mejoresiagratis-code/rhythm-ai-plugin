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

    // Densidad y octava propias de una pista del género (Fase 2, #34). pista = id del instrumento o de la pieza de percusión.
    struct Level { juce::String track; float density = -1.0f; int octave = 0; bool hasOctave = false; };

    struct Genre
    {
        juce::String file;
        GenreProfile profile;
        bool hasDrums = false;
        Drums drums;
        std::vector<Rule> rhythm, extras;
        juce::StringArray moods;         // emociones del género; vacío = todas
        Variety variety;
        std::vector<Level> levels;
        std::vector<std::vector<int>> minorProgs, majorProgs;   // progresiones del género (grados, 0 = i); vacío = las genéricas
        juce::var reserved;              // campos para la Fase 2 (progresiones, registro, forma)
    };

    const std::vector<Genre>& genres();                 // en el orden de la lista
    const Genre& find (const juce::String& style);      // el género que reconoce el texto (o el de por defecto)
    bool known (const juce::String& style);             // true si el texto nombra un género o un alias suyo
    const Drums& drumsFor (const juce::String& style);  // sin batería propia: la del primer género que la tiene
    const std::vector<const Drums*>& allDrums();        // las de todos los géneros que la tienen (para Libre)

    // Valor de una regla: la de la pista exacta gana a "melodicas", y esta a "*". fallback si no hay ninguna.
    int ruleValue (const std::vector<Rule>&, const juce::String& trackId, bool melodic, int option, int fallback);

    // Progresión automática del género (Fase 2, #34): sortea entre las del género y, si no tiene, usa las genéricas.
    // Gasta un solo nextInt del azar, igual que Theory::automatic.
    Theory::Progression automaticProgression (const SongSettings&, juce::Random&);

    // Pone la densidad y la octava del género en las pistas que siguen en el valor de fábrica (densidad 50 %, octava 0)
    // y no están fijadas. Lo que el usuario cambió a mano no se toca.
    void applyLevels (SongSettings&);
    // Valor propio del género para una pista (nullptr si no tiene).
    const Level* levelFor (const Genre&, const juce::String& trackId);

    const std::vector<Mood::Profile>& moods();
    juce::StringArray loadErrors();                     // vacío si todos los archivos se leyeron bien

    // Nombres de las opciones de ritmo en los archivos ("figura", "acento"...), en el orden de RhythmOption.
    const juce::StringArray& rhythmKeys();
}
