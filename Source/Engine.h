#pragma once
#include "Generator.h"

// ============================================================================
// Motor de Rhythm AI 2 como librería (Fase 1, #21 y #23; ADR 0004, docs/2.0/motor.md §8).
//
// Funciones puras, sin estado global y sin nada de FL ni de la interfaz: las usan el
// plugin, el Standalone, las pruebas y el MCP. Lo que todavía no existe (vary por
// distancia, compose, slice, importEdited, diff, score) llega en las fases 2 y 3.
//
// Semilla: cada Generar parte de una semilla corta (1-999999). Con la misma semilla y
// los mismos ajustes salen las mismas variaciones; fijar la semilla y cambiar la
// emoción da "la misma idea con otro color".
//
// Traza: explain() dice, para cada ajuste de cada pista, qué valor se usó y quién lo
// decidió (estilo, emoción, parte, usuario, descripción, azar o fábrica), con las
// columnas de docs/2.0/decisiones.md [Motor].
// ============================================================================

namespace Engine
{
    constexpr int kPpq = 96;                            // ticks por negra de los Clips (lo que pide la capa FL)

    struct ClipNote
    {
        int tick = 0, length = 0, pitch = 60, velocity = 100;
        bool operator== (const ClipNote& o) const { return tick == o.tick && length == o.length && pitch == o.pitch && velocity == o.velocity; }
    };
    struct Clip
    {
        juce::String track;                             // "bajo", "lead"... o la pieza ("kick")
        int ppq = kPpq;
        int bars = 0;
        std::vector<ClipNote> notes;
        int variation = 0;                              // origen: número de variación, semilla y huella
        juce::int64 seed = 0;
        juce::uint64 hash = 0;
    };

    struct TraceRow
    {
        juce::String track, setting, value, origin, detail;
    };

    // Origenes posibles (un solo origen por valor, el último que lo decidió).
    namespace Origin
    {
        extern const char* const style;         // "estilo"
        extern const char* const mood;          // "emocion"
        extern const char* const part;          // "parte"
        extern const char* const user;          // "usuario"
        extern const char* const description;   // "descripcion"
        extern const char* const random;        // "azar"
        extern const char* const factory;       // "fabrica" (valor de fábrica que nadie cambió)
    }

    constexpr juce::int64 kMaxSeed = 999999;
    juce::int64 newSeed (juce::Random&);                // 1..999999

    // count variaciones con esa semilla (1..999999 o cualquier otra distinta de 0).
    // avoidChords: acordes de la tanda anterior que, si se puede, no se repiten (2.0.60).
    std::vector<Variation> generate (const SongSettings&, int count, juce::int64 seed, const Variation* locked = nullptr,
                                     const juce::StringArray* avoidChords = nullptr);

    // Rehace una pista con la misma semilla (lo mismo que RuleGenerator::regenerateTrack).
    bool regenerateTrack (Variation&, const SongSettings&, Instrument, int piece = -1);

    // Variación tal como suena (densidad y swing en vivo aplicados).
    Variation liveTweak (const Variation&);

    // Notas de la variación por pista (y por pieza de percusión), a ppq ticks por negra.
    std::vector<Clip> toClips (const Variation&, int ppq = kPpq);

    // Tabla de traza de una variación del motor de reglas (vacía si no viene del motor).
    // user = los ajustes con los que se generó.
    std::vector<TraceRow> explain (const SongSettings& user, const Variation&);

    // Valores efectivos de un género (y emoción) sin generar; lo que sale al azar se marca como tal.
    // part: Arrange::Part (Groove por defecto); vary: Variar estilo 0-2; seed: la que decide lo que sale al azar.
    std::vector<TraceRow> styleTable (const juce::String& style, const juce::String& mood = {}, int part = 0, int vary = 0, juce::int64 seed = 1);

    // Lista de patrones por género (#29): el valor real de cada ajuste en el género A comparado con el B.
    struct PatternQuery
    {
        juce::String styleA, styleB, mood;
        int part = 0, vary = 0;
        juce::int64 seed = 1;
        const Variation* variation = nullptr;   // una variación ya generada del género A (con sus ajustes)
        SongSettings generatedWith;            // los ajustes con los que se generó esa variación
    };
    struct PatternRow
    {
        juce::String track, setting;
        TraceRow a, b;              // b.value vacío = el género B no tiene ese ajuste (pista apagada)
        juce::String warning;       // texto de la columna Aviso
        int level = 0;              // 0 igual, 1 cambia (bien), 2 aviso (al azar, pisado por la parte, igual en todos)
        bool sameEverywhere = false;
    };
    std::vector<PatternRow> patternTable (const PatternQuery&);
    juce::String originLetter (const juce::String& origin);     // G E P U D A C ("·" = de fábrica)
    juce::String patternText (const std::vector<PatternRow>&, const PatternQuery&);   // "Copiar para Claude"

    // CSV (BOM UTF-8, coma) con las columnas de decisiones.md: familia, genero, emocion, parte, semilla,
    // variacion, pista, ajuste, valor, origen, detalle_origen.
    struct CsvContext { juce::String family, genre, mood, part; juce::int64 seed = 0; int variation = 0; };
    juce::String toCsv (const std::vector<TraceRow>&, const CsvContext&);
}
