#pragma once
#include <juce_core/juce_core.h>
#include "Text.h"

// Motor de teoría musical: tonalidad, escalas, acordes y corrección de notas.
namespace Theory
{
    struct Scale { juce::String name; std::vector<int> intervals; bool minorHarmony; };
    const std::vector<Scale>& scales();
    juce::StringArray rootNames();          // "Do", "Do#", ...
    juce::StringArray scaleNames();

    struct Key
    {
        int root = 9;       // 0 = Do ... 9 = La
        int scale = 1;      // índice en scales()
        juce::String toString() const;
        bool contains (int pitch) const;
        const std::vector<int>& intervals() const { return scales()[(size_t) scale].intervals; }
    };

    struct Chord
    {
        int root = 0;                       // clase de altura 0..11
        std::vector<int> intervals;         // desde la raíz: {0,3,7}
        juce::String symbol;                // "Am"
        int start = 0, length = 16;         // en pasos
        std::vector<int> pitchClasses() const;
    };

    using Progression = std::vector<Chord>;

    // "Am F C G" (también "Lam Fa Do Sol"). Vacío o inválido -> progresión vacía.
    Progression parse (const juce::String& text, int bars);
    Progression automatic (const Key& key, int bars, juce::Random& rng);
    // Progresión a partir de grados de la escala (0 = I/i ... 6 = VII), repartida en los compases.
    Progression fromDegrees (const Key& key, std::vector<int> degrees, int bars);
    // Más variedad (2.0.60): la progresión del género tal cual, empezando por otro acorde, con los dos del medio cambiados
    // o cerrando en la dominante (en menor, mayor: el acorde prestado de Medievalbueno, Mi mayor en La menor).
    Progression varied (const Key& key, std::vector<int> degrees, int bars, juce::Random& rng);
    juce::String toText (const Progression&);
    const Chord& chordAt (const Progression&, int step);

    int snapToScale (int pitch, const Key& key);
    int fitRange (int pitch, int low, int high);                    // mueve por octavas
    int nearestChordTone (int pitch, const Chord& chord);
    std::vector<int> voicing (const Chord& chord, int notes, int low, int high, const std::vector<int>& previous);
}
