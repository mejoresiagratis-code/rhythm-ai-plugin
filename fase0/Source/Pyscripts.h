#pragma once
#include <juce_core/juce_core.h>

// Scripts del piano roll (.pyscript) para las pruebas P-03 y P-04.
namespace Pyscripts
{
    // Carpeta por defecto: Documentos\Image-Line\FL Studio\Settings\Piano roll scripts
    juce::File defaultFolder();

    // P-03: lee rai_entrada.json (ruta relativa y absoluta), escribe rai_salida.json con las
    // notas del piano roll abierto y el resultado de cada intento.
    juce::String p03Script (const juce::File& folder);
    juce::String p03Input();

    // P-04: borra las notas del piano roll abierto y escribe una frase distinta en cada vuelta,
    // con un marcador "RAI vuelta N" para ver si Ctrl+Alt+Y ejecutó la versión nueva.
    juce::String p04Script (int round);
}
