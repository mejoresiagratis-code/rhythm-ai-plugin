#pragma once
#include "Generator.h"

// ============================================================================
// Partes de la canción (selector "Parte").
//
// Groove es el loop para repetir (como antes de existir Parte, pero sin redobles de cambio al final).
// Intro, Build-up, Drop, Break y Outro cambian la copia de los ajustes que se usa
// al generar (energía, pistas que suenan, redobles, riser) y después dan forma a
// las notas (entradas y salidas de pistas). Lo que el usuario eligió a mano manda:
// solo se tocan opciones que siguen en "Según género" y nunca las pistas fijadas.
// "Tema entero" encadena las partes (RuleGenerator::generateSong).
//
// Todo vive aquí, fuera de la interfaz, para que el modo fácil lo use igual.
// ============================================================================

namespace Arrange
{
    enum Part { Groove = 0, Intro, Build, Drop, Break, Outro, Song, kNumParts };

    juce::String name (int part);                 // "Drop"
    juce::String help (int part);                 // qué hace, para la ayuda
    // Orden del desplegable (el de una canción): Intro, Build-up, Drop, Break, Groove, Outro, Tema entero.
    const std::vector<int>& menuOrder();
    int fromName (const juce::String&);           // -1 si no existe (acepta "build", "tema", "cancion entera"...)

    // Ajustes con la parte aplicada (sobre una copia). Las pistas fijadas no se apagan nunca.
    SongSettings partSettings (const SongSettings&, int part);
    // Forma de la parte sobre una pista ya en rejilla fina (entradas, cortes, salidas). bars = compases de la pista.
    void shapeTrack (Track&, const SongSettings&, int part, int bars);

    // Tema entero: secciones en orden y sus compases. unit = compases de una sección (4, 8 o 16).
    struct Section { int part; int bars; };
    int songUnit (int bars);
    std::vector<Section> songPlan (int bars);
    int songBars (int bars);
}
