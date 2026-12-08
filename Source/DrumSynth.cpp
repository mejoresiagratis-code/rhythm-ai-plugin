#include "DrumSynth.h"

void DrumSynth::prepare (double sampleRate) { sr = sampleRate; reset(); }
void DrumSynth::reset() { for (auto& v : voices) v.active = false; }

void DrumSynth::trigger (int note, float velocity, float seconds)
{
    // Hi-hat abierto se corta al sonar el cerrado (grupo de corte).
    if (note == 42)
        for (auto& v : voices) if (v.active && v.note == 46) v.active = false;

    Voice* target = &voices[0];
    for (auto& v : voices)
    {
        if (! v.active) { target = &v; break; }
        if (v.time > target->time) target = &v;
    }
    *target = Voice();
    target->active = true;
    target->note = note;
    target->vel = velocity;
    target->duration = seconds;
}

float DrumSynth::renderVoice (Voice& v)
{
    const float t = v.time;
    const float dt = (float) (1.0 / sr);
    v.time += dt;
    const float noise = rng.nextFloat() * 2.0f - 1.0f;
    float out = 0.0f, length = 0.3f;

    auto tone = [&] (float freq) { v.phase += juce::MathConstants<float>::twoPi * freq * dt; return std::sin (v.phase); };
    auto highpass = [&] (float x) { v.hpOut = 0.85f * (v.hpOut + x - v.hpPrev); v.hpPrev = x; return v.hpOut; };

    switch (v.note)
    {
        case 36: length = 0.45f; out = tone (48.0f + 120.0f * std::exp (-t * 35.0f)) * std::exp (-t * 7.0f); break;
        case 38: length = 0.25f; out = (0.5f * tone (190.0f) * std::exp (-t * 25.0f) + 0.6f * noise * std::exp (-t * 14.0f)); break;
        case 39: length = 0.3f;  { float env = std::exp (-std::fmod (t, 0.011f) * 120.0f) * (t < 0.033f ? 1.0f : std::exp (-(t - 0.033f) * 18.0f));
                                   out = highpass (noise) * env; } break;
        case 37: length = 0.08f; out = (tone (900.0f) * 0.5f + noise * 0.4f) * std::exp (-t * 60.0f); break;
        case 42: length = 0.08f; out = highpass (noise) * 0.5f * std::exp (-t * 55.0f); break;
        case 46: length = 0.45f; out = highpass (noise) * 0.45f * std::exp (-t * 7.0f); break;
        case 45: length = 0.4f;  out = tone (95.0f  + 40.0f * std::exp (-t * 20.0f)) * std::exp (-t * 9.0f); break;
        case 48: length = 0.35f; out = tone (135.0f + 50.0f * std::exp (-t * 20.0f)) * std::exp (-t * 10.0f); break;
        case 50: length = 0.3f;  out = tone (190.0f + 60.0f * std::exp (-t * 20.0f)) * std::exp (-t * 11.0f); break;
        case 49: length = 1.2f;  out = highpass (noise) * 0.4f * std::exp (-t * 3.0f); break;
        case 51: length = 0.8f;  out = (highpass (noise) * 0.2f + tone (3200.0f) * 0.08f) * std::exp (-t * 5.0f); break;
        case 52: length = v.duration > 0.1f ? v.duration : 2.5f;   // riser: ruido que sube hasta el final de la nota
                 { float sweep = juce::jmin (1.0f, t / length);
                                  v.hpOut = v.hpOut + (0.05f + 0.6f * sweep) * (noise - v.hpOut);
                                  out = (v.hpOut * 0.5f + tone (200.0f + 1800.0f * sweep * sweep) * 0.15f) * sweep; } break;
        case 70: length = 0.07f; out = highpass (noise) * 0.35f * std::sin (juce::jmin (t * 45.0f, 3.14159f)); break;
        default: length = 0.2f;  out = tone (440.0f) * std::exp (-t * 15.0f); break;
    }

    if (t > length) v.active = false;
    return out * v.vel * 0.6f;
}

void DrumSynth::render (juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (auto& v : voices)
            if (v.active) s += renderVoice (v);
        s = std::tanh (s);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addSample (ch, start + i, s);
    }
}
