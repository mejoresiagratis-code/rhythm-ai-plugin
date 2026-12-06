#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Batería sintetizada muy simple para escuchar los patrones dentro del plugin
// sin tener que enrutar la salida MIDI a otro instrumento.
class DrumSynth
{
public:
    void prepare (double sampleRate);
    void trigger (int note, float velocity);
    void render (juce::AudioBuffer<float>& buffer, int start, int numSamples);
    void reset();

private:
    struct Voice
    {
        bool active = false;
        int note = 0;
        float vel = 0, phase = 0, time = 0;
        float lp = 0, hpPrev = 0, hpOut = 0;
    };
    float renderVoice (Voice& v);

    std::array<Voice, 16> voices;
    double sr = 44100.0;
    juce::Random rng;
};
