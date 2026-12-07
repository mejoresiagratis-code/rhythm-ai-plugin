#include "Tweaks.h"
#include <algorithm>
#include <map>

namespace LiveTweaks
{
const juce::StringArray& densityLabels()
{
    static const juce::StringArray l { "Muy ligera", "Ligera", "Original", "Densa", "Muy densa" };
    return l;
}

const std::vector<float>& swingValues()
{
    static const std::vector<float> v { 0.0f, 0.08f, 0.16f, 0.25f, 0.33f, 0.5f };
    return v;
}

const juce::StringArray& swingLabels()
{
    static const juce::StringArray l { "Original", "Recto", "8%", "16%", "25%", "33%", "50%" };
    return l;
}

namespace
{
    float positionWeight (int step)
    {
        if (step % kStepsPerBar == 0) return 4.0f;
        if (step % kStepsPerBeat == 0) return 2.0f;
        if (step % (2 * kSixteenth) == 0) return 1.0f;
        return 0.0f;
    }

    // Quita una parte de las notas, empezando por las de posiciones débiles y poca fuerza.
    Track thin (const Track& t, int shift, juce::Random& rng)
    {
        const float fraction = shift == -1 ? 0.3f : 0.55f;
        Track out = t;
        out.notes.clear();

        // Agrupa por "voz": en percusión cada pieza; en melódicos cada golpe (los acordes van juntos).
        std::map<int, std::vector<Note>> groups;
        if (t.type == Instrument::Drums)
            for (auto& n : t.notes) groups[n.pitch].push_back (n);
        else
            groups[0] = t.notes;

        for (auto& [key, notes] : groups)
        {
            const bool drums = t.type == Instrument::Drums;
            if (drums && (key == DrumMap::kRiserNote || key == 49))   // riser y platos: se dejan
            {
                out.notes.insert (out.notes.end(), notes.begin(), notes.end());
                continue;
            }
            const bool protectBeats = drums && (key == 36 || key == 38 || key == 39);

            // Golpes (pasos) distintos de esta voz.
            std::vector<int> steps;
            for (auto& n : notes) if (std::find (steps.begin(), steps.end(), n.step) == steps.end()) steps.push_back (n.step);
            std::sort (steps.begin(), steps.end());

            std::vector<std::pair<float, int>> scored;
            for (auto s : steps)
            {
                int vel = 0;
                for (auto& n : notes) if (n.step == s) vel = juce::jmax (vel, n.velocity);
                const bool protectedHit = s == steps.front() || (protectBeats && s % kStepsPerBeat == 0) || (! drums && s % kStepsPerBar == 0);
                const float score = protectedHit ? 100.0f : positionWeight (s) + vel / 127.0f + rng.nextFloat() * 0.8f;
                scored.push_back ({ score, s });
            }
            std::sort (scored.begin(), scored.end());
            const int removable = (int) std::count_if (scored.begin(), scored.end(), [] (auto& p) { return p.first < 100.0f; });
            const int toRemove = juce::jmin (removable, juce::roundToInt (fraction * (float) steps.size()));

            std::vector<int> removed;
            for (int i = 0; i < toRemove; ++i) removed.push_back (scored[(size_t) i].second);
            for (auto& n : notes)
                if (std::find (removed.begin(), removed.end(), n.step) == removed.end())
                    out.notes.push_back (n);
        }
        return out;
    }

    bool occupied (const std::vector<Note>& notes, int step, int pitch)
    {
        for (auto& n : notes) if (n.pitch == pitch && step >= n.step && step < n.step + juce::jmax (1, n.length)) return true;
        return false;
    }

    Track thickenDrums (const Track& t, int shift, int totalSteps, juce::Random& rng)
    {
        Track out = t;
        std::vector<int> present;
        for (auto& n : t.notes) if (std::find (present.begin(), present.end(), n.pitch) == present.end()) present.push_back (n.pitch);

        for (auto pitch : present)
        {
            if (pitch == DrumMap::kRiserNote || pitch == 49) continue;
            const bool hats = pitch == 42 || pitch == 70;          // hat cerrado y shaker: rellenan semicorcheas
            const bool kick = pitch == 36;
            const float p = hats ? (shift == 1 ? 0.45f : 0.9f)
                                 : (shift == 1 ? 0.08f : 0.18f);
            for (int s = 0; s < totalSteps; s += kSixteenth)
            {
                if (occupied (out.notes, s, pitch)) continue;
                if (kick && isSwungStep (s)) continue;                  // kick extra solo en corcheas
                if (rng.nextFloat() >= p) continue;
                const int vel = hats ? 55 + rng.nextInt (25) : (kick ? 80 + rng.nextInt (20) : 40 + rng.nextInt (25));  // golpes fantasma
                out.notes.push_back ({ s, kSixteenth, pitch, vel });
            }
        }
        return out;
    }

