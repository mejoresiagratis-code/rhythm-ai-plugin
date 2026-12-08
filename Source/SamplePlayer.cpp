#include "SamplePlayer.h"
#include "Text.h"

namespace Samples
{
bool isAudioFile (const juce::String& path)
{
    for (auto* ext : { ".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3" })
        if (path.endsWithIgnoreCase (ext)) return true;
    return false;
}

std::shared_ptr<SampleSlot> load (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr) { error = U ("no se puede leer ") + file.getFileName() + U (" (usa WAV, AIFF, FLAC, OGG o MP3)"); return {}; }
    if (reader->sampleRate <= 0 || reader->lengthInSamples <= 0) { error = U ("el audio está vacío"); return {}; }

    auto slot = std::make_shared<SampleSlot>();
    slot->path = file.getFullPathName();
    slot->name = file.getFileNameWithoutExtension();
    slot->rate = reader->sampleRate;
    const auto length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (kMaxSeconds * reader->sampleRate));
    const int channels = juce::jlimit (1, 2, (int) reader->numChannels);
    slot->audio.setSize (channels, length);
    reader->read (&slot->audio, 0, length, 0, true, channels > 1);
    return slot;
}
}

void SamplePlayer::noteOn (const std::shared_ptr<const SampleSlot>& s, int slot, int note, float velocity, double semitones, bool oneShot)
{
    if (s == nullptr || s->audio.getNumSamples() == 0) return;
    // Un sample melódico no se dobla en la misma nota: la anterior se corta.
    if (! oneShot)
        for (auto& c : voices)
            if (c.active && ! c.oneShot && c.slot == slot && c.note == note) c.active = false;
    // Voz libre o, si no hay, la más antigua.
    Voice* v = nullptr;
    for (auto& c : voices) if (! c.active) { v = &c; break; }
    if (v == nullptr)
    {
        v = &voices[0];
        for (auto& c : voices) if (c.started < v->started) v = &c;
    }
    v->holder = s;      // solo copia el puntero (sin reservar memoria)
    v->sample = s.get();
    v->active = true;
    v->releasing = false;
    v->oneShot = oneShot;
    v->slot = slot;
    v->note = note;
    v->pos = 0;
    v->step = (s->rate / sr) * std::pow (2.0, semitones / 12.0);
    v->gain = 0.25f + 0.75f * velocity;
    v->env = 1.0f;
    v->started = ++counter;
}

void SamplePlayer::noteOff (int slot, int note)
{
    for (auto& v : voices)
        if (v.active && ! v.oneShot && v.slot == slot && v.note == note) v.releasing = true;
}

void SamplePlayer::render (juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    const int outCh = buffer.getNumChannels();
    const float releaseStep = (float) (1.0 / (0.005 * sr));   // 5 ms: el sample dura lo que la nota (sin clic)
    for (auto& v : voices)
    {
        if (! v.active) continue;
        const auto& a = v.sample->audio;
        const int len = a.getNumSamples();
        const int inCh = a.getNumChannels();
        for (int i = 0; i < numSamples; ++i)
        {
            const int idx = (int) v.pos;
            if (idx + 1 >= len) { v.active = false; break; }
            if (v.releasing)
            {
                v.env -= releaseStep;
                if (v.env <= 0.0f) { v.active = false; break; }
            }
            const float frac = (float) (v.pos - idx);
            for (int ch = 0; ch < outCh; ++ch)
            {
                const float* src = a.getReadPointer (juce::jmin (ch, inCh - 1));
                const float s = src[idx] + (src[idx + 1] - src[idx]) * frac;
                buffer.addSample (ch, start + i, s * v.gain * v.env);
            }
            v.pos += v.step;
        }
    }
}
