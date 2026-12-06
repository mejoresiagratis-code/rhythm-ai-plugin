#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <array>
#include "Text.h"

// ============================================================================
// Modelo de datos: instrumentos, configuración, notas y variaciones.
// La rejilla es de semicorcheas: 16 pasos por compás de 4/4.
// ============================================================================

constexpr int kStepsPerBar = 16;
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

// Configuración que el usuario elige para cada instrumento.
struct InstrumentConfig
{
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
};

struct Note
{
    int step = 0, length = 1, pitch = 60, velocity = 100;
};

struct Track
{
    Instrument type = Instrument::Drums;
    std::vector<Note> notes;
    bool fromAI = false;
};

struct Variation
{
    juce::String name, description;
    int bars = 2;
    float swing = 0.0f;         // 0..0.5 de paso, retrasa las semicorcheas impares
    juce::String key, chords;   // texto informativo: "La menor", "Am F C G"
    std::vector<Track> tracks;

    // Ajustes en vivo (no destructivos): se aplican sobre las notas originales al escuchar y al exportar.
    std::array<int, kNumInstruments> liveDensity {};   // -2..+2 por instrumento (0 = original)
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
    juce::String fileNameFor (const Variation& v, const Track& t);
}
