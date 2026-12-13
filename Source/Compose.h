#pragma once
#include "Engine.h"

// ============================================================================
// Rhythm AI 2 · Fase 2, #31: operaciones de envío sobre Clips (funciones puras).
//   compose  = sustituir / pegar detrás / pegar delante / pegar en el compás N
//   slice    = trocear (slicer musical: reordenar, stutter, gate, reverse, medio, doble, huecos)
//   isStepGrid y diff = ayudas para la capa de FL
// La regla de compose está en docs/2.0/motor.md §6.2 bis y se replica en Python
// (tools/qa/compose_ref.py, ~30 líneas) para el .pyscript; la prueba A9 comprueba que dan lo mismo.
// Todas devuelven un Clip nuevo; no tocan los de entrada. Sin FL, sin interfaz.
// ============================================================================

namespace Compose
{
    enum class Mode { Replace, After, Before, At };

    struct SendOp
    {
        Mode mode = Mode::Replace;
        int bar = 1;                    // compás de destino (1 = el primero) en Mode::At
        bool toPhrase = false;          // detrás: redondear a la frase en vez de al compás
        int phraseBars = 4;             // F: compases de la frase
        bool replaceSpan = false;       // At: quitar lo que hay en ese tramo (si no, se mezcla)
        int beatsPerBar = 4;            // 4/4 por defecto
    };

    // current = lo que hay ahora en el canal; incoming = el clip nuevo. Si tienen ppq distinto, el nuevo se reescala.
    Engine::Clip compose (const Engine::Clip& current, const Engine::Clip& incoming, const SendOp&);

    // ---------------- Trocear ----------------
    enum class SliceKind { Reorder, Stutter, Gate, Reverse, Half, Double, Gaps };

    struct SliceOp
    {
        juce::String size = "1/4";      // "1/1", "1/2", "1/4", "1/8", "1/16" (1/1 = un compás)
        SliceKind kind = SliceKind::Reorder;
        juce::String pattern;           // Reorder: "1-2-1-3", "inverso" o "azar"; Gaps: "1-0-1-1" (0 = silencio, se repite)
        int repeats = 2;                // Stutter: veces que se repite el trozo (2-4)
        bool accelerate = false;        // Stutter: el último trozo de cada frase de 4 repite el doble de veces
        bool reattack = false;          // la nota que cruza el corte vuelve a sonar al inicio del trozo siguiente
        int beatsPerBar = 4;
        juce::int64 seed = 1;           // para "azar"
    };

    // Un solo Clip (una pista). Devuelve un clip nuevo; si la operación no tiene sentido (tamaño inválido) devuelve el original.
    Engine::Clip slice (const Engine::Clip&, const SliceOp&);
    // Todas las pistas con el mismo patrón (la semilla es la de la operación: batería y bajo siguen alineados).
    std::vector<Engine::Clip> sliceAll (const std::vector<Engine::Clip>&, const SliceOp&);
    // Los trozos por separado (un Clip por trozo) para "un trozo por pattern".
    std::vector<Engine::Clip> pieces (const Engine::Clip&, const SliceOp&);
    // "Troceada 1-2-1-3 · 1/8"
    juce::String sliceLabel (const SliceOp&);
    // Tamaño del trozo en ticks del clip (0 si el tamaño no es válido).
    int pieceTicks (const Engine::Clip&, const SliceOp&);

    // ---------------- Ayudas ----------------
    // true si todas las notas caen en múltiplos de 1/16 (ppq/4 ticks) y hay como mucho una nota por tono y paso
    // (cabe en el step sequencer del Channel Rack). Pensado para clips de percusión.
    bool isStepGrid (const Engine::Clip&);

    struct DiffResult
    {
        std::vector<Engine::ClipNote> added, removed;       // solo en b / solo en a
        std::vector<std::pair<Engine::ClipNote, Engine::ClipNote>> changed;   // misma posición y tono, otra duración o velocity (a, b)
        bool same() const { return added.empty() && removed.empty() && changed.empty(); }
    };
    DiffResult diff (const Engine::Clip& a, const Engine::Clip& b);

    // Huella estable (FNV-1a) de pista + notas; la usa el origen de los clips que salen de aquí.
    juce::uint64 hashNotes (const juce::String& track, const std::vector<Engine::ClipNote>&);
}
