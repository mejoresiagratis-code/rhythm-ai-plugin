#include "Theory.h"
#include <numeric>

namespace Theory
{
const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s {
        { "Mayor",              { 0, 2, 4, 5, 7, 9, 11 }, false },
        { "Menor",              { 0, 2, 3, 5, 7, 8, 10 }, true },
        { U ("Dórica"),             { 0, 2, 3, 5, 7, 9, 10 }, true },
        { "Frigia",             { 0, 1, 3, 5, 7, 8, 10 }, true },
        { "Lidia",              { 0, 2, 4, 6, 7, 9, 11 }, false },
        { "Mixolidia",          { 0, 2, 4, 5, 7, 9, 10 }, false },
        { U ("Menor armónica"),     { 0, 2, 3, 5, 7, 8, 11 }, true },
        { U ("Pentatónica menor"),  { 0, 3, 5, 7, 10 }, true },
        { U ("Pentatónica mayor"),  { 0, 2, 4, 7, 9 }, false },
    };
    return s;
}

juce::StringArray rootNames() { return { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" }; }

juce::StringArray scaleNames()
{
    juce::StringArray a;
    for (auto& s : scales()) a.add (s.name);
    return a;
}

juce::String Key::toString() const { return rootNames()[root] + " " + juce::String (scales()[(size_t) scale].name).toLowerCase(); }

bool Key::contains (int pitch) const
{
    const int pc = ((pitch - root) % 12 + 12) % 12;
    return std::find (intervals().begin(), intervals().end(), pc) != intervals().end();
}

std::vector<int> Chord::pitchClasses() const
{
    std::vector<int> r;
    for (auto i : intervals) r.push_back ((root + i) % 12);
    return r;
}

namespace
{
    const char* const englishNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // Devuelve la clase de altura y cuántos caracteres ocupa la raíz.
    bool parseRoot (const juce::String& s, int& pc, int& used)
    {
        static const std::vector<std::pair<juce::String, int>> spanish {
            { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "sol", 7 }, { "la", 9 }, { "si", 11 } };
        auto lower = s.toLowerCase();
        used = 0;
        for (auto& sp : spanish)
            if (lower.startsWith (sp.first)) { pc = sp.second; used = sp.first.length(); break; }

        if (used == 0)
        {
            static const juce::String letters ("CDEFGAB");
            static const int pcs[] = { 0, 2, 4, 5, 7, 9, 11 };
            auto idx = letters.indexOfChar (juce::CharacterFunctions::toUpperCase (s[0]));
            if (idx < 0) return false;
            pc = pcs[idx];
            used = 1;
        }
        if (s[used] == '#') { pc = (pc + 1) % 12; ++used; }
        else if (s[used] == 'b') { pc = (pc + 11) % 12; ++used; }
        return true;
    }

    std::vector<int> qualityIntervals (const juce::String& q)
    {
        if (q.startsWith ("maj7") || q.startsWith ("M7")) return { 0, 4, 7, 11 };
        if (q.startsWith ("m7b5")) return { 0, 3, 6, 10 };
        if (q.startsWith ("m7") || q.startsWith ("min7")) return { 0, 3, 7, 10 };
        if (q.startsWith ("m9")) return { 0, 3, 7, 10, 14 };
        if (q.startsWith ("dim") || q.startsWith (U ("°"))) return { 0, 3, 6 };
        if (q.startsWith ("aug") || q.startsWith ("+")) return { 0, 4, 8 };
        if (q.startsWith ("sus2")) return { 0, 2, 7 };
        if (q.startsWith ("sus")) return { 0, 5, 7 };
        if (q.startsWith ("m") || q.startsWith ("min") || q.startsWith ("-")) return { 0, 3, 7 };
        if (q.startsWith ("7")) return { 0, 4, 7, 10 };
        if (q.startsWith ("9")) return { 0, 4, 7, 10, 14 };
        return { 0, 4, 7 };
    }

    juce::String symbolFor (int root, const std::vector<int>& iv)
    {
        juce::String s (englishNames[root]);
        const bool minor = iv.size() > 1 && iv[1] == 3;
        const bool dim = minor && iv.size() > 2 && iv[2] == 6;
        if (dim) return s + "dim";
        if (minor) s << "m";
        if (iv.size() > 3) s << (iv[3] == 11 ? "maj7" : "7");
        return s;
    }

    void distribute (Progression& p, int bars)
    {
        if (p.empty()) return;
        const int total = bars * 16;
        const int each = juce::jmax (4, total / (int) p.size());
        for (size_t i = 0; i < p.size(); ++i)
        {
            p[i].start = (int) i * each;
            p[i].length = (i + 1 == p.size()) ? total - p[i].start : each;
        }
        p.erase (std::remove_if (p.begin(), p.end(), [total] (const Chord& c) { return c.start >= total; }), p.end());
    }
}

Progression parse (const juce::String& text, int bars)
{
    Progression p;
    auto tokens = juce::StringArray::fromTokens (text.replace ("-", " ").replace (",", " ").replace ("|", " "), " ", "");
    tokens.removeEmptyStrings();
    for (auto& tok : tokens)
    {
        int pc = 0, used = 0;
        if (! parseRoot (tok, pc, used)) return {};
        Chord c;
        c.root = pc;
        c.intervals = qualityIntervals (tok.substring (used));
        c.symbol = tok;
        p.push_back (c);
    }
    // Con más de 8 compases, los acordes escritos duran lo mismo que en 8: se repiten.
    if (bars > 8 && ! p.empty())
    {
        const auto copy = p;
        for (int i = 1; i < bars / 8; ++i) p.insert (p.end(), copy.begin(), copy.end());
    }
    distribute (p, bars);
    return p;
}

Progression automatic (const Key& key, int bars, juce::Random& rng)
{
    static const std::vector<std::vector<int>> minorProgs { { 0, 5, 2, 6 }, { 0, 3, 4, 0 }, { 0, 5, 3, 4 }, { 0, 6, 5, 6 }, { 0, 3, 6, 2 }, { 0, 0, 5, 4 } };
    static const std::vector<std::vector<int>> majorProgs { { 0, 4, 5, 3 }, { 0, 5, 3, 4 }, { 1, 4, 0, 0 }, { 0, 3, 0, 4 }, { 5, 3, 0, 4 }, { 0, 2, 3, 4 } };
    const auto& options = scales()[(size_t) key.scale].minorHarmony ? minorProgs : majorProgs;
    return fromDegrees (key, options[(size_t) rng.nextInt ((int) options.size())], bars);
}

Progression varied (const Key& key, std::vector<int> degrees, int bars, juce::Random& rng)
{
    const float r = rng.nextFloat();
    bool borrow = false;
    const int n = (int) degrees.size();
    if (n >= 3 && r >= 0.4f && r < 0.6f)
        std::rotate (degrees.begin(), degrees.begin() + 1 + rng.nextInt (n - 1), degrees.end());
    else if (n >= 4 && r >= 0.6f && r < 0.8f && degrees[1] != degrees[2])
        std::swap (degrees[1], degrees[2]);
    else if (n >= 3 && r >= 0.8f && degrees[(size_t) n - 2] != 4 && degrees[0] != 4)
    {
        degrees[(size_t) n - 1] = 4;
        borrow = scales()[(size_t) key.scale].minorHarmony;
    }
    auto p = fromDegrees (key, degrees, bars);
    if (borrow)
        for (auto& c : p)
            if (c.root == (key.root + 7) % 12 && c.intervals.size() >= 2 && c.intervals[1] == 3)
            {
                c.intervals[1] = 4;
                c.symbol = symbolFor (c.root, c.intervals);
            }
    return p;
}

Progression fromDegrees (const Key& key, std::vector<int> degrees, int bars)
{
    const auto& sc = scales()[(size_t) key.scale];
    std::vector<int> seven = sc.intervals.size() == 7 ? sc.intervals
                           : (sc.minorHarmony ? std::vector<int> { 0, 2, 3, 5, 7, 8, 10 } : std::vector<int> { 0, 2, 4, 5, 7, 9, 11 });
    if (degrees.empty()) degrees = { 0 };
    if (bars == 1 && degrees.size() > 2) degrees.resize (2);
    // 8 compases: la progresión dos veces. 16 y 32: se repite para mantener el mismo ritmo armónico que en 8.
    if (bars >= 8)
    {
        const auto copy = degrees;
        const int times = juce::jmax (2, (bars / 8) * 2);
        for (int i = 1; i < times; ++i) degrees.insert (degrees.end(), copy.begin(), copy.end());
    }

    Progression p;
    for (auto d : degrees)
    {
        d = ((d % 7) + 7) % 7;
        Chord c;
        c.root = (key.root + seven[(size_t) d]) % 12;
        auto third = (seven[(size_t) (d + 2) % 7] - seven[(size_t) d] + 12) % 12;
        auto fifth = (seven[(size_t) (d + 4) % 7] - seven[(size_t) d] + 12) % 12;
        c.intervals = { 0, third, fifth };
        c.symbol = symbolFor (c.root, c.intervals);
        p.push_back (c);
    }
    distribute (p, bars);
    return p;
}

juce::String toText (const Progression& p)
{
    juce::StringArray s;
    for (auto& c : p) s.add (c.symbol);
    return s.joinIntoString (" ");
}

const Chord& chordAt (const Progression& p, int step)
{
    jassert (! p.empty());
    for (auto& c : p)
        if (step >= c.start && step < c.start + c.length) return c;
    return p.back();
}

int snapToScale (int pitch, const Key& key)
{
    for (int d = 0; d < 6; ++d)
    {
        if (key.contains (pitch - d)) return pitch - d;   // prefiere bajar (suena más natural en melodías)
        if (key.contains (pitch + d)) return pitch + d;
    }
    return pitch;
}

int fitRange (int pitch, int low, int high)
{
    while (pitch < low && pitch + 12 <= 127) pitch += 12;
    while (pitch > high && pitch - 12 >= 0) pitch -= 12;
    return juce::jlimit (0, 127, pitch);
}

int nearestChordTone (int pitch, const Chord& chord)
{
    int best = pitch, bestDist = 99;
    for (auto pc : chord.pitchClasses())
        for (int oct = -1; oct <= 1; ++oct)
        {
            int cand = (pitch / 12 + oct) * 12 + pc;
            if (std::abs (cand - pitch) < bestDist) { bestDist = std::abs (cand - pitch); best = cand; }
        }
    return best;
}

std::vector<int> voicing (const Chord& chord, int notes, int low, int high, const std::vector<int>& previous)
{
    auto pcs = chord.pitchClasses();
    while ((int) pcs.size() < notes) pcs.push_back (pcs[(size_t) ((int) pcs.size() - 3) % pcs.size()]);

    // Centro del voicing: cerca del anterior para que las voces se muevan poco.
    int centre = (low + high) / 2;
    if (! previous.empty())
        centre = (int) std::accumulate (previous.begin(), previous.end(), 0) / (int) previous.size();

    std::vector<int> result;
    int base = fitRange (centre - 5, low, high - 7);
    for (int i = 0; i < notes; ++i)
    {
        int pc = pcs[(size_t) i];
        int p = (base / 12) * 12 + pc;
        while (p < base) p += 12;
        if (! result.empty()) while (p <= result.back()) p += 12;
        result.push_back (fitRange (p, low, high));
    }
    std::sort (result.begin(), result.end());
    result.erase (std::unique (result.begin(), result.end()), result.end());
    return result;
}
}
