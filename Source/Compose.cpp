#include "Compose.h"
#include <algorithm>
#include <map>
#include <cmath>

namespace Compose
{
    using Engine::Clip;
    using Engine::ClipNote;

    namespace
    {
        void sortNotes (std::vector<ClipNote>& n)
        {
            std::sort (n.begin(), n.end(), [] (const ClipNote& a, const ClipNote& b)
            {
                if (a.tick != b.tick) return a.tick < b.tick;
                if (a.pitch != b.pitch) return a.pitch < b.pitch;
                if (a.length != b.length) return a.length < b.length;
                return a.velocity < b.velocity;
            });
        }

        int ceilDiv (int a, int b) { return b <= 0 ? 0 : (a + b - 1) / b; }

        int rescale (int ticks, int fromPpq, int toPpq)
        {
            if (fromPpq == toPpq || fromPpq <= 0) return ticks;
            return (int) (((juce::int64) ticks * toPpq * 2 + fromPpq) / (2 * (juce::int64) fromPpq));   // redondeo al más cercano
        }

        Clip finish (Clip c)
        {
            sortNotes (c.notes);
            c.hash = hashNotes (c.track, c.notes);
            return c;
        }
    }

    juce::uint64 hashNotes (const juce::String& track, const std::vector<ClipNote>& notes)
    {
        juce::uint64 h = 1469598103934665603ull;
        auto mix = [&h] (juce::int64 x) { for (int b = 0; b < 8; ++b) { h ^= (juce::uint64) ((x >> (b * 8)) & 0xff); h *= 1099511628211ull; } };
        for (auto ch : track) mix ((juce::int64) ch);
        for (auto& n : notes) { mix (n.tick); mix (n.length); mix (n.pitch); mix (n.velocity); }
        return h;
    }

    // ------------------------------------------------------------------ compose
    Clip compose (const Clip& current, const Clip& incoming, const SendOp& op)
    {
        const int B = current.ppq * juce::jmax (1, op.beatsPerBar);          // ticks de un compás
        std::vector<ClipNote> inc = incoming.notes;
        if (incoming.ppq != current.ppq)
            for (auto& n : inc) { n.tick = rescale (n.tick, incoming.ppq, current.ppq); n.length = juce::jmax (1, rescale (n.length, incoming.ppq, current.ppq)); }

        Clip out = current;
        out.track = incoming.track.isNotEmpty() ? incoming.track : current.track;
        out.variation = incoming.variation; out.seed = incoming.seed;

        int fin = 0;                                                          // fin(actual)
        for (auto& n : current.notes) fin = juce::jmax (fin, n.tick + n.length);

        auto shifted = [&inc] (int by) { auto v = inc; for (auto& n : v) n.tick += by; return v; };
        auto append = [&out] (const std::vector<ClipNote>& v) { out.notes.insert (out.notes.end(), v.begin(), v.end()); };

        switch (op.mode)
        {
            case Mode::Replace:
                out.notes = inc;
                out.bars = incoming.bars;
                break;

            case Mode::After:
            {
                const int unit = op.toPhrase ? B * juce::jmax (1, op.phraseBars) : B;
                const int L = ceilDiv (fin, unit) * unit;
                out.notes = current.notes;
                append (shifted (L));
                out.bars = L / B + incoming.bars;
                break;
            }
            case Mode::Before:
            {
                const int L = incoming.bars * B;
                out.notes = shifted (0);
                for (auto n : current.notes) { n.tick += L; out.notes.push_back (n); }
                out.bars = incoming.bars + juce::jmax (current.bars, ceilDiv (fin, B));
                break;
            }
            case Mode::At:
            {
                const int o = (juce::jmax (1, op.bar) - 1) * B;
                const int span = incoming.bars * B;
                out.notes.clear();
                for (auto n : current.notes)
                {
                    if (op.replaceSpan)
                    {
                        if (n.tick >= o && n.tick < o + span) continue;                 // empieza dentro del tramo: se quita
                        if (n.tick < o && n.tick + n.length > o) n.length = o - n.tick;  // entra sonando: se acorta
                    }
                    out.notes.push_back (n);
                }
                append (shifted (o));
                out.bars = juce::jmax (current.bars, o / B + incoming.bars);
                break;
            }
        }
        return finish (out);
    }

    // ------------------------------------------------------------------ slice
    int pieceTicks (const Clip& c, const SliceOp& op)
    {
        const int B = c.ppq * juce::jmax (1, op.beatsPerBar);
        if (op.size == "1/1") return B;
        if (op.size == "1/2") return B / 2;
        if (op.size == "1/4") return c.ppq;
        if (op.size == "1/8") return c.ppq / 2;
        if (op.size == "1/16") return c.ppq / 4;
        return 0;
    }

    namespace
    {
        struct Piece { std::vector<ClipNote> notes; };      // ticks relativos al inicio del trozo (0 .. P)

