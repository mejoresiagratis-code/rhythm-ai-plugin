#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <array>
#include "Text.h"

// ============================================================================
// Modelo de datos: instrumentos, configuración, notas y variaciones.
// Rejilla fina: 96 pasos por compás de 4/4 (24 por tiempo): caben fusas y tresillos.
// Los generadores piensan en semicorcheas (16 por compás) y luego se pasa a la rejilla fina.
// ============================================================================

constexpr int kStepsPerBar = 96;
constexpr int kStepsPerBeat = 24;
constexpr int kSixteenth = 6;            // una semicorchea en pasos finos
constexpr int kCoarseStepsPerBar = 16;   // rejilla de los generadores y de la IA
// Pasos por compás que se pueden elegir para la rejilla (todos dividen 96): 12 y 24 son de tresillos.
constexpr int kGridChoices[] = { 4, 8, 12, 16, 24, 32, 48, 96 };
inline int validStepsPerBar (int n)
{
    for (int c : kGridChoices) if (c == n) return n;
    return kCoarseStepsPerBar;
}
juce::String gridChoiceLabel (int stepsPerBar);   // "16 (semicorcheas)", "12 (tresillos de corchea)"...
constexpr bool isSwungStep (int step) { return step % (2 * kSixteenth) == kSixteenth; }   // semicorchea débil
constexpr int kSampleRootNote = 60;   // C5 en FL: el sample suena en su tono original

enum class Instrument { Drums = 0, Bass, Chords, Pad, Lead, Pluck, Synth };
constexpr int kNumInstruments = 7;

struct InstrumentInfo
{
    Instrument type;
    const char* id;          // clave en JSON ("bateria", "bajo"...)
    juce::String label;      // nombre en pantalla
    int low, high;           // rango de notas por defecto
    int midiChannel;         // canal de la salida MIDI en vivo
    // Opciones propias: dos listas desplegables y un interruptor.
    juce::String optionAName; juce::StringArray optionA;
    juce::String optionBName; juce::StringArray optionB;
    juce::String toggleName;
};

const InstrumentInfo& infoFor (Instrument);
const std::array<InstrumentInfo, kNumInstruments>& allInstruments();
int instrumentIndex (const juce::String& id);   // -1 si no existe

// Opciones rítmicas (botón "Más"). En todas, 0 = "Según género".
enum RhythmOption { RFigure = 0, RDotted, RTriplet, RGrouping, RPosition, RRatchet, RRatchetRate,
                    RAccent, RDynamics, RGhosts, RHumanize, RPhrase, kNumRhythmOptions };
constexpr int kNumExtras = 6;   // opciones propias de cada instrumento o elemento
using RhythmValues = std::array<int, kNumRhythmOptions>;
using ExtraValues = std::array<int, kNumExtras>;

// Configuración que el usuario elige para cada instrumento.
struct InstrumentConfig
{
    RhythmValues rhythm {};
    ExtraValues extra {};
    bool enabled = false;
    bool locked = false;       // no cambiar al regenerar
    float density = 0.5f;      // 0..1
    int octave = 0;            // -2..+2 octavas sobre el rango por defecto
    int optionA = 0, optionB = 0;
    bool toggle = false;
};

// Elementos de percusión. Cada uno es un instrumento propio (su canal de sample en FL).
// Internamente se guardan con su nota General MIDI; al exportar se cambia a la nota de salida.
namespace DrumMap
{
    struct Piece { const char* id; juce::String label; int note; };
    const std::vector<Piece>& all();
    constexpr int kNumPieces = 10;
    int noteFor (const juce::String& id);        // -1 si no existe
    int indexForNote (int note);                 // -1 si no existe
    juce::String labelForNote (int note);
    constexpr int kRiserNote = 52;               // el riser es una nota larga
}

// Configuración de cada elemento de percusión.
struct PieceConfig
{
    bool enabled = false;
    bool locked = false;
    float density = 0.5f;
    int pattern = 0;        // 0 = según el estilo, 1 = simple, 2 = complejo
    int note = -1;          // nota de salida; -1 = automática (C5 si va solo, mapa GM si van varios)
    RhythmValues rhythm {};
    ExtraValues extra {};
};

struct Note
{
    int step = 0, length = 1, pitch = 60, velocity = 100;
    int tune = 0;   // percusión: semitonos sobre la nota de salida (kick afinado)
};

struct Track
{
    Instrument type = Instrument::Drums;
    std::vector<Note> notes;
    bool fromAI = false;
    int voices = 0;   // 0 = según instrumento, 1 = una voz (Mono de FL), 2 = las notas se solapan

    // Copia en la que ninguna nota se pisa con la siguiente de la misma altura
    // (p. ej. golpes en tresillo más juntos que una semicorchea).
    Track withoutOverlaps() const;

    // Lo que suena y se exporta: sin solapes de la misma altura, sin pasar del final del loop y, en las pistas
    // de una voz (bajo, lead, pluck, synth), cada nota acaba donde empieza la siguiente (las que empiezan
    // a la vez, como una segunda voz, se respetan). Así cada sonido dura exactamente lo que su nota.
    Track playable (int totalSteps) const;
    static bool isMonophonic (Instrument);
    bool isMono() const { return voices == 0 ? isMonophonic (type) : voices == 1; }
};

struct Variation
{
    juce::String name, description;
    int bars = 2;
    float swing = 0.0f;         // 0..0.5 de paso, retrasa las semicorcheas impares
    juce::String key, chords;   // texto informativo: "La menor", "Am F C G"
    std::vector<Track> tracks;
    // Motor de reglas: semilla y número de variación, para rehacer una sola pista igual que se generó.
    juce::int64 seed = 0;      // 0 = no viene del motor de reglas (IA, Claude, tu melodía)
    int index = 0;
    juce::String mood;         // emoción con la que se generó (sirve para rehacer una pista con la misma)
    int part = 0;              // parte de la canción con la que se generó (Arrange::Part)
    int character = -1;        // carácter de la variación (Llena, Sobria, Síncopas...; -1 = el de su número, como antes de 2.0.60)

    // Ajustes en vivo (no destructivos): se aplican sobre las notas originales al escuchar y al exportar.
    std::array<int, kNumInstruments> liveDensity {};   // -2..+2 por instrumento (0 = original)
    std::array<int, DrumMap::kNumPieces> livePieceDensity {};   // -2..+2 por pieza de percusión, se suma a la de percusión
    int liveSwing = -1;                                 // índice en LiveTweaks::swingValues(); -1 = original

    int totalSteps() const { return bars * kStepsPerBar; }
    double lengthInBeats() const { return bars * 4.0; }
    const Track* find (Instrument t) const;
    Track* find (Instrument t);

    juce::var toVar() const;
    static Variation fromVar (const juce::var&);
};

// Exportación a MIDI (un archivo por instrumento).
namespace MidiExport
{
    juce::MidiFile build (const Variation& v, const Track& t, double bpm);
    // Batería para samples: solo las notas de una pieza, todas en el Do central
    // (MIDI 60, que FL muestra como C5 y toca el sample en su tono original).
    juce::String fileNameFor (const Variation& v, const juce::String& suffix);

    bool write (const Variation& v, const Track& t, double bpm, const juce::File& file);
    // Percusión con varias piezas: una pista por pieza ("Kick", "Snare"...), cada una en su canal MIDI,
    // para que FL pueda separarlas en canales al importar.
    bool writeKit (const Variation& v, const std::vector<std::pair<juce::String, Track>>& parts, double bpm, const juce::File& file);
    juce::String fileNameFor (const Variation& v, const Track& t);
}
