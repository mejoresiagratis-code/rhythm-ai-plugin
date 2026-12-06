#pragma once
#include "Generator.h"

// ============================================================================
// Opciones rítmicas (botón "Más") y el "modelador" que las aplica.
//
// Todas las opciones empiezan en "Según género". Las de ritmo (figura, puntillo,
// tresillos, agrupación, posición) rehacen los golpes del instrumento y conservan
// sus notas (acordes, melodía). El resto (redobles, acentos, dinámica, fantasmas,
// humanizar, frase y los extras de cada instrumento) se aplican encima.
// Funciona igual para lo que escribe la IA y para el motor de reglas.
// ============================================================================

namespace RhythmOptions
{
    struct Option
    {
        juce::String name;
        juce::StringArray values;   // values[0] = "Según género"
        juce::String help;
    };

    const std::vector<Option>& common();                    // kNumRhythmOptions opciones
    const std::vector<Option>& extrasForInstrument (Instrument);
    const std::vector<Option>& extrasForPiece (int pieceIndex);

    // Valor efectivo: el elegido, o el del género si está en "Según género".
    // (Para instrumentos melódicos pieceIndex = -1.)
    int effectiveRhythm (const SongSettings&, Instrument, int pieceIndex, int option);
    int effectiveExtra (const SongSettings&, Instrument, int pieceIndex, int option);

    // ¿Hay algo distinto de "Según género"? (para marcar el botón "Más").
    bool isCustomised (const RhythmValues&, const ExtraValues&);

    // Texto para la IA con las opciones que el usuario cambió (vacío si ninguna).
    juce::String describeChanges (const RhythmValues&, const ExtraValues&, Instrument, int pieceIndex);

    bool isGabber (const juce::String& style);
}

namespace RhythmShaper
{
    // Aplica todas las opciones a una pista ya en rejilla fina.
    // prog va en semicorcheas (la rejilla de los generadores); drums, si existe, en rejilla fina.
    void shape (Track& fine, const SongSettings&, const Theory::Progression& prog, const Track* drums, juce::Random&);

    // Golpes (paso, duración) que produce una configuración rítmica. Público para las pruebas.
    struct Onset { int step, length; };
    std::vector<Onset> buildOnsets (int figure, int dotted, int triplet, int grouping, int position,
                                    int defaultUnit, int totalSteps, float density, juce::Random&);
}
