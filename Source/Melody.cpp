#include "Melody.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace Melody
{
namespace
{
    constexpr int kBar = kStepsPerBar, kBeat = kStepsPerBeat, k16 = kSixteenth;

    void sortNotes (std::vector<Note>& n)
    {
        std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    }

    std::vector<int> pcsOf (const Theory::Chord& c)
    {
        std::vector<int> r;
        for (auto i : c.intervals) r.push_back (((c.root + i) % 12 + 12) % 12);
        return r;
    }

    bool has (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); }
    int pcOf (int pitch) { return ((pitch % 12) + 12) % 12; }

    const Theory::Chord& chordAt (const Analysis& a, int fineStep)
    {
        return Theory::chordAt (a.chords, (fineStep % juce::jmax (1, (int) a.chords.size() * kBar)) / k16);
    }

    juce::String chordSymbol (int root, bool minor)
    {
        static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[pcOf (root)]) + (minor ? "m" : "");
    }

    // La nota más aguda de cada golpe (la "voz de arriba").
    std::vector<Note> topVoice (const std::vector<Note>& notes)
    {
        std::map<int, Note> top;
        for (auto& n : notes)
        {
            auto it = top.find (n.step);
            if (it == top.end() || n.pitch > it->second.pitch) top[n.step] = n;
        }
        std::vector<Note> r;
        for (auto& e : top) r.push_back (e.second);
        return r;
    }

    // Repite unas notas (de 'length' pasos) hasta llenar [from, from + span).
    std::vector<Note> loop (const std::vector<Note>& notes, int length, int from, int span)
    {
        std::vector<Note> r;
        if (length <= 0) return r;
        for (int o = 0; o < span; o += length)
            for (auto n : notes)
            {
                if (n.step + o >= span) continue;
                n.step += from + o;
                n.length = juce::jmin (n.length, from + span - n.step);
                if (n.length > 0) r.push_back (n);
            }
        return r;
    }

    int scaleStep (int pitch, int steps, const Theory::Key& key)
    {
        int p = Theory::snapToScale (pitch, key);
        const int dir = steps > 0 ? 1 : -1;
        for (int i = 0; i < std::abs (steps); ++i) { p += dir; while (! key.contains (p)) p += dir; }
        return p;
    }

    int nearestPc (int pitch, int pc)
    {
        int best = pitch, bestDist = 99;
        for (int p = pitch - 6; p <= pitch + 6; ++p)
            if (pcOf (p) == pc && std::abs (p - pitch) < bestDist) { best = p; bestDist = std::abs (p - pitch); }
        return best;
    }

    Variation make (const Source& src, const Analysis& a, const juce::String& name, const juce::String& description, int bars)
    {
        Variation v;
        v.name = name;
        v.description = description;
        v.bars = juce::jlimit (1, 64, bars);
        v.key = a.key.toString();
        v.chords = Theory::toText (a.chords);
        juce::ignoreUnused (src);
        return v;
    }

    // --------------------------------------------------------------- transformaciones

    std::vector<Note> humanize (const std::vector<Note>& notes, juce::Random& rng, int total)
    {
        std::vector<Note> r;
        for (auto n : notes)
        {
            const int pos = n.step % kBar;
            int vel = pos % kBeat == 0 ? (pos == 0 ? 112 : 102) : (pos % (kBeat / 2) == 0 ? 90 : 80);
            n.velocity = juce::jlimit (30, 127, vel + rng.nextInt (13) - 6);
            if (pos != 0 && rng.nextFloat() < 0.6f) n.step = juce::jlimit (0, total - 1, n.step + rng.nextInt (3) - 1);
            n.length = juce::jmax (2, (int) std::round (n.length * (0.88f + rng.nextFloat() * 0.17f)));
            r.push_back (n);
        }
        // Las notas que suenan juntas (octavas, acordes) se mueven juntas.
        sortNotes (r);
        return r;
    }

    std::vector<Note> applyCorrections (const std::vector<Note>& notes, const Analysis& a)
    {
        std::vector<Note> r = notes;
        for (auto& n : r)
            for (auto& c : a.corrections)
                if (c.step == n.step && c.from == pcOf (n.pitch)) n.pitch += ((c.to - c.from + 18) % 12) - 6;
        return r;
    }

    std::vector<Note> secondVoice (const std::vector<Note>& notes, const Analysis& a)
    {
        std::vector<Note> r = notes;
        for (auto& top : topVoice (notes))
        {
            const auto tones = pcsOf (chordAt (a, top.step));
            int best = -1;
            // Una tercera o sexta por debajo, mejor si es nota del acorde.
            for (int d = 3; d <= 9 && best < 0; ++d)
            {
                const int p = top.pitch - d;
                if (has (tones, pcOf (p)) && a.key.contains (p)) best = p;
            }
            if (best < 0) best = scaleStep (top.pitch, -2, a.key);
            const bool taken = std::any_of (notes.begin(), notes.end(), [&] (const Note& n) { return n.step == top.step && n.pitch == best; });
            if (! taken) r.push_back ({ top.step, top.length, best, juce::jmax (30, (int) (top.velocity * 0.8f)) });
        }
        sortNotes (r);
        return r;
    }

    std::vector<Note> chordPad (const Analysis& a, int fromBar, int bars, int velFrom, int velTo, int cutLastBeats = 0)
    {
        std::vector<Note> r;
        for (int b = 0; b < bars; ++b)
        {
            auto& c = a.chords[(size_t) (b % juce::jmax (1, (int) a.chords.size()))];
            const int vel = velFrom + (velTo - velFrom) * b / juce::jmax (1, bars - 1);
            int len = kBar;
            if (b == bars - 1) len -= cutLastBeats * kBeat;
            for (auto p : Theory::voicing (c, 4, 52, 76, {}))
                r.push_back ({ (fromBar + b) * kBar, len, p, vel });
        }
        return r;
    }

    std::vector<Note> slice (const std::vector<Note>& notes)
    {
        std::vector<Note> r;
        for (auto& n : notes)
        {
            if (n.length < 2 * k16) { r.push_back (n); continue; }
            float vel = (float) n.velocity;
            for (int st = n.step; st < n.step + n.length; st += k16)
            {
                r.push_back ({ st, juce::jmin (k16 - 1, n.step + n.length - st), n.pitch, juce::jmax (35, (int) vel) });
                vel *= 0.85f;
            }
        }
        return r;
    }

    // Repetición con final: A y luego A' con notas de paso, un mordente y final en la tónica.
    std::vector<Note> repeatWithEnding (const Source& src, const Analysis& a, juce::Random& rng)
    {
        const int len = src.bars * kBar;
        std::vector<Note> r = src.notes;
        std::vector<Note> second;
        for (auto n : src.notes) { n.step += len; second.push_back (n); }

        const int windowBars = src.bars >= 4 ? 2 : 1;
        const int from = 2 * len - windowBars * kBar;
        auto tops = topVoice (second);

        // Notas de paso entre saltos de tercera.
        std::vector<Note> extra;
        for (size_t i = 0; i + 1 < tops.size(); ++i)
        {
            auto& n = tops[i];
            auto& next = tops[i + 1];
            const int gap = next.step - n.step, jump = next.pitch - n.pitch;
            if (n.step < from || gap < kBeat / 2 || std::abs (jump) < 3 || std::abs (jump) > 4) continue;
            const int mid = n.step + gap / 2;
            for (auto& s : second) if (s.step == n.step) s.length = juce::jmin (s.length, gap / 2);
            extra.push_back ({ mid, gap - gap / 2, scaleStep (n.pitch, jump > 0 ? 1 : -1, a.key), juce::jmax (40, n.velocity - 10) });
        }
        second.insert (second.end(), extra.begin(), extra.end());

        // Mordente en la primera nota larga de la ventana.
        for (auto& t : tops)
            if (t.step >= from && t.length >= kBeat / 2)
            {
                const int upper = scaleStep (t.pitch, 1, a.key);
                for (auto& s : second)
                    if (s.step == t.step && s.pitch == t.pitch) { s.step += 2 * 3; s.length = juce::jmax (3, s.length - 6); }
                second.push_back ({ t.step, 3, t.pitch, t.velocity });
                second.push_back ({ t.step + 3, 3, upper, juce::jmax (40, t.velocity - 15) });
                break;
            }

        // Final: el último golpe pasa a la tónica y se sostiene hasta el final.
        if (! tops.empty())
        {
            const int lastStep = tops.back().step;
            std::vector<Note> group;
            for (auto& s : second) if (s.step == lastStep) group.push_back (s);
            second.erase (std::remove_if (second.begin(), second.end(), [&] (const Note& s) { return s.step >= lastStep; }), second.end());
            for (auto& g : group)
                second.push_back ({ lastStep, 2 * len - lastStep, nearestPc (g.pitch, a.key.root), juce::jmin (127, g.velocity + 8) });
        }
        juce::ignoreUnused (rng);
        r.insert (r.end(), second.begin(), second.end());
        sortNotes (r);
        r.erase (std::unique (r.begin(), r.end(), [] (const Note& x, const Note& y) { return x.step == y.step && x.pitch == y.pitch; }), r.end());
        return r;
    }

    // --------------------------------------------------------------- build + drop

    struct Arrangement { std::vector<Note> lead, chords, drums; int bars; };

    void build8 (Arrangement& out, const Source& src, const Analysis& a, int fromBar, float intensity)
    {
        const int o = fromBar * kBar;
        auto tops = topVoice (src.notes);
        const int loopLen = src.bars * kBar;

        // Lead: adelanto suave de la melodía (compases 1-4), semicorcheas que suben (5-7), escalada (8).
        auto preview = loop (tops, loopLen, o, 4 * kBar);
        for (auto& n : preview)
            n.velocity = (int) juce::jmap ((float) (n.step - o) / (4.0f * kBar), 50.0f + 25 * intensity, 80.0f + 10 * intensity);
        out.lead.insert (out.lead.end(), preview.begin(), preview.end());

        for (int b = 4; b < 7; ++b)
        {
            auto& c = a.chords[(size_t) ((fromBar + b) % juce::jmax (1, (int) a.chords.size()))];
            auto tones = Theory::voicing (c, 3, 57 + (b - 4) * 4, 76 + (b - 4) * 4, {});
            int k = 0;
            for (int st = 0; st < kBar; st += k16, ++k)
            {
                const float ramp = ((b - 4) * kBar + st) / (3.0f * kBar);
                out.lead.push_back ({ o + b * kBar + st, k16 - 1, tones[(size_t) k % tones.size()] + 12 * (k / (int) tones.size() % 2),
                                      (int) (70 + 45 * ramp) });
            }
        }
        int p = Theory::fitRange (a.key.root + 48, 52, 64);
        for (int st = 0; st < 2 * kBeat; st += 3)
        {
            out.lead.push_back ({ o + 7 * kBar + st, 3, p, juce::jmin (127, 95 + st / 2) });
            p = scaleStep (p, 1, a.key);
        }

        // Caja: negras, corcheas, semicorcheas y fusas, cada vez más fuerte; silencio en los 2 últimos tiempos.
        const int spacing[] = { kBeat, kBeat, kBeat / 2, kBeat / 2, k16, k16, 3, 3 };
        for (int b = 0; b < 8; ++b)
        {
            const int end = b == 7 ? 2 * kBeat : kBar;
            for (int st = 0; st < end; st += spacing[b])
                out.drums.push_back ({ o + b * kBar + st, 3, 38, (int) (50 + 70 * (b * kBar + st) / (8.0f * kBar)) });
        }
        // Kick: 4x4, corcheas en el 7, silencio en el 8.
        for (int b = 0; b < 7; ++b)
            for (int st = 0; st < kBar; st += (b == 6 ? kBeat / 2 : kBeat))
                out.drums.push_back ({ o + b * kBar + st, k16, 36, 115 });

        auto pad = chordPad (a, fromBar, 8, 50, 100, 2);
        out.chords.insert (out.chords.end(), pad.begin(), pad.end());
    }

    Arrangement buildAndDrop (const Source& src, const Analysis& a, int buildBars, juce::Random& rng)
    {
        Arrangement out;
        int start = 0;
        if (buildBars >= 16)
        {
            // Primera parte: la melodía suave subiendo, kick 4x4, acordes flojos y caja en negras desde el compás 5.
            auto tops = topVoice (src.notes);
            auto part = loop (tops, src.bars * kBar, 0, 8 * kBar);
            for (auto& n : part) n.velocity = (int) juce::jmap ((float) n.step / (8.0f * kBar), 45.0f, 75.0f);
            out.lead.insert (out.lead.end(), part.begin(), part.end());
            for (int st = 0; st < 8 * kBar; st += kBeat) out.drums.push_back ({ st, k16, 36, 110 });
            for (int st = 4 * kBar; st < 8 * kBar; st += kBeat) out.drums.push_back ({ st, 3, 38, 45 + (st - 4 * kBar) / 24 });
            auto pad = chordPad (a, 0, 8, 40, 60);
            out.chords.insert (out.chords.end(), pad.begin(), pad.end());
            start = 8;
        }
        build8 (out, src, a, start, buildBars >= 16 ? 1.0f : 0.0f);

        // Drop: tu melodía dos veces con variación al final (o una si es larga), acordes, kick, clap y crash.
        const int drop = (buildBars >= 16 ? 16 : 8);
        const int o = drop * kBar;
        const bool twice = src.bars <= 8;
        auto lead = twice ? repeatWithEnding (src, a, rng) : src.notes;
        const int dropBars = twice ? 2 * src.bars : src.bars;
        for (auto n : lead) { n.step += o; out.lead.push_back (n); }
        auto pad = chordPad (a, drop, dropBars, 85, 95);
        out.chords.insert (out.chords.end(), pad.begin(), pad.end());
        for (int b = 0; b < dropBars; ++b)
        {
            for (int st = 0; st < kBar; st += kBeat) out.drums.push_back ({ o + b * kBar + st, k16, 36, 120 });
            out.drums.push_back ({ o + b * kBar + kBeat, k16, 39, 105 });
            out.drums.push_back ({ o + b * kBar + 3 * kBeat, k16, 39, 105 });
            if (b % src.bars == 0) out.drums.push_back ({ o + b * kBar, k16, 49, 110 });
        }
        out.bars = drop + dropBars;
        for (auto* v : { &out.lead, &out.chords, &out.drums }) sortNotes (*v);
        return out;
    }
}

