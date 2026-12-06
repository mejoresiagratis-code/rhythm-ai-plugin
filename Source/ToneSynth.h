#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Song.h"

// Sintetizador sencillo con un timbre por instrumento, solo para escuchar
// las propuestas dentro del plugin. En FL se sustituye por tus propios sonidos.
class ToneSynth
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& v : voices) v.stage = Voice::Off; }
    void noteOn (Instrument type, int note, float velocity);
    void noteOff (Instrument type, int note);
    void render (juce::AudioBuffer<float>& buffer, int start, int numSamples);

private:
    struct Voice
    {
        enum Stage { Off, Attack, Sustain, Release } stage = Off;
        Instrument type = Instrument::Lead;
        int note = 0;
        float vel = 0, env = 0, phase[3] {}, lp = 0, age = 0, freq = 440;
    };
    float renderVoice (Voice&);

    std::array<Voice, 48> voices;
    double sr = 44100.0;
};