        int totalTicks (const Clip& c, const SliceOp& op)
        {
            const int B = c.ppq * juce::jmax (1, op.beatsPerBar);
            int fin = 0;
            for (auto& n : c.notes) fin = juce::jmax (fin, n.tick + n.length);
            return juce::jmax (c.bars * B, ceilDiv (fin, B) * B);
        }

        std::vector<Piece> cut (const Clip& c, int P, int total, bool reattack)
        {
            std::vector<Piece> ps ((size_t) (total / P));
            for (auto& n : c.notes)
            {
                const int first = n.tick / P;
                const int lastTick = n.tick + n.length - 1;
                const int last = reattack ? lastTick / P : first;
                for (int i = first; i <= last && i < (int) ps.size(); ++i)
                {
                    const int a = juce::jmax (n.tick, i * P), b = juce::jmin (n.tick + n.length, (i + 1) * P);
                    if (b <= a) continue;
                    ClipNote m = n; m.tick = a - i * P; m.length = b - a;
                    ps[(size_t) i].notes.push_back (m);
                }
            }
            return ps;
        }

        std::vector<int> parseNumbers (const juce::String& s)
        {
            std::vector<int> v;
            for (auto& t : juce::StringArray::fromTokens (s, "-, ", ""))
                if (t.containsOnly ("0123456789")) v.push_back (t.getIntValue());
            return v;
        }

        // Para cada hueco j, de qué trozo sale (-1 = silencio).
        std::vector<int> order (int n, const SliceOp& op)
        {
            std::vector<int> o ((size_t) n);
            for (int i = 0; i < n; ++i) o[(size_t) i] = i;
            const auto p = op.pattern.trim().toLowerCase();
            if (p == "inverso" || p == "reverse")
                for (int i = 0; i < n; ++i) o[(size_t) i] = n - 1 - i;
            else if (p == "azar" || p == "random")
            {
                juce::Random r (op.seed);
                for (int i = n - 1; i > 0; --i) std::swap (o[(size_t) i], o[(size_t) r.nextInt (i + 1)]);
            }
            else
            {
                const auto nums = parseNumbers (p);
                if (! nums.empty())
                {
                    const int L = (int) nums.size();
                    for (int i = 0; i < n; ++i)
                    {
                        const int src = (i / L) * L + (nums[(size_t) (i % L)] - 1);
                        o[(size_t) i] = src < n && src >= 0 ? src : -1;
                    }
                }
            }
            return o;
        }

        std::vector<ClipNote> place (const std::vector<ClipNote>& v, int at) { auto r = v; for (auto& n : r) n.tick += at; return r; }
    }

    std::vector<Clip> pieces (const Clip& c, const SliceOp& op)
    {
        std::vector<Clip> out;
        const int P = pieceTicks (c, op);
        if (P <= 0) return out;
        const int B = c.ppq * juce::jmax (1, op.beatsPerBar);
        const auto ps = cut (c, P, totalTicks (c, op), op.reattack);
        for (size_t i = 0; i < ps.size(); ++i)
        {
            Clip p = c;
            p.notes = ps[i].notes;
            p.bars = juce::jmax (1, ceilDiv (P, B));
            out.push_back (finish (p));
        }
        return out;
    }

