#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <map>
#include <vector>

// ============================================================================
// Lector de proyectos de FL Studio (.flp), solo lo que Rhythm AI necesita:
// tempo, nombres de los canales y notas de cada pattern por canal.
// Un plugin no puede crear canales, efectos ni automatizaciones en FL, así que
// el resto del proyecto no se lee. Formato: cabecera "FLhd" + "FLdt" con eventos
// (id < 64: 1 byte, < 128: 2, < 192: 4, desde 192: longitud varint + datos).
// ============================================================================

namespace Flp
{
    struct Note { juce::int64 position = 0, length = 0; int key = 60, velocity = 100, channel = 0; };

    struct Pattern
    {
        int id = 0;
        juce::String name;
        std::vector<Note> notes;
    };

    struct Project
    {
        double bpm = 0.0;
        int ppq = 96;
        juce::String version;
        std::map<int, juce::String> channels;    // id del canal (rack) → nombre
        std::vector<Pattern> patterns;           // solo los que tienen notas

        juce::String channelName (int id) const;
        const Pattern* pattern (int id) const;
        // Las notas de un canal en un pattern como MIDI (tiempos en ticks de 'ppq'), con su tempo.
        juce::MidiFile toMidi (int patternId, int channelId) const;
        // Combinaciones pattern + canal con notas, de más a menos notas: "Pattern 2 · Bass (48 notas)".
        struct Part { int pattern, channel, notes; juce::String label; };
        std::vector<Part> parts() const;
    };

    bool read (const juce::File&, Project&, juce::String& error);
    bool parse (const juce::MemoryBlock&, Project&, juce::String& error);

    // Eventos (para leer y para las pruebas).
    enum : int { ChanNew = 64, PatNew = 65, TempoOld = 66, Tempo = 156, PatName = 193, FlVersion = 199,
                 ChanInternalName = 201, ChanName = 203, PatNotes = 224 };
}