// ============================================================================= API

juce::String noteName (int pitch)
{
    static const char* const names[] = { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    return names[pcOf (pitch)];
}

juce::var Source::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", name);
    o->setProperty ("compases", bars);
    o->setProperty ("tempo", bpm);
    juce::Array<juce::var> arr;
    for (auto& n : notes) arr.add (juce::Array<juce::var> { n.step, n.length, n.pitch, n.velocity });
    o->setProperty ("notas", arr);
    return juce::var (o);
}

Source Source::fromVar (const juce::var& v)
{
    Source s;
    s.name = v["nombre"].toString();
    s.bars = juce::jlimit (0, kMaxBars, (int) v.getProperty ("compases", 0));
    s.bpm = v.getProperty ("tempo", 0.0);
    if (auto* arr = v["notas"].getArray())
        for (auto& n : *arr)
            if (n.size() >= 4) s.notes.push_back ({ (int) n[0], (int) n[1], (int) n[2], (int) n[3] });
    if (s.notes.empty()) s.bars = 0;
    return s;
}

Source fromRecording (const std::vector<RecordedNote>& recorded, double bpm)
{
    Source s;
    s.bpm = bpm;
    if (recorded.empty()) return s;
    double first = recorded.front().start;
    for (auto& r : recorded) first = juce::jmin (first, r.start);
    const double offset = std::floor (first / 4.0 + 1.0e-6) * 4.0;   // empieza en el compás de la primera nota

    int end = 0;
    for (auto& r : recorded)
    {
        const int step = (int) std::round ((r.start - offset) * kStepsPerBeat);
        const int len = juce::jmax (1, (int) std::round ((r.end - r.start) * kStepsPerBeat));
        if (step < 0 || step >= kMaxBars * kBar) continue;
        s.notes.push_back ({ step, len, juce::jlimit (0, 127, r.pitch), juce::jlimit (1, 127, r.velocity) });
        end = juce::jmax (end, step + len);
    }
    sortNotes (s.notes);
    // Compases enteros; si sobra un poquito (una nota que se pasa), no cuenta como compás nuevo.
    s.bars = juce::jlimit (1, kMaxBars, (end + kBar - 1 - k16) / kBar);
    for (auto& n : s.notes) n.length = juce::jmin (n.length, s.bars * kBar - n.step);
    s.notes.erase (std::remove_if (s.notes.begin(), s.notes.end(), [] (const Note& n) { return n.length <= 0; }), s.notes.end());
    return s;
}