    Clip slice (const Clip& c, const SliceOp& op)
    {
        const int P = pieceTicks (c, op);
        if (P <= 0 || c.ppq <= 0) return c;
        const int total = totalTicks (c, op);
        // Gate y reverse no necesitan cortar en trozos de verdad, pero comparten el mismo corte para que todo cuadre.
        auto ps = cut (c, P, total, op.reattack);
        const int n = (int) ps.size();

        Clip out = c;
        out.notes.clear();
        out.bars = juce::jmax (c.bars, total / (c.ppq * juce::jmax (1, op.beatsPerBar)));

        auto emit = [&out] (const std::vector<ClipNote>& v, int at) { auto p = place (v, at); out.notes.insert (out.notes.end(), p.begin(), p.end()); };

        switch (op.kind)
        {
            case SliceKind::Reorder:
            {
                const auto o = order (n, op);
                for (int i = 0; i < n; ++i) if (o[(size_t) i] >= 0) emit (ps[(size_t) o[(size_t) i]].notes, i * P);
                break;
            }
            case SliceKind::Gaps:
            {
                auto nums = parseNumbers (op.pattern);
                if (nums.empty()) nums = { 1 };
                for (int i = 0; i < n; ++i) if (nums[(size_t) i % nums.size()] != 0) emit (ps[(size_t) i].notes, i * P);
                break;
            }
            case SliceKind::Stutter:
            {
                for (int i = 0; i < n; ++i)
                {
                    int k = juce::jlimit (2, 8, op.repeats);
                    if (op.accelerate && i % 4 == 3) k = juce::jmin (8, k * 2);
                    const int Q = juce::jmax (1, P / k);
                    for (int r = 0; r < k; ++r)
                        for (auto m : ps[(size_t) i].notes)
                        {
                            if (m.tick >= Q) continue;
                            m.length = juce::jmin (m.length, Q - m.tick);
                            m.velocity = juce::jlimit (1, 127, (int) (m.velocity * (1.0 - 0.12 * r) + 0.5));
                            m.tick += r * Q;
                            emit ({ m }, i * P);
                        }
                }
                break;
            }
            case SliceKind::Gate:
            {
                const int g = juce::jmax (1, c.ppq / 4);                          // semicorcheas
                for (int i = 0; i < n; ++i)
                    for (auto m : ps[(size_t) i].notes)
                    {
                        if (m.length <= g) { emit ({ m }, i * P); continue; }
                        const int cnt = ceilDiv (m.length, g);
                        for (int j = 0; j < cnt; ++j)
                        {
                            ClipNote q = m;
                            q.tick = m.tick + j * g;
                            q.length = juce::jmin (g, m.length - j * g);
                            q.velocity = juce::jlimit (1, 127, (int) (m.velocity * std::pow (0.85, j) + 0.5));
                            emit ({ q }, i * P);
                        }
                    }
                break;
            }
            case SliceKind::Reverse:
            {
                for (int i = 0; i < n; ++i)
                    for (auto m : ps[(size_t) i].notes) { m.tick = P - (m.tick + m.length); emit ({ m }, i * P); }
                break;
            }
            case SliceKind::Half:                                                 // medio tiempo: el trozo a doble de largo, solo cabe su primera mitad
            {
                for (int i = 0; i < n; ++i)
                    for (auto m : ps[(size_t) i].notes)
                    {
                        m.tick *= 2; m.length *= 2;
                        if (m.tick >= P) continue;
                        m.length = juce::jmin (m.length, P - m.tick);
                        emit ({ m }, i * P);
                    }
                break;
            }
            case SliceKind::Double:                                               // doble tiempo: el trozo a mitad de largo, dos veces
            {
                for (int i = 0; i < n; ++i)
                    for (int r = 0; r < 2; ++r)
                        for (auto m : ps[(size_t) i].notes)
                        {
                            m.tick = m.tick / 2; m.length = juce::jmax (1, m.length / 2);
                            m.tick += r * (P / 2);
                            emit ({ m }, i * P);
                        }
                break;
            }
        }
        return finish (out);
    }

    std::vector<Clip> sliceAll (const std::vector<Clip>& clips, const SliceOp& op)
    {
        std::vector<Clip> out;
        for (auto& c : clips) out.push_back (slice (c, op));
        return out;
    }

    juce::String sliceLabel (const SliceOp& op)
    {
        juce::String what;
        switch (op.kind)
        {
            case SliceKind::Reorder: what = "Troceada " + (op.pattern.isEmpty() ? juce::String ("1-2-3-4") : op.pattern); break;
            case SliceKind::Stutter: what = "Stutter x" + juce::String (op.repeats); break;
            case SliceKind::Gate:    what = "Gate"; break;
            case SliceKind::Reverse: what = "Reverse"; break;
            case SliceKind::Half:    what = "Medio tiempo"; break;
            case SliceKind::Double:  what = "Doble tiempo"; break;
            case SliceKind::Gaps:    what = "Huecos " + op.pattern; break;
        }
        return what + juce::String::fromUTF8 (" \xc2\xb7 ") + op.size;
    }

    // ------------------------------------------------------------------ ayudas
    bool isStepGrid (const Clip& c)
    {
        const int g = c.ppq / 4;
        if (g <= 0 || c.ppq % 4 != 0) return false;
        std::map<std::pair<int, int>, int> seen;
        for (auto& n : c.notes)
        {
            if (n.tick % g != 0) return false;
            if (++seen[{ n.tick, n.pitch }] > 1) return false;
        }
        return true;
    }

    DiffResult diff (const Clip& a, const Clip& b)
    {
        DiffResult r;
        std::map<std::pair<int, int>, std::vector<ClipNote>> ma, mb;
        for (auto& n : a.notes) ma[{ n.tick, n.pitch }].push_back (n);
        for (auto& n : b.notes) mb[{ n.tick, n.pitch }].push_back (n);
        for (auto& kv : ma)
        {
            auto it = mb.find (kv.first);
            const auto& va = kv.second;
            const std::vector<ClipNote> empty;
            const auto& vb = it == mb.end() ? empty : it->second;
            const size_t common = juce::jmin (va.size(), vb.size());
            for (size_t i = 0; i < common; ++i)
                if (va[i].length != vb[i].length || va[i].velocity != vb[i].velocity) r.changed.push_back ({ va[i], vb[i] });
            for (size_t i = common; i < va.size(); ++i) r.removed.push_back (va[i]);
        }
        for (auto& kv : mb)
        {
            auto it = ma.find (kv.first);
            const size_t have = it == ma.end() ? 0 : it->second.size();
            for (size_t i = have; i < kv.second.size(); ++i) r.added.push_back (kv.second[i]);
        }
        return r;
    }
}
