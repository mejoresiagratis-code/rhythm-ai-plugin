#pragma once
#include "Song.h"

// Ajustes en vivo sobre la variación elegida: densidad (por instrumento) y swing.
// No borran nada: se calculan siempre a partir de las notas originales,
// así que volver a "Original" deja la variación tal como se generó.
namespace LiveTweaks
{
    const juce::StringArray& densityLabels();   // 5 opciones, de -2 a +2
    const juce::StringArray& swingLabels();     // "Original" + valores fijos
    const std::vector<float>& swingValues();    // fracción de paso (0..0.5), sin "Original"

    Track applyDensity (const Track&, int shift, int totalSteps, juce::int64 seed);
    Variation apply (const Variation& original);   // devuelve la variación tal como suena
}