bool loadMidiFile (const juce::File& file, Source& out, juce::String& error)
{
    juce::FileInputStream in (file);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in)) { error = U ("no es un archivo MIDI válido"); return false; }
    const short tpq = mf.getTimeFormat();
    if (tpq <= 0) { error = U ("formato de tiempo SMPTE no soportado"); return false; }

    double bpm = 0.0;
    juce::MidiMessageSequence tempos;
    mf.findAllTempoEvents (tempos);
    if (tempos.getNumEvents() > 0)
        bpm = 60.0 / juce::jmax (1.0e-6, tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote());

    std::vector<RecordedNote> notes;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            auto* e = seq.getEventPointer (i);
            if (! e->message.isNoteOn()) continue;
            const double start = e->message.getTimeStamp() / tpq;
            double end = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / tpq : start + 0.25;
            if (end <= start) end = start + 0.25;
            if (e->message.getChannel() == 10) continue;   // percusión: no es melodía
            notes.push_back ({ start, end, e->message.getNoteNumber(), e->message.getVelocity() });
        }
    }
    if (notes.empty()) { error = U ("el archivo no tiene notas"); return false; }
    out = fromRecording (notes, bpm);
    out.name = file.getFileNameWithoutExtension();
    return ! out.empty();
}

Analysis analyse (const Source& src)
{
    // Tonalidad: perfiles de Krumhansl-Kessler con el peso de cada nota (duración, y más si cae en tiempo fuerte).
    static const double major[] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double minor[] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    double weight[12] = {};
    for (auto& n : src.notes) weight[pcOf (n.pitch)] += n.length * (n.step % kBeat == 0 ? 1.5 : 1.0);
    if (! src.notes.empty())
    {
        weight[pcOf (src.notes.front().pitch)] += kBar / 2.0;
        weight[pcOf (src.notes.back().pitch)] += kBar / 2.0;
    }

    auto correlation = [&] (const double* profile, int root)
    {
        double mx = 0, mp = 0;
        for (int i = 0; i < 12; ++i) { mx += weight[i]; mp += profile[i]; }
        mx /= 12; mp /= 12;
        double num = 0, dx = 0, dp = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = weight[(i + root) % 12] - mx, p = profile[i] - mp;
            num += x * p; dx += x * x; dp += p * p;
        }
        return dx > 0 && dp > 0 ? num / std::sqrt (dx * dp) : 0.0;
    };

    Theory::Key best;
    double bestScore = -2.0;
    for (int root = 0; root < 12; ++root)
        for (int minorKey = 0; minorKey < 2; ++minorKey)
        {
            const double sc = correlation (minorKey ? minor : major, root);
            if (sc > bestScore) { bestScore = sc; best.root = root; best.scale = minorKey; }
        }
    return analyse (src, best);
}