    Track thickenMelodic (const Track& t, int shift, int totalSteps, juce::Random& rng)
    {
        Track out = t;
        out.notes.clear();

        // 1) Divide las notas largas en dos golpes (misma altura: nunca sale de la escala).
        const int minLen = (shift == 1 ? 4 : 2) * kSixteenth;
        for (auto& n : t.notes)
        {
            if (n.length >= minLen && t.type != Instrument::Pad)
            {
                const int first = n.length / 2;
                out.notes.push_back ({ n.step, first, n.pitch, n.velocity });
                out.notes.push_back ({ n.step + first, n.length - first, n.pitch, juce::jmax (30, (int) (n.velocity * 0.85f)) });
            }
            else
                out.notes.push_back (n);
        }

        // 2) Bajo, lead, pluck y synth: repeticiones en corcheas libres tras una nota.
        if (t.type == Instrument::Bass || t.type == Instrument::Lead || t.type == Instrument::Pluck || t.type == Instrument::Synth)
        {
            const float p = shift == 1 ? 0.25f : 0.5f;
            auto busy = [&] (int s) { for (auto& n : out.notes) if (s >= n.step && s < n.step + juce::jmax (1, n.length)) return true; return false; };
            std::vector<Note> extra;
            for (int s = 2 * kSixteenth; s < totalSteps; s += 2 * kSixteenth)
            {
                if (busy (s)) continue;
                const Note* prev = nullptr;
                for (auto& n : out.notes) if (n.step < s && (prev == nullptr || n.step > prev->step)) prev = &n;
                if (prev == nullptr || s - prev->step > 4 * kSixteenth || rng.nextFloat() >= p) continue;
                extra.push_back ({ s, kSixteenth, prev->pitch, juce::jmax (30, (int) (prev->velocity * 0.8f)) });
            }
            out.notes.insert (out.notes.end(), extra.begin(), extra.end());
        }
        return out;
    }
}

Track applyDensity (const Track& t, int shift, int totalSteps, juce::int64 seed)
{
    shift = juce::jlimit (-2, 2, shift);
    if (shift == 0 || t.notes.empty()) return t;
    juce::Random rng (seed);
    Track out = shift < 0 ? thin (t, shift, rng)
              : (t.type == Instrument::Drums ? thickenDrums (t, shift, totalSteps, rng)
                                             : thickenMelodic (t, shift, totalSteps, rng));
    std::sort (out.notes.begin(), out.notes.end(), [] (const Note& a, const Note& b)
               { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    return out;
}

Variation apply (const Variation& original)
{
    Variation v = original;
    if (juce::isPositiveAndBelow (original.liveSwing, (int) swingValues().size()))
        v.swing = swingValues()[(size_t) original.liveSwing];

    const auto baseSeed = (juce::int64) (original.name + original.description).hashCode64();
    bool perPiece = false;
    for (auto d : original.livePieceDensity) perPiece |= d != 0;
    for (auto& t : v.tracks)
    {
        const int shift = original.liveDensity[(size_t) t.type];
        if (t.type == Instrument::Drums && perPiece)
        {
            // Cada pieza con su densidad: la de toda la percusión más la suya.
            Track out { t.type, {}, t.fromAI };
            for (int p = -1; p < DrumMap::kNumPieces; ++p)
            {
                Track part { t.type, {}, t.fromAI };
                for (auto& n : t.notes)
                    if ((p < 0 && DrumMap::indexForNote (n.pitch) < 0) || (p >= 0 && n.pitch == DrumMap::all()[(size_t) p].note))
                        part.notes.push_back (n);
                if (part.notes.empty()) continue;
                const int s = juce::jlimit (-2, 2, shift + (p >= 0 ? original.livePieceDensity[(size_t) p] : 0));
                auto done = applyDensity (part, s, v.totalSteps(), baseSeed + (p + 2) * 31337 + s * 104729);
                out.notes.insert (out.notes.end(), done.notes.begin(), done.notes.end());
            }
            std::sort (out.notes.begin(), out.notes.end(), [] (const Note& a, const Note& b)
                       { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
            t = std::move (out);
            continue;
        }
        t = applyDensity (t, shift, v.totalSteps(), baseSeed + (juce::int64) t.type * 7919 + shift * 104729);
    }
    return v;
}
}
