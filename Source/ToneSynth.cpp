#include "ToneSynth.h"

namespace
{
    struct Timbre { float attack, decay, sustain, release, cutoff, gain; };
    constexpr float kRelease = 0.005f;
    Timbre timbreFor (Instrument t)
    {
        switch (t)
        {
            // Release muy corto (unos 5 ms, solo para que no haga clic): el sonido dura lo que dura la nota.
            case Instrument::Bass:   return { 0.003f, 0.25f, 0.6f, kRelease, 900.0f,  0.55f };
            case Instrument::Chords: return { 0.008f, 0.6f,  0.5f, kRelease, 2500.0f, 0.18f };
            case Instrument::Pad:    return { 0.35f,  1.0f,  0.8f, kRelease, 1600.0f, 0.12f };
            case Instrument::Lead:   return { 0.01f,  0.3f,  0.7f, kRelease, 3500.0f, 0.25f };
            case Instrument::Pluck:  return { 0.002f, 0.12f, 0.0f, kRelease, 4000.0f, 0.28f };
            case Instrument::Synth:  return { 0.005f, 0.25f, 0.5f, kRelease, 2200.0f, 0.2f };
            default:                 return { 0.01f,  0.3f,  0.5f, kRelease, 2000.0f, 0.2f };
        }
    }
}

void ToneSynth::noteOn (Instrument type, int note, float velocity)
{
    // La misma nota del mismo instrumento no se dobla: la anterior se apaga ya.
    for (auto& v : voices)
        if (v.stage != Voice::Off && v.type == type && v.note == note) v.stage = Voice::Off;
    Voice* target = &voices[0];
    for (auto& v : voices)
    {
        if (v.stage == Voice::Off) { target = &v; break; }
        if (v.age > target->age) target = &v;
    }
    *target = Voice();
    target->stage = Voice::Attack;
    target->type = type;
    target->note = note;
    target->vel = velocity;
    target->freq = (float) juce::MidiMessage::getMidiNoteInHertz (note);
}

void ToneSynth::noteOff (Instrument type, int note)
{
    for (auto& v : voices)
        if (v.stage != Voice::Off && v.stage != Voice::Release && v.type == type && v.note == note)
            v.stage = Voice::Release;
}

float ToneSynth::renderVoice (Voice& v)
{
    const auto tb = timbreFor (v.type);
    const float dt = (float) (1.0 / sr);
    v.age += dt;

    switch (v.stage)
    {
        case Voice::Attack:
            v.env += dt / tb.attack;
            if (v.env >= 1.0f) { v.env = 1.0f; v.stage = Voice::Sustain; }
            break;
        case Voice::Sustain:
            v.env += (tb.sustain - v.env) * (dt / tb.decay) * 3.0f;
            if (tb.sustain <= 0.0f && v.env < 0.001f) v.stage = Voice::Off;
            break;
        case Voice::Release:
            v.env -= dt / tb.release;   // lineal: llega a 0 en "release" segundos como mucho
            if (v.env <= 0.0f) { v.env = 0.0f; v.stage = Voice::Off; }
            break;
        case Voice::Off: return 0.0f;
    }

    auto saw = [] (float ph) { return 2.0f * ph - 1.0f; };
    auto advance = [&] (float& ph, float f) { ph += f * dt; ph -= std::floor (ph); return ph; };
    float s = 0.0f;

    switch (v.type)
    {
        case Instrument::Bass:
            s = std::sin (juce::MathConstants<float>::twoPi * advance (v.phase[0], v.freq)) * 0.8f
              + saw (advance (v.phase[1], v.freq)) * 0.3f;
            break;
        case Instrument::Chords:
        {
            float a = advance (v.phase[0], v.freq), b = advance (v.phase[1], v.freq * 1.003f);
            s = (1.0f - 4.0f * std::abs (a - 0.5f)) + (1.0f - 4.0f * std::abs (b - 0.5f));
            break;
        }
        case Instrument::Pad:
            s = saw (advance (v.phase[0], v.freq * 0.997f)) + saw (advance (v.phase[1], v.freq * 1.004f)) + saw (advance (v.phase[2], v.freq * 0.5f)) * 0.5f;
            break;
        case Instrument::Synth:
            s = advance (v.phase[0], v.freq) < 0.5f ? 1.0f : -1.0f;
            break;
        default:   // Lead, Pluck
            s = saw (advance (v.phase[0], v.freq)) + saw (advance (v.phase[1], v.freq * 1.005f)) * 0.5f;
            break;
    }

    // Filtro paso bajo de un polo; en el pluck se cierra con la envolvente.
    float cutoff = tb.cutoff * (v.type == Instrument::Pluck ? (0.15f + v.env) : 1.0f);
    float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff * dt);
    v.lp += a * (s - v.lp);

    return v.lp * v.env * v.vel * tb.gain;
}

void ToneSynth::render (juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (auto& v : voices) if (v.stage != Voice::Off) s += renderVoice (v);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch) buffer.addSample (ch, start + i, s);
    }
}
