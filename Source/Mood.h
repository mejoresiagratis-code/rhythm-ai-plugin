#pragma once
#include "Generator.h"

// ============================================================================
// Emoción y "Variar estilo".
//
// Cada género tiene sus emociones (Gabber: Agresivo, Oscuro, Eufórico, Rave 90s...).
// Una emoción cambia lo que hacen las opciones que están en "Según género": la
// progresión automática, el movimiento del bajo, el contorno del lead, la dinámica
// y la energía (densidad). "Al azar" sortea una emoción del género en cada variación.
// "Variar estilo" sortea, entre los valores que encajan en el género, el movimiento,
// el estilo y los extras de "Más" que siguen en "Según género".
// Lo que el usuario elige a mano nunca se toca: esa opción queda fija.
//
// Todo sale de la semilla de la variación: rehacer una pista da el mismo resultado.
// ============================================================================

namespace Mood
{
    const juce::String& randomName();               // "Al azar"

    struct Profile
    {
        juce::String name;
        juce::String hint;                           // para la IA y para la ayuda
        int energy;                                  // -2..+2: densidad y fuerza
        std::vector<std::vector<int>> minorProgs, majorProgs;   // grados (0 = i) de la progresión automática
        int dynamics;                                // valor de la opción Dinámica (0 = no toca)
        int leadContour;                             // extra Contorno del lead (0 = no toca)
        int leadIntervals;                           // extra Intervalos del lead (0 = no toca)
        int humanize;                                // opción Humanizar (0 = no toca)
        float swing = 0.0f;                          // se suma al swing del género (si el swing es "según género")
        int openHat = 0;                             // extra Posición del open hat (0 = no toca; 2 = a contratiempo, 3 = al final)
        std::vector<int> bassMoves;                  // movimientos preferidos (0..9); vacío = los del género
        std::vector<int> leadStyles;                 // 0 melódico, 1 rítmico, 2 espaciado
        std::vector<int> chordRhythms;               // 0 sostenido, 1 staccato, 2 arpegiado
    };

    const std::vector<Profile>& all();
    const Profile* find (const juce::String& name);  // nullptr si no existe (o es "Según género" / "Al azar")
    juce::StringArray namesFor (const juce::String& style);   // emociones propias del género

    // Energía elegida: 0 = según la emoción; 1..4 = baja, media, alta, máxima.
    juce::StringArray energyNames();
    juce::StringArray varyNames();                   // "No", "Un poco", "Mucho"

    // Lo que se usa al generar: los ajustes con la emoción, la energía y "Variar estilo" aplicados.
    // seed = semilla de la variación. label recibe un resumen corto ("Oscuro · bajo rodante · lead ascendente").
    struct Resolved
    {
        SongSettings settings;
        juce::String mood;                           // emoción usada (vacío = ninguna)
        juce::StringArray picks;                     // lo que se sorteó, para la tarjeta
        juce::String label() const;
    };
    // forcedMood: con "Al azar", la emoción ya sorteada para esta variación (vacío = sortear con la semilla).
    Resolved resolve (const SongSettings&, juce::int64 seed, const juce::String& forcedMood = {});

    // Con "Al azar": una emoción distinta del género para cada variación (se repiten solo si faltan). Si no, vacíos.
    juce::StringArray plan (const SongSettings&, int count, juce::Random&);

    // Progresión automática con el color de la emoción (si la hay).
    Theory::Progression progression (const SongSettings& resolved, const juce::String& mood, juce::Random&);
}
