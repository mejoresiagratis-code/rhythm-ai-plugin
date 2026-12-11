#pragma once
#include <juce_core/juce_core.h>

// Pruebas de referencia (golden files, bloque A3 de docs/2.0/calidad.md): cada género con sus 3
// primeras emociones y una semilla fija genera siempre las mismas notas. Se guardan como texto en
// tests/golden/ (una línea por nota: fácil de leer en un diff). Se comparan nota a nota.
//   RhythmAITests --golden <carpeta>             comprobar (sale con 1 si algo cambió)
//   RhythmAITests --golden <carpeta> actualizar   reescribir (solo si el commit dice "regenerar golden")
int goldenCli (const juce::File& folder, bool update);