Analysis analyse (const Source& src, const Theory::Key& key)
{
    Analysis a;
    a.key = key;
    const int r = key.root;
    const bool minorKey = Theory::scales()[(size_t) key.scale].minorHarmony;

    // Acordes candidatos: los de la tonalidad (y la dominante mayor en menor).
    struct Cand { int root; bool minor; double bias; };
    std::vector<Cand> cands;
    if (minorKey)
        cands = { { r, true, 0.4 }, { r + 3, false, 0.1 }, { r + 5, true, 0.1 }, { r + 7, true, 0.0 }, { r + 7, false, 0.1 },
                  { r + 8, false, 0.1 }, { r + 10, false, 0.1 } };
    else
        cands = { { r, false, 0.4 }, { r + 2, true, 0.0 }, { r + 4, true, 0.0 }, { r + 5, false, 0.1 }, { r + 7, false, 0.2 }, { r + 9, true, 0.1 } };

    juce::StringArray symbols;
    const int bars = juce::jmax (1, src.bars);
    for (int b = 0; b < bars; ++b)
    {
        double bestScore = -1.0e9;
        Cand chosen = cands.front();
        // La nota más grave del primer golpe del compás pesa más (suele ser la raíz).
        int lowest = 128;
        int firstStep = (b + 1) * kBar;
        for (auto& n : src.notes) if (n.step / kBar == b) firstStep = juce::jmin (firstStep, n.step);
        for (auto& n : src.notes) if (n.step == firstStep) lowest = juce::jmin (lowest, n.pitch);

        for (auto& c : cands)
        {
            const int third = c.minor ? 3 : 4;
            std::vector<int> tones { pcOf (c.root), pcOf (c.root + third), pcOf (c.root + 7) };
            double score = c.bias * kBeat;
            for (auto& n : src.notes)
            {
                if (n.step / kBar != b) continue;
                const double w = juce::jmin (n.length, kBar - n.step % kBar) * (n.step % kBeat == 0 ? 1.5 : 1.0);
                score += has (tones, pcOf (n.pitch)) ? w : -0.45 * w;
            }
            if (lowest < 128 && pcOf (lowest) == pcOf (c.root)) score += kBeat;
            if (score > bestScore) { bestScore = score; chosen = c; }
        }
        symbols.add (chordSymbol (chosen.root, chosen.minor));
    }
    a.chords = Theory::parse (symbols.joinIntoString (" "), bars);

    // Notas que chocan: un semitono junto a una nota del acorde que está fuera de la escala
    // (p. ej. Sol sobre Mi mayor en La menor: el acorde pide Sol#), o notas fuera de la tonalidad.
    for (auto& n : src.notes)
    {
        const auto tones = pcsOf (chordAt (a, n.step));
        const int pc = pcOf (n.pitch);
        if (has (tones, pc)) continue;
        int to = -1;
        if (key.contains (n.pitch))
        {
            // Solo choca si el acorde sube esa misma nota de la escala (Sol natural contra el Sol# de Mi mayor).
            // Un La sobre Mi es una cuarta suspendida o de paso: se deja.
            if (has (tones, pcOf (pc + 1)) && ! key.contains (n.pitch + 1)) to = pcOf (pc + 1);
        }
        else
        {
            for (int d : { 1, -1 })
                if (has (tones, pcOf (pc + d))) { to = pcOf (pc + d); break; }
        }
        if (to < 0 && ! key.contains (n.pitch)) to = pcOf (Theory::snapToScale (n.pitch, key));
        if (to >= 0 && to != pc)
        {
            const bool dup = std::any_of (a.corrections.begin(), a.corrections.end(), [&] (const Correction& c) { return c.step == n.step && c.from == pc; });
            if (! dup) a.corrections.push_back ({ n.step, pc, to });
        }
    }
    return a;
}

