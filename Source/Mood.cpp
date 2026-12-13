#include "Mood.h"
#include "Rhythm.h"
#include "Description.h"
#include "Style.h"

namespace Mood
{
const juce::String& randomName()
{
    static const juce::String n ("Al azar");
    return n;
}

const std::vector<Profile>& all() { return Style::moods(); }   // Resources/estilos/emociones.json

const Profile* find (const juce::String& name)
{
    if (name.isEmpty()) return nullptr;
    for (auto& p : all()) if (p.name.equalsIgnoreCase (name)) return &p;
    return nullptr;
}

juce::StringArray namesFor (const juce::String& style)
{
    const auto& own = Style::find (style).moods;
    if (! own.isEmpty()) return own;
    juce::StringArray every;
    for (auto& p : all()) every.add (p.name);
    return every;
}

juce::StringArray energyNames() { return { U ("Según emoción"), "Baja", "Media", "Alta", U ("Máxima") }; }
juce::StringArray varyNames() { return { "No", "Un poco", "Mucho" }; }

juce::String Resolved::label() const
{
    juce::StringArray parts;
    if (mood.isNotEmpty()) parts.add (mood);
    parts.addArray (picks);
    return parts.joinIntoString (U (" · "));
}

namespace
{
    // Valores que encajan en cada género (para "Variar estilo"), del archivo del género. Vacío = sin variar esa parte.
    const Style::Variety& varietyFor (const juce::String& style) { return Style::find (style).variety; }

    // Generador propio de cada decisión (por semilla y número de casilla): así cada sorteo no depende
    // de los demás y rehacer una pista da lo mismo.
    juce::Random slotRandom (juce::int64 seed, int slot)
    {
        return juce::Random (seed ^ (juce::int64) (0xD1B54A32D192ED03ull * (juce::uint64) (slot + 1)));
    }

    int pickFrom (const std::vector<int>& v, juce::Random r) { return v.empty() ? -1 : v[(size_t) r.nextInt ((int) v.size())]; }

    std::vector<int> intersect (const std::vector<int>& a, const std::vector<int>& b)
    {
        std::vector<int> r;
        for (auto x : a) if (std::find (b.begin(), b.end(), x) != b.end()) r.push_back (x);
        return r;
    }

    int groupingValue (const juce::String& prefix)
    {
        const auto& values = RhythmOptions::common()[(size_t) RGrouping].values;
        for (int i = 1; i < values.size(); ++i)
            if (values[i].startsWith (prefix)) return i;
        return 0;
    }

