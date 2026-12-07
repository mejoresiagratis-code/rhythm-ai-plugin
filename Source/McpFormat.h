#pragma once
#include "Generator.h"

// ============================================================================
// Formato de intercambio con Claude (servidor MCP local): ajustes, variaciones
// escritas por Claude y el estado del plugin, todo en JSON.
//
// Variación:
// { "nombre": "...", "descripcion": "...", "compases": 8, "pasos_por_compas": 16, "swing": 0.0,
//   "ajustar_a_escala": true,
//   "pistas": {
//      "bateria": { "kick": "X...x...X...x...", "snare": [[4, 1, 100], [12, 1, 100]] },
//      "bajo":    [[0, 2, 45, 110], [3, 1, 45, 90]],          // [paso, duración, nota MIDI, velocity]
//      "lead":    [[0, 4, "A4", 100]] } }                       // nota también como nombre (C4 = 60)
// ============================================================================

namespace McpFormat
{
    // Cambia los ajustes que vengan (genero, bpm, compases, tonica, escala, acordes, descripcion,
    // variaciones, instrumentos {id: bool}, percusion {id: bool}). Devuelve lo cambiado;
    // lo que no entiende va a 'errors'.
    juce::StringArray applySettings (SongSettings&, const juce::var&, juce::StringArray& errors);

    bool parseVariation (const juce::var&, const SongSettings&, Variation& out, juce::String& error);

    int parseNoteName (const juce::String&);     // "A4" → 69, "C#3" → 49; -1 si no es válida
    int stepsPerBarFor (const Variation&);        // 16 si todo cae en semicorcheas; si no, 96

    juce::var settingsToVar (const SongSettings&);
    juce::var variationToVar (const Variation&, bool withNotes);
    juce::var vocabulary();                      // géneros, tónicas, escalas, instrumentos y piezas válidos
}
