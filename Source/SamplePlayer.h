#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Song.h"

// ============================================================================
// Tus samples para escuchar dentro del plugin: arrastras un audio (del browser
// de FL o del Explorador) a un instrumento o a una pieza de percusión y la
// escucha usa ese audio en vez del sonido sintetizado.
// ============================================================================

struct SampleSlot
{
    juce::String path, name;
    juce::AudioBuffer<float> audio;   // 1 o 2 canales
    double rate = 44100.0;
    int root = 60;                    // nota en la que suena tal cual (C5 en FL)
};

namespace Samples
{
    constexpr int kNumSlots = kNumInstruments + DrumMap::kNumPieces;
    inline int slotForInstrument (Instrument t) { return (int) t; }
    inline int slotForPiece (int piece) { return kNumInstruments + piece; }
    constexpr double kMaxSeconds = 60.0;

    bool isAudioFile (const juce::String& path);
    std::shared_ptr<SampleSlot> load (const juce::File&, juce::String& error);
}

using SampleSet = std::array<std::shared_ptr<const SampleSlot>, Samples::kNumSlots>;

// Reproductor sencillo (hilo de audio): percusión de un golpe, melódicos afinados mientras suena la nota.
class SamplePlayer
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& v : voices) v.active = false; }
    // pitch en semitonos respecto a la nota raíz del sample.
    void noteOn (const std::shared_ptr<const SampleSlot>&, int slot, int note, float velocity, double semitones, bool oneShot);
    void noteOff (int slot, int note);
    void render (juce::AudioBuffer<float>& buffer, int start, int numSamples);

private:
    struct Voice
    {
        bool active = false, releasing = false, oneShot = true;
        int slot = -1, note = 0;
        const SampleSlot* sample = nullptr;   // vivo mientras lo guarde 'holder'
        std::shared_ptr<const SampleSlot> holder;
        double pos = 0, step = 1;
        float gain = 1, env = 1;
        juce::uint32 started = 0;
    };
    std::array<Voice, 32> voices;
    double sr = 44100.0;
    juce::uint32 counter = 0;
};