juce::String Analysis::summary() const
{
    juce::String s = key.toString() + U (" · ") + Theory::toText (chords);
    if (! corrections.empty())
        s << U (" · ") << (int) corrections.size() << (corrections.size() == 1 ? U (" nota que choca") : U (" notas que chocan"));
    return s;
}

std::vector<Variation> variations (const Source& src, const Analysis& a, const Options& opt, juce::Random& rng)
{
    std::vector<Variation> out;
    if (src.empty() || a.chords.empty()) return out;
    const Instrument as = opt.as;
    const Instrument padType = as == Instrument::Pad ? Instrument::Chords : Instrument::Pad;
    const int total = src.bars * kBar;
    const juce::String base = src.name.isNotEmpty() ? src.name : U ("Tu melodía");

    auto single = [&] (const juce::String& name, const juce::String& desc, std::vector<Note> notes, int bars)
    {
        auto v = make (src, a, base + ": " + name, desc, bars);
        v.tracks.push_back ({ as, std::move (notes), false });
        out.push_back (std::move (v));
    };

    single ("original", a.summary(), src.notes, src.bars);
    single ("humanizada", U ("Acentos en los tiempos fuertes, contratiempos más suaves y el tiempo un poco suelto."), humanize (src.notes, rng, total), src.bars);

    {
        juce::StringArray changes;
        for (auto& c : a.corrections)
            changes.add (noteName (c.from) + U (" → ") + noteName (c.to) + U (" (compás ") + juce::String (c.step / kBar + 1) + ")");
        changes.removeDuplicates (false);
        single ("corregida", changes.isEmpty() ? U ("No hay notas que choquen con los acordes: queda igual.")
                                               : U ("Cambia ") + changes.joinIntoString (", "),
                applyCorrections (src.notes, a), src.bars);
    }

    single ("segunda voz", U ("Añade una tercera o sexta por debajo con notas del acorde de cada compás."), secondVoice (applyCorrections (src.notes, a), a), src.bars);

    {
        auto v = make (src, a, base + ": con pad de acordes", U ("Tu melodía y un pad con ") + Theory::toText (a.chords) + U (", uno por compás. Arrastra el pad a otro canal."), src.bars);
        v.tracks.push_back ({ as, applyCorrections (src.notes, a), false });
        v.tracks.push_back ({ padType, chordPad (a, 0, src.bars, 82, 82), false });
        out.push_back (std::move (v));
    }

    single (U ("repetición con final"), U ("Suena dos veces; la segunda lleva notas de paso, un mordente y termina en la tónica."),
            repeatWithEnding ({ applyCorrections (src.notes, a), src.bars, src.bpm, src.name }, a, rng), 2 * src.bars);
    single ("troceada", U ("Las notas largas se trocean en semicorcheas que pierden fuerza, como un gate."), slice (src.notes), src.bars);

    {
        Source fixed { applyCorrections (src.notes, a), src.bars, src.bpm, src.name };
        auto arr = buildAndDrop (fixed, a, opt.buildBars, rng);
        const int b = opt.buildBars >= 16 ? 16 : 8;
        auto v = make (src, a, base + ": build " + juce::String (b) + " + drop",
                       U ("Build de ") + juce::String (b) + U (" compases (adelanto, semicorcheas que suben, redoble que acelera, silencio) y drop con tu melodía, acordes, kick, clap y crash."),
                       arr.bars);
        v.tracks.push_back ({ as, arr.lead, false });
        v.tracks.push_back ({ padType, arr.chords, false });
        v.tracks.push_back ({ Instrument::Drums, arr.drums, false });
        out.push_back (std::move (v));
    }
    return out;
}
}