    juce::String lower (const juce::String& s) { return s.toLowerCase(); }
}

Resolved resolve (const SongSettings& in, juce::int64 seed, const juce::String& forcedMood)
{
    Resolved r;
    r.settings = in;
    auto& s = r.settings;

    // 1. La descripción (palabras clave), solo donde no se eligió nada a mano.
    Description::applyToCopy (s);

    // 1b. Densidad y octava propias del género, donde nadie las cambió.
    Style::applyLevels (s);

    // 2. Emoción.
    juce::String mood = s.mood;
    if (mood == randomName() && forcedMood.isNotEmpty()) mood = forcedMood;
    else if (mood == randomName())
    {
        const auto names = namesFor (s.style);
        mood = names.isEmpty() ? juce::String() : names[slotRandom (seed, 1).nextInt (names.size())];
    }
    const Profile* p = find (mood);
    r.mood = p != nullptr ? p->name : juce::String();
    s.mood = r.mood;

    const auto& variety = varietyFor (s.style);
    const int vary = juce::jlimit (0, 2, s.vary);
    auto& bass = s.instruments[(size_t) Instrument::Bass];
    auto& lead = s.instruments[(size_t) Instrument::Lead];
    auto& chords = s.instruments[(size_t) Instrument::Chords];
    auto& pluck = s.instruments[(size_t) Instrument::Pluck];
    auto& synth = s.instruments[(size_t) Instrument::Synth];

    // Movimiento / estilo: la emoción elige entre los que encajan en el género; "Variar" sortea entre todos los del género.
    auto choose = [&r, seed, vary] (int& option, const std::vector<int>& genre, const std::vector<int>* moodPrefs, int slot,
                                     const juce::StringArray& names, const juce::String& what, bool enabled)
    {
        if (option != 0 || ! enabled) return;
        std::vector<int> pool;
        if (moodPrefs != nullptr && ! moodPrefs->empty()) pool = intersect (*moodPrefs, genre);
        if (pool.empty() && vary >= 1) pool = genre;
        if (pool.size() < 1) return;
        const int v = pickFrom (pool, slotRandom (seed, slot));
        if (v < 0 || v + 1 >= names.size()) return;
        option = v + 1;
        if (pool.size() > 1 || vary >= 1) r.picks.add (what + " " + lower (names[v + 1]));
    };
    choose (bass.optionB, variety.bass, p != nullptr ? &p->bassMoves : nullptr, 10, infoFor (Instrument::Bass).optionB, "bajo", bass.enabled);
    choose (lead.optionB, variety.lead, p != nullptr ? &p->leadStyles : nullptr, 11, infoFor (Instrument::Lead).optionB, "lead", lead.enabled);
    choose (chords.optionB, variety.chords, p != nullptr ? &p->chordRhythms : nullptr, 12, infoFor (Instrument::Chords).optionB, "acordes", chords.enabled);
    if (vary >= 1)
    {
        choose (pluck.optionA, variety.pluck, nullptr, 13, infoFor (Instrument::Pluck).optionA, "pluck", pluck.enabled);
        choose (synth.optionA, variety.synth, nullptr, 14, infoFor (Instrument::Synth).optionA, "synth", synth.enabled);
    }

    // Extras del lead y opciones comunes que marca la emoción.
    if (p != nullptr)
    {
        if (p->leadContour > 0 && lead.extra[0] == 0) lead.extra[0] = p->leadContour;
        if (p->leadIntervals > 0 && lead.extra[1] == 0) lead.extra[1] = p->leadIntervals;
        for (auto& info : allInstruments())
        {
            if (info.type == Instrument::Drums) continue;
            auto& c = s.instruments[(size_t) info.type];
            if (p->dynamics > 0 && c.rhythm[RDynamics] == 0) c.rhythm[RDynamics] = p->dynamics;
            if (p->humanize > 0 && c.rhythm[RHumanize] == 0) c.rhythm[RHumanize] = p->humanize;
        }
        if (p->openHat > 0)
        {
            const int oh = DrumMap::indexForNote (46);   // open hat
            if (oh >= 0)
            {
                auto& pc = s.pieces[(size_t) oh];
                if (pc.extra[0] == 0 && RhythmOptions::effectiveExtra (s, Instrument::Drums, oh, 0) == 1) pc.extra[0] = p->openHat;
            }
        }
        for (auto& pc : s.pieces)
        {
            if (p->dynamics > 0 && pc.rhythm[RDynamics] == 0) pc.rhythm[RDynamics] = p->dynamics;
            if (p->humanize > 0 && pc.rhythm[RHumanize] == 0) pc.rhythm[RHumanize] = p->humanize;
        }
    }

    // "Mucho": también los extras de "Más" que el género deja libres y, a veces, la agrupación de la melodía.
    if (vary >= 2)
    {
        auto neutralExtra = [&s] (Instrument t, int piece, int option)
        {
            const auto& vals = (t == Instrument::Drums && piece >= 0) ? s.pieces[(size_t) piece].extra : s.instruments[(size_t) t].extra;
            return vals[(size_t) option] == 0 && RhythmOptions::effectiveExtra (s, t, piece, option) == 1;
        };
        auto randomExtra = [&] (Instrument t, int option, const std::vector<int>& values, int slot, const juce::String& what)
        {
            if (! s.instruments[(size_t) t].enabled || ! neutralExtra (t, -1, option)) return;
            const int v = pickFrom (values, slotRandom (seed, slot));
            s.instruments[(size_t) t].extra[(size_t) option] = v;
            const auto& list = RhythmOptions::extrasForInstrument (t);
            if (v > 1 && option < (int) list.size()) r.picks.add (what + " " + lower (list[(size_t) option].values[v]));
        };
        randomExtra (Instrument::Lead, 0, { 1, 2, 3, 4, 5 }, 20, "lead");
        randomExtra (Instrument::Lead, 1, { 1, 2, 3 }, 21, "lead");
        randomExtra (Instrument::Lead, 2, { 1, 2, 3, 4 }, 22, "lead");
        randomExtra (Instrument::Bass, 3, { 1, 1, 3 }, 23, "bajo");
        randomExtra (Instrument::Bass, 0, { 1, 1, 2 }, 24, "bajo");
        randomExtra (Instrument::Pluck, 0, { 1, 2, 3, 4, 5 }, 25, "pluck");
        randomExtra (Instrument::Chords, 0, { 1, 1, 2 }, 26, "acordes");
        randomExtra (Instrument::Pad, 0, { 1, 2, 3 }, 27, "pad");

        // Frase de las melodías.
        int slot = 30;
        for (auto t : { Instrument::Lead, Instrument::Pluck, Instrument::Synth })
        {
            auto& c = s.instruments[(size_t) t];
            ++slot;
            if (! c.enabled || c.rhythm[RPhrase] != 0 || RhythmOptions::effectiveRhythm (s, t, -1, RPhrase) != 1) continue;
            c.rhythm[RPhrase] = pickFrom ({ 1, 1, 3, 4, 5, 6 }, slotRandom (seed, slot));
        }
        // Agrupación: una de cada tres veces, en la pista melódica principal.
        for (auto t : { Instrument::Lead, Instrument::Synth, Instrument::Pluck })
        {
            auto& c = s.instruments[(size_t) t];
            if (! c.enabled) continue;
            auto rr = slotRandom (seed, 40);
            if (c.rhythm[RGrouping] == 0 && ! variety.groupings.isEmpty() && rr.nextInt (3) == 0)
            {
                const int g = groupingValue (variety.groupings[rr.nextInt (variety.groupings.size())]);
                if (g > 0)
                {
                    c.rhythm[RGrouping] = g;
                    r.picks.add (lower (infoFor (t).label) + " " + lower (RhythmOptions::common()[(size_t) RGrouping].values[g]).upToFirstOccurrenceOf (" (", false, false));
                }
            }
            break;
        }
        // Percusión: fantasmas, crash y fills donde el género no dice nada.
        for (int i = 0; i < DrumMap::kNumPieces; ++i)
        {
            auto& pc = s.pieces[(size_t) i];
            if (! pc.enabled) continue;
            const juce::String id (DrumMap::all()[(size_t) i].id);
            auto rr = slotRandom (seed, 50 + i);
            if ((id == "snare" || id == "hat") && pc.rhythm[RGhosts] == 0 && RhythmOptions::effectiveRhythm (s, Instrument::Drums, i, RGhosts) == 1)
                pc.rhythm[RGhosts] = rr.nextInt (3) == 0 ? 2 : 1;
            if (id == "cymbal" && neutralExtra (Instrument::Drums, i, 0)) pc.extra[0] = pickFrom ({ 1, 3, 4 }, rr);
            if (id == "tom" && neutralExtra (Instrument::Drums, i, 0)) pc.extra[0] = pickFrom ({ 1, 2 }, rr);
            if (id == "open_hat" && neutralExtra (Instrument::Drums, i, 0)) pc.extra[0] = pickFrom ({ 1, 2, 3 }, rr);
        }
    }

    // 3. Energía: la elegida o la de la emoción. Cambia la densidad (sin tocar las pistas fijadas) y, en los extremos, la fuerza.
    static const int energyShift[] = { 0, -2, 0, 1, 2 };
    const int energy = s.energy > 0 ? energyShift[juce::jlimit (0, 4, s.energy)] : (p != nullptr ? p->energy : 0);
    if (energy != 0)
    {
        const float delta = 0.08f * (float) energy;
        for (auto& c : s.instruments) if (! c.locked) c.density = juce::jlimit (0.05f, 1.0f, c.density + delta);
        for (auto& pc : s.pieces) if (! pc.locked && pc.enabled) pc.density = juce::jlimit (0.05f, 1.0f, pc.density + delta);
        const int dyn = energy >= 2 ? 5 : energy <= -2 ? 3 : 0;
        if (dyn > 0)
        {
            for (auto& c : s.instruments) if (c.rhythm[RDynamics] == 0) c.rhythm[RDynamics] = dyn;
            for (auto& pc : s.pieces) if (pc.rhythm[RDynamics] == 0) pc.rhythm[RDynamics] = dyn;
        }
        if (s.energy > 0) r.picks.add (U ("energía ") + lower (energyNames()[s.energy]));
    }
    return r;
}

juce::StringArray plan (const SongSettings& s, int count, juce::Random& rng)
{
    juce::StringArray out;
    if (s.mood != randomName())
    {
        for (int i = 0; i < count; ++i) out.add ({});
        return out;
    }
    auto names = namesFor (s.style);
    for (int i = 0; i < count; ++i)
    {
        if (i % juce::jmax (1, names.size()) == 0)
            for (int k = names.size() - 1; k > 0; --k) names.getReference (k).swapWith (names.getReference (rng.nextInt (k + 1)));
        out.add (names.isEmpty() ? juce::String() : names[i % names.size()]);
    }
    return out;
}

Theory::Progression progression (const SongSettings& s, const juce::String& mood, juce::Random& rng)
{
    auto parsed = Theory::parse (s.chordsText, s.bars);
    if (! parsed.empty()) return parsed;
    const Profile* p = find (mood);
    if (p == nullptr) return Style::automaticProgression (s, rng);
    const auto& pool = Theory::scales()[(size_t) s.key.scale].minorHarmony ? p->minorProgs : p->majorProgs;
    if (pool.empty()) return Style::automaticProgression (s, rng);
    return Theory::fromDegrees (s.key, pool[(size_t) rng.nextInt ((int) pool.size())], s.bars);
}
}
