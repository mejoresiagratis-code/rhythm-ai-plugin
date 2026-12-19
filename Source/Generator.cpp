#include "Generator.h"
#include <set>
#include "Mood.h"
#include "Melody.h"
#include "Rhythm.h"
#include "Tweaks.h"
#include "Arrange.h"
#include "Style.h"
#include <optional>

// ============================================================================= Ajustes

namespace
{
    template <size_t N>
    juce::var arrayToVar (const std::array<int, N>& a)
    {
        juce::Array<juce::var> r;
        for (auto v : a) r.add (v);
        return r;
    }

    template <size_t N>
    void arrayFromVar (std::array<int, N>& a, const juce::var& v)
    {
        a.fill (0);
        if (auto* arr = v.getArray())
            for (int i = 0; i < juce::jmin ((int) N, arr->size()); ++i) a[(size_t) i] = juce::jmax (0, (int) (*arr)[i]);
    }
}

SongSettings::SongSettings()
{
    // Por defecto: kick, snare y hat, bajo y acordes, para que basten dos clics.
    for (auto id : { "kick", "snare", "hat" })
        pieces[(size_t) DrumMap::indexForNote (DrumMap::noteFor (id))].enabled = true;
    instruments[(size_t) Instrument::Drums].enabled = true;
    instruments[(size_t) Instrument::Bass].enabled = true;
    instruments[(size_t) Instrument::Chords].enabled = true;
    instruments[(size_t) Instrument::Bass].toggle = true;          // seguir al bombo
    instruments[(size_t) Instrument::Lead].toggle = true;          // repetir motivo
    instruments[(size_t) Instrument::Pad].toggle = true;           // movimiento suave
    instruments[(size_t) Instrument::Pluck].optionB = 1;           // pluck techno: semicorcheas cortas
}

bool SongSettings::percussionEnabled() const { return enabledPieceCount() > 0; }

int SongSettings::enabledPieceCount() const
{
    int n = 0;
    for (auto& p : pieces) n += p.enabled ? 1 : 0;
    return n;
}

int SongSettings::outputNoteFor (int pieceIndex, bool alone) const
{
    if (! juce::isPositiveAndBelow (pieceIndex, DrumMap::kNumPieces)) return kSampleRootNote;
    auto& cfg = pieces[(size_t) pieceIndex];
    if (cfg.note >= 0) return cfg.note;
    return alone ? kSampleRootNote : DrumMap::all()[(size_t) pieceIndex].note;
}

Track SongSettings::percussionForExport (const Track& drums, juce::String& fileSuffix, juce::String& label) const
{
    // Elementos que suenan en esta variación.
    std::vector<int> present;
    for (auto& n : drums.notes)
    {
        auto idx = DrumMap::indexForNote (n.pitch);
        if (idx >= 0 && std::find (present.begin(), present.end(), idx) == present.end()) present.push_back (idx);
    }
    const bool alone = present.size() == 1;

    Track out { Instrument::Drums, {}, drums.fromAI };
    for (auto n : drums.notes)
    {
        n.pitch = juce::jlimit (0, 127, outputNoteFor (DrumMap::indexForNote (n.pitch), alone) + n.tune);
        n.tune = 0;
        out.notes.push_back (n);
    }

    if (alone)
    {
        auto& piece = DrumMap::all()[(size_t) present.front()];
        fileSuffix = piece.id;
        label = piece.label + " (" + juce::MidiMessage::getMidiNoteName (outputNoteFor (present.front(), true), true, true, 5) + ")";
    }
    else
    {
        fileSuffix = "percusion";
        label = U ("Percusión (") + juce::String ((int) present.size()) + ")";
    }
    return out;
}

bool SongSettings::synthIsPito() const
{
    auto& cfg = instruments[(size_t) Instrument::Synth];
    return (cfg.optionA <= 0 ? genreFor (style).synthRole : cfg.optionA - 1) == 3;
}

std::pair<int, int> SongSettings::rangeFor (Instrument t) const
{
    auto& info = infoFor (t);
    auto& cfg = instruments[(size_t) t];
    int lo = info.low, hi = info.high;
    if (t == Instrument::Lead)
    {
        // Registro: el extra (o la regla del género) manda sobre el menú Registro (0 = medio, 1 = agudo).
        const int reg = RhythmOptions::effectiveExtra (*this, Instrument::Lead, -1, 4);
        if (reg >= 2 ? reg == 2 : cfg.optionA == 0) hi -= 7; else lo += 7;
    }
    if (t == Instrument::Drums) return { lo, hi };
    if (t == Instrument::Synth && synthIsPito()) { lo += 24; hi += 14; }      // pito: de Do5 a Re7 (FL: Do6-Re8)
    return { juce::jlimit (0, 115, lo + cfg.octave * 12), juce::jlimit (12, 127, hi + cfg.octave * 12) };
}

juce::var SongSettings::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("estilo", style);
    o->setProperty ("descripcion", description);
    o->setProperty ("descripcionQuitado", descriptionOff.joinIntoString ("\n"));
    o->setProperty ("emocion", mood);
    o->setProperty ("variarEstilo", vary);
    o->setProperty ("energia", energy);
    o->setProperty ("swing", swing);
    o->setProperty ("pasosPorCompas", stepsPerBar);
    o->setProperty ("tempo", bpm);
    o->setProperty ("compases", bars);
    o->setProperty ("parte", part);
    o->setProperty ("tonica", key.root);
    o->setProperty ("escala", key.scale);
    o->setProperty ("acordes", chordsText);
    o->setProperty ("variaciones", variations);
    auto* perc = new juce::DynamicObject();
    for (size_t i = 0; i < pieces.size(); ++i)
    {
        auto* p = new juce::DynamicObject();
        p->setProperty ("activo", pieces[i].enabled);
        p->setProperty ("bloqueado", pieces[i].locked);
        p->setProperty ("densidad", pieces[i].density);
        p->setProperty ("patron", pieces[i].pattern);
        p->setProperty ("nota", pieces[i].note);
        p->setProperty ("ritmo", arrayToVar (pieces[i].rhythm));
        p->setProperty ("extra", arrayToVar (pieces[i].extra));
        perc->setProperty (DrumMap::all()[i].id, juce::var (p));
    }
    o->setProperty ("percusion", juce::var (perc));
    juce::Array<juce::var> inst;
    for (auto& c : instruments)
    {
        auto* i = new juce::DynamicObject();
        i->setProperty ("activo", c.enabled);
        i->setProperty ("bloqueado", c.locked);
        i->setProperty ("densidad", c.density);
        i->setProperty ("octava", c.octave);
        i->setProperty ("a", c.optionA);
        i->setProperty ("b", c.optionB);
        i->setProperty ("t", c.toggle);
        i->setProperty ("ritmo", arrayToVar (c.rhythm));
        i->setProperty ("extra", arrayToVar (c.extra));
        inst.add (juce::var (i));
    }
    o->setProperty ("instrumentos", inst);
    return juce::var (o);
}

void SongSettings::fromVar (const juce::var& v)
{
    style = v.getProperty ("estilo", style).toString();
    description = v.getProperty ("descripcion", "").toString();
    descriptionOff = juce::StringArray::fromLines (v.getProperty ("descripcionQuitado", "").toString());
    descriptionOff.removeEmptyStrings();
    mood = v.getProperty ("emocion", "").toString();
    vary = juce::jlimit (0, 2, (int) v.getProperty ("variarEstilo", 0));
    energy = juce::jlimit (0, 4, (int) v.getProperty ("energia", 0));
    stepsPerBar = validStepsPerBar ((int) v.getProperty ("pasosPorCompas", kCoarseStepsPerBar));
    bpm = v.getProperty ("tempo", bpm);
    bars = v.getProperty ("compases", bars);
    part = juce::jlimit (0, 6, (int) v.getProperty ("parte", 0));
    key.root = juce::jlimit (0, 11, (int) v.getProperty ("tonica", key.root));
    key.scale = juce::jlimit (0, (int) Theory::scales().size() - 1, (int) v.getProperty ("escala", key.scale));
    chordsText = v.getProperty ("acordes", "").toString();
    variations = v.getProperty ("variaciones", variations);
    if (v["percusion"].isObject())
        for (size_t i = 0; i < pieces.size(); ++i)
        {
            auto p = v["percusion"][DrumMap::all()[i].id];
            if (! p.isObject()) { pieces[i].enabled = false; continue; }
            pieces[i].enabled = p.getProperty ("activo", false);
            pieces[i].locked = p.getProperty ("bloqueado", false);
            pieces[i].density = (float) (double) p.getProperty ("densidad", 0.5);
            pieces[i].pattern = p.getProperty ("patron", 0);
            pieces[i].note = juce::jlimit (-1, 127, (int) p.getProperty ("nota", -1));
            arrayFromVar (pieces[i].rhythm, p["ritmo"]);
            arrayFromVar (pieces[i].extra, p["extra"]);
        }
    if (auto* arr = v["instrumentos"].getArray())
        for (int i = 0; i < juce::jmin (kNumInstruments, arr->size()); ++i)
        {
            auto& c = instruments[(size_t) i];
            const auto iv = (*arr)[i];
            c.enabled = iv.getProperty ("activo", c.enabled);
            c.locked = iv.getProperty ("bloqueado", false);
            c.density = (float) (double) iv.getProperty ("densidad", c.density);
            c.octave = iv.getProperty ("octava", c.octave);
            c.optionA = iv.getProperty ("a", c.optionA);
            c.optionB = iv.getProperty ("b", c.optionB);
            c.toggle = iv.getProperty ("t", c.toggle);
            arrayFromVar (c.rhythm, iv["ritmo"]);
            arrayFromVar (c.extra, iv["extra"]);
        }
    if (v.hasProperty ("swing"))
        swing = juce::jlimit (-1, (int) swingChoices() - 1, (int) v["swing"]);
    else if (auto* arr = v["instrumentos"].getArray(); arr != nullptr && arr->size() > 0)
    {
        // Ajustes de antes de v1.0.38: "Swing del kit" Recto / Ligero / Marcado. Ligero (el de por defecto) sumaba
        // un 8 % también a los géneros sin swing: pasa a "según el género". Marcado = el del género + 18 %.
        const int old = (int) (*arr)[0].getProperty ("b", 1);
        swing = old <= 0 ? 0 : old == 1 ? -1 : nearestSwing (genreSwing (style) + 0.18f);
    }
}

// ============================================================================= Plantillas de batería

namespace
{
    using Prob = std::array<float, 16>;

    // Elige un valor de una lista (válido en todos los compiladores, también MSVC).
    int pick (std::initializer_list<int> values, int index) { return *(values.begin() + index); }

    // Opción con "Según género" en la posición 0: devuelve el valor efectivo (0..n-1).
    int eff (int option, int genreDefault) { return option <= 0 ? genreDefault : option - 1; }

    int humanize (int vel, juce::Random& rng) { return juce::jlimit (20, 127, vel + rng.nextInt (13) - 6); }
    bool strong (int step) { return step % 4 == 0; }

    // Pasos de un compás con ritmo según densidad: siempre el 0, y más golpes cuanto más denso.
    std::vector<int> rhythm (float density, juce::Random& rng, bool syncopated)
    {
        static const int order[]     = { 0, 8, 4, 12, 10, 6, 14, 2, 3, 11, 7, 15, 5, 9, 13, 1 };
        static const int syncOrder[] = { 0, 3, 6, 10, 12, 14, 8, 11, 2, 7, 4, 15, 13, 5, 9, 1 };
        const int count = juce::jlimit (1, 16, 2 + (int) std::round (density * 8.0f + rng.nextFloat() * 2.0f));
        std::vector<int> steps;
        for (int i = 0; i < count; ++i) steps.push_back ((syncopated ? syncOrder : order)[i]);
        // Algo de azar para que las variaciones no coincidan.
        if (count > 2 && rng.nextBool()) steps[(size_t) (count - 1)] = (steps.back() + 1) % 16;
        std::sort (steps.begin(), steps.end());
        steps.erase (std::unique (steps.begin(), steps.end()), steps.end());
        return steps;
    }

    int scaleStep (int pitch, int steps, const Theory::Key& key)
    {
        int p = Theory::snapToScale (pitch, key);
        const int dir = steps > 0 ? 1 : -1;
        for (int i = 0; i < std::abs (steps); ++i)
        {
            p += dir;
            while (! key.contains (p)) p += dir;
        }
        return p;
    }

    std::vector<int> chordIntervals (const Theory::Chord& c, int voicingType, const Theory::Key& key)
    {
        auto iv = c.intervals;
        iv.resize (juce::jmin<size_t> (iv.size(), 3));
        if (voicingType >= 1)
        {
            // Séptima que pertenezca a la tonalidad.
            int seventh = key.contains (c.root + 10) ? 10 : 11;
            iv.push_back (seventh);
        }
        if (voicingType >= 2) iv.push_back (key.contains (c.root + 2) ? 14 : 13);
        return iv;
    }

    // ------------------------------------------------------------------ percusión
    // Patrón por defecto para elementos que la plantilla del estilo no trae.
    Prob defaultPattern (const juce::String& id)
    {
        if (id == "kick")     return {1,0,0,0, 0,0,0,0, 1,0,.4f,0, 0,0,0,0};
        if (id == "snare" || id == "clap") return {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0};
        if (id == "hat")      return {1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0};
        if (id == "open_hat") return {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0};
        if (id == "hit")      return {0,0,0,.5f, 0,0,.4f,0, 0,.3f,0,.5f, 0,0,.4f,0};
        if (id == "shaker")   return {.7f,.5f,.7f,.5f, .7f,.5f,.7f,.5f, .7f,.5f,.7f,.5f, .7f,.5f,.7f,.5f};
        if (id == "tom")      return {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,.3f,.3f,.3f};
        return {};
    }

    Track drums (const SongSettings& s, juce::Random& rng)
    {
        auto& global = s.instruments[(size_t) Instrument::Drums];
        const auto& kits = Style::allDrums();
        const auto& tmpl = s.style.equalsIgnoreCase ("Libre") ? *kits[(size_t) rng.nextInt ((int) kits.size())]
                                                              : Style::drumsFor (s.style);
        Track t { Instrument::Drums, {}, false };
        const int total = s.bars * kCoarseStepsPerBar;

        for (size_t i = 0; i < DrumMap::all().size(); ++i)
        {
            auto& piece = DrumMap::all()[i];
            auto& cfg = s.pieces[i];
            if (! cfg.enabled) continue;
            const juce::String id (piece.id);

            if (id == "cymbal")
            {
                // Al empezar la frase y, con más densidad, cada 2 compases.
                for (int b = 0; b < s.bars; ++b)
                    if (b == 0 || (cfg.pattern != 1 && ((cfg.density > 0.5f && b % 2 == 0) || (cfg.pattern == 2 && rng.nextBool()))))
                        t.notes.push_back ({ b * 16, 1, piece.note, humanize (105, rng) });
                continue;
            }
            if (id == "riser")
            {
                // Una nota larga que sube hacia el siguiente compás: el último (o los dos últimos si hay 4 o más).
                // En loops de 1-2 compases no sale (subiría cada poco); se puede forzar con Más > Duración.
                if (s.bars < 4) continue;
                const int len = cfg.density > 0.4f ? 32 : 16;
                t.notes.push_back ({ total - juce::jmin (total, len), juce::jmin (total, len), piece.note, 100 });
                continue;
            }

            // Patrón: el de la plantilla del estilo si existe; si no, uno genérico.
            Prob prob = defaultPattern (id);
            int baseVel = 100;
            bool fromStyle = false;
            for (auto& lt : tmpl.lanes)
                if (DrumMap::noteFor (lt.piece) == piece.note) { prob = lt.prob; baseVel = lt.vel; fromStyle = true; }

            // Charles (2.0.60, más variedad): la mitad de las veces, otro dibujo en lugar del de la plantilla del género:
            // corcheas a contratiempo, semicorcheas con acento o galope. Solo con el patrón en "Según género".
            if (id == "hat" && fromStyle && cfg.pattern == 0 && validStepsPerBar (s.stepsPerBar) >= 16 && rng.nextBool())
            {
                const int variant = rng.nextInt (3);
                for (int k = 0; k < 16; ++k)
                {
                    const int q = k % 4;
                    prob[(size_t) k] = variant == 0 ? (q == 2 ? 1.0f : 0.0f)
                                     : variant == 1 ? (q == 2 ? 1.0f : 0.55f)
                                                    : (q == 2 || q == 3 ? 0.9f : 0.0f);
                }
            }

            int firstAnchor = -1;
            for (int k = 0; k < 16 && firstAnchor < 0; ++k) if (prob[(size_t) k] >= 0.99f) firstAnchor = k;
            const bool hasAnchors = firstAnchor >= 0;
            for (int st = 0; st < total; ++st)
            {
                const int pos = st % 16;
                const bool lastBar = st / 16 == s.bars - 1;
                float p = prob[(size_t) pos];
                const bool anchor = p >= 0.99f;

                if (cfg.pattern == 1) p = anchor ? 1.0f : p * 0.3f;                                  // simple
                else if (cfg.pattern == 2 && ! anchor) p = p * 1.3f + (pos % 2 == 1 ? 0.12f : 0.04f); // complejo
                if (! anchor) p *= 0.3f + cfg.density * 1.4f;
                else if (cfg.density < 0.2f && pos % 4 != 0) p = 0.4f;
                // Golpes fijos del patrón (kick a negras, snare en 2 y 4): la densidad también se nota.
                // Poca: se cae alguno (nunca el primero del compás). Mucha: anticipaciones antes del tiempo.
                if (anchor && cfg.density < 0.3f && pos != firstAnchor)
                    p = juce::jmin (p, 0.25f + cfg.density * 2.5f);
                if (! anchor && cfg.density > 0.7f && p < 0.05f && hasAnchors && pos % 4 == 3)
                    p = (cfg.density - 0.7f) * 1.2f;

                if (global.toggle && lastBar && pos >= 12 && (id == "snare" || id == "tom")) p = juce::jmax (p, 0.6f);

                if (rng.nextFloat() < p)
                {
                    int vel = baseVel - (strong (pos) ? 0 : 12);
                    if (! anchor && rng.nextFloat() < 0.2f) vel = 50;     // nota fantasma
                    t.notes.push_back ({ st, 1, piece.note, humanize (vel, rng) });
                }
            }

            // 2.0.61 (#51): remate del bombo al final de cada frase de 4 compases (bombo a negras con "Según género"):
            // un golpe extra antes del 4, un corte en el último tiempo (antes de volver) o doble golpe. Uno por variación, siempre.
            if (id == "kick" && cfg.pattern == 0 && validStepsPerBar (s.stepsPerBar) >= 16 && hasAnchors && prob[0] >= 0.99f && prob[4] >= 0.99f && prob[8] >= 0.99f)
            {
                // En la familia Hardcore el bombo hace de bajo: ahí no se corta (solo golpe extra o doble).
                const bool kickIsBass = genreFor (s.style).family == "Hardcore";
                int remate = 1 + rng.nextInt (3);   // 1 golpe extra, 2 corte, 3 doble (2.0.62: siempre hay remate)
                if (kickIsBass && remate == 2) remate = 3;
                for (int end = juce::jmin (4, s.bars) * 16; remate != 0 && end <= total; end += juce::jmin (4, s.bars) * 16)
                {
                    const int lastBeat = end - 4;
                    auto has = [&t, &piece] (int st) { return std::any_of (t.notes.begin(), t.notes.end(), [&] (const Note& n) { return n.step == st && n.pitch == piece.note; }); };
                    // 2.0.63: el golpe extra busca un hueco libre (antes, si ya había bombo ahí, no quedaba remate) y el
                    // corte también vale al final del loop (antes, en un loop de 4 compases, el corte no hacía nada).
                    if (remate == 1)
                    {
                        for (int st : { lastBeat - 2, lastBeat + 2, lastBeat - 1, lastBeat + 3 })
                            if (! has (st)) { t.notes.push_back ({ st, 1, piece.note, humanize (baseVel - 15, rng) }); break; }
                    }
                    else if (remate == 2)
                        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [&] (const Note& n) { return n.pitch == piece.note && n.step >= lastBeat && n.step < end; }), t.notes.end());
                    else if (remate == 3)
                    {
                        if (! has (lastBeat + 2)) t.notes.push_back ({ lastBeat + 2, 1, piece.note, humanize (baseVel - 10, rng) });
                        if (! has (lastBeat + 3)) t.notes.push_back ({ lastBeat + 3, 1, piece.note, humanize (baseVel - 5, rng) });
                    }
                }
            }

            // Redobles de hat estilo trap/drill.
            if (id == "hat" && (s.style.containsIgnoreCase ("trap") || s.style.containsIgnoreCase ("drill") || cfg.pattern == 2) && cfg.density > 0.4f)
                for (int st = 0; st < total; st += 4)
                    if (rng.nextFloat() < cfg.density * 0.3f)
                        for (int k = 0; k < 4; ++k)
                            t.notes.push_back ({ st + k, 1, piece.note, 60 + k * 15 });
        }
        return t;
    }

    // ------------------------------------------------------------------ bajo
    Track bass (const SongSettings& s, const Theory::Progression& prog, const Track* drumTrack, juce::Random& rng)
    {
        auto& cfg = s.instruments[(size_t) Instrument::Bass];
        const auto range = s.rangeFor (Instrument::Bass);
        const int lo = range.first, hi = range.second;
        const int total = s.bars * kCoarseStepsPerBar;
        Track t { Instrument::Bass, {}, false };

        auto& genre = genreFor (s.style);
        const int move = eff (cfg.optionB, genre.bassMove);
        const bool longNotes = eff (cfg.optionA, genre.bassLong) == 1;

        std::vector<int> kicks;
        if (drumTrack != nullptr)
            for (auto& n : drumTrack->notes) if (n.pitch == 36) kicks.push_back (n.step);

        std::vector<int> hits;
        if (move == 3)          // contratiempo (house): entre kicks
        {
            for (int st = 2; st < total; st += 4) hits.push_back (st);
            if (cfg.density > 0.6f) for (int st = 3; st < total; st += 8) hits.push_back (st);
        }
        else if (move == 4 || move == 7)   // rodante (techno) y arpegio: semicorcheas que no pisan el kick
        {
            // Densidad: baja = solo la corchea a contratiempo; media = 3.ª y 4.ª semicorchea; alta = las tres.
            for (int st = 0; st < total; ++st)
            {
                const int pos = st % 4;
                if (pos == 0) continue;
                if (cfg.density <= 0.25f && pos != 2) continue;
                if (cfg.density <= 0.5f && pos == 1) continue;
                hits.push_back (st);
            }
        }
        else if (move == 6)     // rumble (hard techno): la cola del kick, tres golpes tras cada uno
        {
            std::vector<int> beats;
            for (auto k : kicks) if (k % 4 == 0) beats.push_back (k);
            if (beats.empty()) for (int st = 0; st < total; st += 4) beats.push_back (st);
            const int tail = cfg.density <= 0.25f ? 1 : (cfg.density <= 0.5f ? 2 : 3);
            for (auto b : beats)
                for (int k = 1; k <= tail && b + k < total; ++k) hits.push_back (b + k);
        }
        else if (move == 9)     // reverse bass (hardstyle): bum-ba-ba, la cola del kick a contratiempo en cada tiempo
        {
            for (int st = 0; st < total; st += 4)
            {
                if (cfg.density > 0.75f) hits.push_back (st + 1);
                hits.push_back (st + 2);
                if (cfg.density > 0.25f) hits.push_back (st + 3);
            }
        }
        else if (move == 8)     // hipnótico (progressive): corchea a contratiempo en pedal
        {
            for (int st = 2; st < total; st += 4) hits.push_back (st);
            if (cfg.density > 0.6f) for (int st = 3; st < total; st += 16) hits.push_back (st);   // empujón al principio del compás
        }
        else
        {
            if (cfg.toggle || move == 5)
            {
                hits = kicks;
                // Siguiendo al kick la densidad también se nota: poca = solo algunos kicks; mucha = corcheas entre kicks.
                if (! hits.empty() && cfg.density < 0.3f)
                    hits.erase (std::remove_if (hits.begin(), hits.end(), [&] (int st) { return st % 16 != 0 && rng.nextFloat() < (0.3f - cfg.density) * 2.5f; }), hits.end());
                if (! hits.empty() && cfg.density > 0.6f)
                    for (int st = 2; st < total; st += 4)
                        if (std::find (kicks.begin(), kicks.end(), st) == kicks.end() && rng.nextFloat() < (cfg.density - 0.6f) * 2.0f)
                            hits.push_back (st);
            }
            if (hits.empty())
            {
                auto bar = rhythm (cfg.density, rng, true);
                for (int b = 0; b < s.bars; ++b) for (auto st : bar) hits.push_back (b * 16 + st);
            }
            for (auto& c : prog) hits.push_back (c.start);       // siempre suena en el cambio de acorde
        }
        std::sort (hits.begin(), hits.end());
        hits.erase (std::unique (hits.begin(), hits.end()), hits.end());

        const int tonic = Theory::fitRange (lo + ((s.key.root - lo) % 12 + 12) % 12, lo, juce::jmin (hi, lo + 14));
        int arpIndex = 0, arpChord = -1;
        // Arpegio: figura propia de cada bajo (empieza en la raíz y sigue por notas del acorde al azar, sin repetir seguidas).
        std::vector<int> arpFigure { 0 };
        {
            const int len = cfg.density > 0.6f ? 4 + rng.nextInt (3) : 3 + rng.nextInt (2);
            while ((int) arpFigure.size() < len)
            {
                const int c = rng.nextInt (6);   // 0 raíz, 1 octava, 2 quinta, 3 tercera+8.ª, 4 quinta+8.ª, 5 séptima
                if (c != arpFigure.back()) arpFigure.push_back (c);
            }
        }
        // Rodante: cuando no es la raíz, a veces octava, a veces quinta o séptima (elegido por cada bajo).
        const float rollFifth = 0.1f + rng.nextFloat() * 0.25f;
        for (size_t i = 0; i < hits.size(); ++i)
        {
            const int st = hits[i];
            const int next = i + 1 < hits.size() ? hits[i + 1] : total;
            auto& chord = Theory::chordAt (prog, st);
            int pitch = Theory::fitRange (lo + ((chord.root - lo) % 12 + 12) % 12, lo, hi);

            if (move == 6)      // rumble: siempre la tónica grave, con velocity que cae como una cola
            {
                const int k = st % 4;
                const int vel = k == 1 ? 104 : (k == 2 ? 88 : 72);
                t.notes.push_back ({ st, 1, tonic, humanize (vel, rng) });
                continue;
            }
            if (move == 9)      // reverse bass: raíz del acorde, fuerte en la corchea y cayendo en la semicorchea
            {
                const int k = st % 4;
                t.notes.push_back ({ st, 1, pitch, humanize (k == 2 ? 112 : (k == 3 ? 96 : 84), rng) });
                continue;
            }
            if (move == 7)      // arpegio de acorde: raíz, octava, quinta (y tercera con más densidad)
            {
                if (chord.start != arpChord) { arpIndex = 0; arpChord = chord.start; }
                const int third = chord.intervals.size() > 1 ? chord.intervals[1] : 3;
                const int fifth = chord.intervals.size() > 2 ? chord.intervals[2] : 7;
                const int seventh = chord.intervals.size() > 3 ? chord.intervals[3] : 10;
                const int offsets[] = { 0, 12, fifth, third + 12, fifth + 12, seventh };
                pitch = Theory::fitRange (pitch + offsets[arpFigure[(size_t) arpIndex++ % arpFigure.size()]], lo, hi);
                const int len = longNotes ? juce::jmax (1, next - st) : 1;
                t.notes.push_back ({ st, len, pitch, humanize (st % 4 == 2 ? 100 : 84, rng) });
                continue;
            }
            if (move == 8)      // hipnótico: pedal en la raíz y respuesta de octava al final de la frase
            {
                const bool lastBeatOfPhrase = (st % 32) >= 28 || (s.bars < 2 && (st % 16) >= 12);
                if (lastBeatOfPhrase) pitch = Theory::fitRange (pitch + 12, lo, hi);
                const int len = longNotes ? juce::jmax (1, next - st) : juce::jlimit (1, 2, next - st);
                t.notes.push_back ({ st, len, pitch, humanize (st % 16 == 2 ? 104 : 92, rng) });
                continue;
            }

            if ((move == 1 || move == 4) && st != chord.start && rng.nextBool())
                pitch = Theory::fitRange (pitch + (move == 4 && rng.nextFloat() < rollFifth ? pick ({ 7, 7, 10, 3 }, rng.nextInt (4)) : 12), lo, hi);
            if (move == 5 && st != chord.start && rng.nextFloat() < 0.3f) pitch = Theory::fitRange (pitch + 12, lo, hi);   // salto de 808
            if (move == 2 && st != chord.start)
            {
                // Caminante: notas de paso hacia el siguiente acorde.
                auto& nextChord = Theory::chordAt (prog, juce::jmin (total - 1, next));
                int target = Theory::fitRange (lo + ((nextChord.root - lo) % 12 + 12) % 12, lo, hi);
                pitch = scaleStep (target, target > pitch ? -1 : 1, s.key);
                if (rng.nextFloat() < 0.4f) pitch = Theory::nearestChordTone (pitch, chord);
            }

            int len = longNotes || move == 5 ? juce::jmax (1, next - st) : juce::jlimit (1, 2, next - st);
            if ((move == 3 || move == 4) && ! longNotes) len = juce::jlimit (1, move == 3 ? 2 : 1, next - st);
            int vel = strong (st) ? 105 : 85;
            if (move == 4) vel = st % 4 == 2 ? 104 : 82;      // rodante: empuja la corchea a contratiempo
            t.notes.push_back ({ st, len, pitch, humanize (vel, rng) });
        }

        // 2.0.61 (#51): frase del bajo. Antes de cada cambio de acorde, la última nota hace de nota de paso hacia la raíz
        // del siguiente (por grado) o salta a la octava; cada bajo elige una de las dos (o ninguna) y no siempre lo hace.
        // No se toca el reverse bass de hardstyle ni el rumble: siguen al kick.
        if (move != 6 && move != 9 && ! t.notes.empty())
        {
            const int approach = rng.nextInt (10) < 3 ? 0 : (rng.nextInt (10) < 6 ? 1 : 2);   // 0 ninguna, 1 de paso, 2 octava
            if (approach != 0)
                for (size_t ci = 1; ci < prog.size(); ++ci)
                {
                    const int change = prog[ci].start;
                    if (change <= 0 || rng.nextFloat() > 0.7f) continue;
                    Note* last = nullptr;
                    for (auto& n : t.notes) if (n.step < change && n.step >= change - 4 && n.step != prog[ci - 1].start) last = &n;
                    if (last == nullptr) continue;
                    const int target = Theory::fitRange (lo + ((prog[ci].root - lo) % 12 + 12) % 12, lo, hi);
                    if (approach == 1) last->pitch = Theory::fitRange (scaleStep (target, last->pitch > target ? 1 : -1, s.key), lo, hi);
                    else last->pitch = Theory::fitRange (last->pitch + 12, lo, hi);
                    last->length = juce::jmin (last->length, change - last->step);
                }
        }
        return t;
    }

    // ------------------------------------------------------------------ acordes y pad
    Track chords (const SongSettings& s, const Theory::Progression& prog, juce::Random& rng)
    {
        auto& cfg = s.instruments[(size_t) Instrument::Chords];
        const auto range = s.rangeFor (Instrument::Chords);
        const int lo = range.first, hi = range.second;
        Track t { Instrument::Chords, {}, false };
        std::vector<int> prev;
        // Tipo de acorde: el extra (o la regla del género) manda sobre el menú Voicing.
        const int typeExtra = RhythmOptions::effectiveExtra (s, Instrument::Chords, -1, 2);
        const int chordType = typeExtra >= 2 ? typeExtra - 2 : cfg.optionA;

        for (auto& c : prog)
        {
            Theory::Chord rich = c;
            rich.intervals = chordIntervals (c, chordType, s.key);
            auto notes = Theory::voicing (rich, (int) rich.intervals.size(), lo, hi, cfg.toggle ? prev : std::vector<int>());
            prev = notes;

            const int rhythmType = eff (cfg.optionB, genreFor (s.style).chordRhythm);
            if (rhythmType == 0)                 // sostenido
            {
                // Densidad: poca = acorde corto al empezar; mucha = se vuelve a tocar cada medio compás o cada tiempo.
                const int every = cfg.density > 0.85f ? 4 : cfg.density > 0.65f ? 8 : c.length;
                const int len = cfg.density < 0.3f ? juce::jmax (4, c.length / 2) : every;
                for (int st = c.start; st < c.start + c.length; st += every)
                    for (auto p : notes) t.notes.push_back ({ st, juce::jmin (len, c.start + c.length - st), p, humanize (st == c.start ? 80 : 72, rng) });
            }
            else if (rhythmType == 1)            // staccato
            {
                auto bar = rhythm (cfg.density, rng, true);
                for (int st = c.start; st < c.start + c.length; ++st)
                    if (std::find (bar.begin(), bar.end(), st % 16) != bar.end())
                        for (auto p : notes) t.notes.push_back ({ st, 2, p, humanize (strong (st) ? 95 : 80, rng) });
            }
            else                                  // arpegiado
            {
                const int rate = cfg.density > 0.6f ? 1 : 2;
                int k = 0;
                for (int st = c.start; st < c.start + c.length; st += rate, ++k)
                    t.notes.push_back ({ st, rate, notes[(size_t) k % notes.size()], humanize (strong (st) ? 90 : 75, rng) });
            }
        }
        return t;
    }

    Track pad (const SongSettings& s, const Theory::Progression& prog, juce::Random& rng)
    {
        auto& cfg = s.instruments[(size_t) Instrument::Pad];
        const auto range = s.rangeFor (Instrument::Pad);
        const int lo = range.first, hi = range.second;
        const int total = s.bars * kCoarseStepsPerBar;
        Track t { Instrument::Pad, {}, false };
        const int voicesExtra = RhythmOptions::effectiveExtra (s, Instrument::Pad, -1, 3);
        const int voices = voicesExtra >= 2 ? voicesExtra + 1 : 3 + cfg.optionB;
        std::vector<int> prev;

        auto place = [&] (const Theory::Chord& c, int start, int length)
        {
            Theory::Chord rich = c;
            rich.intervals = chordIntervals (c, voices >= 4 ? 1 : 0, s.key);
            auto notes = Theory::voicing (rich, voices, lo, hi, cfg.toggle ? prev : std::vector<int>());
            prev = notes;
            // Densidad: mucha = el acorde se vuelve a tocar cada medio compás (o cada tiempo); poca = acordes de 2 compases.
            const int every = cfg.density > 0.85f ? 4 : cfg.density > 0.65f ? 8 : length;
            for (int st = start; st < start + length; st += every)
                for (auto p : notes) t.notes.push_back ({ st, juce::jmin (every, start + length - st), p, humanize (65 + (int) (cfg.density * 20), rng) });
        };

        if (cfg.optionA == 0 && cfg.density >= 0.3f)
            for (auto& c : prog) place (c, c.start, c.length);
        else
        {
            const int span = cfg.optionA == 1 && cfg.density >= 0.3f ? 16 : 32;
            for (int st = 0; st < total; st += span)
                place (Theory::chordAt (prog, st), st, juce::jmin (span, total - st));
        }
        return t;
    }

    // ------------------------------------------------------------------ melodías
    std::vector<Note> motif (const SongSettings& s, const Theory::Progression& prog, int startStep, int lenSteps,
                             int lo, int hi, float density, int style, juce::Random& rng, int& pitch)
    {
        std::vector<Note> out;
        int st = startStep;
        while (st < startStep + lenSteps)
        {
            int len;
            if (style == 1)      len = rng.nextFloat() < 0.7f ? 1 : 2;                       // rítmico
            else if (style == 2) len = 4 + rng.nextInt (5);                                  // espaciado
            else                 len = pick ({ 1, 2, 2, 2, 3, 4, 4, 6 }, rng.nextInt (8));   // melódico

            const bool rest = rng.nextFloat() > 0.35f + density * 0.6f;
            if (! rest)
            {
                auto& chord = Theory::chordAt (prog, st);
                int move = pick ({ -2, -1, -1, 0, 1, 1, 2, 3, -3 }, rng.nextInt (9));
                pitch = scaleStep (pitch, move == 0 ? 1 : move, s.key);
                if (strong (st)) pitch = Theory::nearestChordTone (pitch, chord);
                if (pitch > hi) pitch = scaleStep (pitch, -3, s.key);
                if (pitch < lo) pitch = scaleStep (pitch, 3, s.key);
                pitch = Theory::fitRange (Theory::snapToScale (pitch, s.key), lo, hi);
                out.push_back ({ st, juce::jmin (len, startStep + lenSteps - st), pitch, humanize (strong (st) ? 100 : 82, rng) });
            }
            st += len;
        }
        if (out.empty())   // con densidad muy baja, al menos una nota que abra la frase
            out.push_back ({ startStep, juce::jmin (4, lenSteps), Theory::fitRange (Theory::nearestChordTone (pitch, Theory::chordAt (prog, startStep)), lo, hi), 95 });
        return out;
    }

    Track lead (const SongSettings& s, const Theory::Progression& prog, juce::Random& rng)
    {
        auto& cfg = s.instruments[(size_t) Instrument::Lead];
        const auto range = s.rangeFor (Instrument::Lead);
        const int lo = range.first, hi = range.second;
        const int total = s.bars * kCoarseStepsPerBar;
        Track t { Instrument::Lead, {}, false };
        int pitch = Theory::nearestChordTone ((lo + hi) / 2, prog.front());
        const int style = eff (cfg.optionB, genreFor (s.style).leadStyle);

        if (cfg.toggle && s.bars > 1)
        {
            // Motivo de un compás que se repite adaptándose a cada acorde; el último compás responde.
            auto m = motif (s, prog, 0, 16, lo, hi, cfg.density, style, rng, pitch);
            // 2.0.60: el motivo se repite, pero en las repeticiones pares cambia la cola (último tiempo): en el compás 2
            // sube o baja y en el 4 de cada frase va al contrario, como pregunta y respuesta. El último compás responde.
            const int tailShift = pick ({ 2, -2, 3, -1 }, rng.nextInt (4));
            for (int b = 0; b < s.bars; ++b)
            {
                const bool answerBar = b > 0 && b == s.bars - 1;
                if (answerBar)
                {
                    auto answer = motif (s, prog, b * 16, 16, lo, hi, cfg.density, style, rng, pitch);
                    t.notes.insert (t.notes.end(), answer.begin(), answer.end());
                    continue;
                }
                for (auto n : m)
                {
                    if (b % 2 == 1 && n.step % 16 >= 12)   // en el compás 4 de cada frase la cola va al revés (pregunta y respuesta)
                        n.pitch = Theory::fitRange (scaleStep (n.pitch, b % 4 == 3 ? -tailShift : tailShift, s.key), lo, hi);
                    n.step += b * 16;
                    if (strong (n.step)) n.pitch = Theory::fitRange (Theory::nearestChordTone (n.pitch, Theory::chordAt (prog, n.step)), lo, hi);
                    t.notes.push_back (n);
                }
            }
        }
        else
            t.notes = motif (s, prog, 0, total, lo, hi, cfg.density, style, rng, pitch);
        return t;
    }

    Track pluck (const SongSettings& s, const Theory::Progression& prog, juce::Random& rng)
    {
        auto& cfg = s.instruments[(size_t) Instrument::Pluck];
        const auto range = s.rangeFor (Instrument::Pluck);
        const int lo = range.first, hi = range.second;
        Track t { Instrument::Pluck, {}, false };
        const int rate = cfg.optionB == 0 ? 2 : 1;
        // Cada pluck lleva su propia figura de arpegio (orden de las notas del acorde) y su propio ritmo de un compás,
        // elegidos al azar: así dos proyectos con los mismos acordes no suenan al mismo arpegio de manual.
        const int figureLen = 4 + rng.nextInt (5);              // de 4 a 8 notas antes de repetirse
        std::vector<int> figure;                                // índices en las notas del acorde (+10 = octava arriba)
        {
            int idx = rng.nextInt (3);
            for (int i = 0; i < figureLen; ++i)
            {
                figure.push_back (idx + (rng.nextFloat() < 0.15f ? 10 : 0));
                idx = juce::jlimit (0, 4, idx + pick ({ 1, 1, -1, 2, -2, 1, -1, 0 }, rng.nextInt (8)));
            }
        }
        std::vector<bool> barRhythm ((size_t) (16 / rate), true);   // huecos fijos en el compás (siempre suena el 1)
        for (size_t i = 1; i < barRhythm.size(); ++i) barRhythm[i] = rng.nextFloat() < 0.62f + cfg.density * 0.3f;

        for (auto& c : prog)
        {
            auto notes = Theory::voicing (c, 3, lo, hi - 12, {});
            if (cfg.toggle) { auto n = notes.size(); for (size_t i = 0; i < n; ++i) notes.push_back (notes[i] + 12); }
            std::vector<int> seq = notes;

            if (eff (cfg.optionA, genreFor (s.style).pluckPattern) == 0)   // arpegio
            {
                int k = rng.nextFloat() < 0.5f ? rng.nextInt (figureLen) : 0;   // a veces la figura entra por otro punto
                for (int st = c.start; st < c.start + c.length; st += rate)
                {
                    if (! barRhythm[(size_t) ((st % 16) / rate) % barRhythm.size()]) continue;
                    const int f = figure[(size_t) k++ % figure.size()];
                    const int idx = f % 10;
                    int p = notes[(size_t) idx % notes.size()] + (f >= 10 || idx >= (int) notes.size() ? 12 : 0);
                    if (! strong (st) && rng.nextFloat() < 0.12f) p = scaleStep (p, rng.nextBool() ? 1 : -1, s.key);   // nota de paso
                    t.notes.push_back ({ st, rate, Theory::fitRange (p, lo, hi), humanize (strong (st) ? 95 : 78, rng) });
                }
            }
            else                     // rítmico: tresillo 3-3-2
            {
                static const int pattern[] = { 0, 3, 6, 8, 11, 14 };
                for (int st = c.start; st < c.start + c.length; ++st)
                    if (std::find (std::begin (pattern), std::end (pattern), st % 16) != std::end (pattern)
                        && rng.nextFloat() < 0.6f + cfg.density * 0.4f)
                        t.notes.push_back ({ st, 1, seq[(size_t) rng.nextInt ((int) seq.size())], humanize (90, rng) });
            }
        }
        return t;
    }

    Track synth (const SongSettings& s, const Theory::Progression& prog, juce::Random& rng)
    {
        auto& cfg = s.instruments[(size_t) Instrument::Synth];
        const auto range = s.rangeFor (Instrument::Synth);
        const int lo = range.first, hi = range.second;
        const int total = s.bars * kCoarseStepsPerBar;
        Track t { Instrument::Synth, {}, false };
        const int noteLen = cfg.optionB == 0 ? 1 : 3;
        const int role = eff (cfg.optionA, genreFor (s.style).synthRole);

        if (role == 0)          // riff de un compás repetido
        {
            auto bar = rhythm (cfg.density, rng, cfg.toggle);
            int pitch = Theory::nearestChordTone ((lo + hi) / 2 - 6, prog.front());
            std::vector<int> offsets;
            for (size_t i = 0; i < bar.size(); ++i) offsets.push_back (pick ({ 0, 0, 2, -1, 4, 1, -2 }, rng.nextInt (7)));
            for (int b = 0; b < s.bars; ++b)
                for (size_t i = 0; i < bar.size(); ++i)
                {
                    const int st = b * 16 + bar[i];
                    auto& chord = Theory::chordAt (prog, st);
                    int root = Theory::nearestChordTone (pitch, chord);
                    int p = Theory::fitRange (scaleStep (root, offsets[i] == 0 ? 0 : offsets[i], s.key), lo, hi);
                    if (offsets[i] == 0) p = Theory::fitRange (root, lo, hi);
                    t.notes.push_back ({ st, noteLen, p, humanize (95, rng) });
                }
        }
        else if (role == 3)         // pito (newstyle de la Masía): agudo, cromático, galope 1-3-4, caída al final
        {
            // Por tiempo: golpe, hueco, golpe, golpe. Menos densidad = sin el 4.º; más = también el 2.º a veces.
            std::vector<int> bar;
            for (int beat = 0; beat < 4; ++beat)
            {
                bar.push_back (beat * 4);
                bar.push_back (beat * 4 + 2);
                if (cfg.density > 0.3f && beat != 3) bar.push_back (beat * 4 + 3);
                if (cfg.density > 0.8f && beat == 1) bar.push_back (beat * 4 + 1);
            }
            std::sort (bar.begin(), bar.end());
            // Motivo nuevo en cada variación sobre la raíz R del acorde (en el registro del pito): pasos cromáticos
            // de -2 a +5 semitonos alrededor de R (3 = la tercera del acorde). Un compás pregunta (A) y el
            // siguiente responde (A con el final cambiado), para que tenga frase sin copiar ningún pito conocido.
            auto walk = [&rng] (std::vector<int>& m, size_t from)
            {
                int cur = from == 0 ? pick ({ 0, 3, 3, 5, 2 }, rng.nextInt (5)) : m[from - 1];
                for (size_t i = from; i < m.size(); ++i)
                {
                    if (i > 0) cur = juce::jlimit (-2, 5, cur + pick ({ -1, -1, 1, 1, -2, 2, 0, 3, -3 }, rng.nextInt (9)));
                    m[i] = cur;
                }
            };
            std::vector<int> motifA (bar.size()), motifB;
            walk (motifA, 0);
            motifB = motifA;
            walk (motifB, motifB.size() / 2 + (size_t) rng.nextInt (2));
            for (int b = 0; b < s.bars; ++b)
            {
                const bool phraseEnd = (b % 4 == 3) || b == s.bars - 1;
                for (size_t i = 0; i < bar.size(); ++i)
                {
                    const int st = b * 16 + bar[i];
                    auto& chord = Theory::chordAt (prog, st);
                    const int third = chord.intervals.size() > 1 ? chord.intervals[1] : 3;
                    const int base = hi - 14;                                   // el rango del pito ya va subido
                    int r = base + ((chord.root - base) % 12 + 12) % 12;        // raíz cerca de la parte alta
                    if (r > base + 6) r -= 12;
                    int off = (b % 2 == 0 ? motifA : motifB)[i];
                    if (off == 3) off = third;                                   // la tercera del acorde (menor o mayor)
                    int p = r + off;
                    const bool last = i == bar.size() - 1;
                    if (last) p = phraseEnd ? r + 7 : r - 14;                    // caída (o subida al cerrar la frase)
                    const int len = last ? 2 : 1;
                    t.notes.push_back ({ st, len, p, humanize (bar[i] % 4 == 0 ? 118 : 104, rng) });
                }
            }
        }
        else if (role == 1)         // stabs
        {
            std::vector<int> bar = cfg.toggle ? std::vector<int> { 3, 6, 10, 14 } : std::vector<int> { 2, 6, 10, 14 };
            if (cfg.density > 0.6f) bar.push_back (cfg.toggle ? 11 : 12);
            for (int st = 0; st < total; ++st)
                if (std::find (bar.begin(), bar.end(), st % 16) != bar.end() && rng.nextFloat() < 0.5f + cfg.density * 0.5f)
                    for (auto p : Theory::voicing (Theory::chordAt (prog, st), 3, lo + 12, hi, {}))
                        t.notes.push_back ({ st, noteLen, p, humanize (92, rng) });
        }
        else                        // contramelodía de notas largas
        {
            int pitch = Theory::nearestChordTone (lo + 14, prog.front());
            for (int st = 0; st < total;)
            {
                // Duraciones y saltos al azar (no siempre a ritmo de acorde): cada contramelodía es distinta.
                int len = cfg.density > 0.5f ? pick ({ 4, 4, 6, 2, 8 }, rng.nextInt (5)) : pick ({ 8, 8, 6, 12, 4 }, rng.nextInt (5));
                len = juce::jmax (2, juce::jmin (len, total - st));
                auto& chord = Theory::chordAt (prog, st);
                pitch = Theory::fitRange (Theory::nearestChordTone (scaleStep (pitch, pick ({ 1, -1, 2, -2, 1, -1, 3 }, rng.nextInt (7)), s.key), chord), lo, hi - 12);
                t.notes.push_back ({ st + (cfg.toggle ? 2 : 0), len - (cfg.toggle ? 2 : 0), pitch, humanize (78, rng) });
                st += len;
            }
        }
        return t;
    }
}

const GenreProfile& genreFor (const juce::String& style)
{
    // Los géneros están en Resources/estilos/*.json (Style.cpp).
    return Style::find (style).profile;
}

std::vector<std::pair<juce::String, juce::StringArray>> styleFamilies()
{
    std::vector<std::pair<juce::String, juce::StringArray>> out;
    for (auto& name : availableStyles())
    {
        const auto& p = genreFor (name);
        auto it = std::find_if (out.begin(), out.end(), [&p] (const std::pair<juce::String, juce::StringArray>& f) { return f.first == p.family; });
        if (it == out.end()) { out.push_back ({ p.family, {} }); it = out.end() - 1; }
        it->second.add (name);
    }
    static const char* const order[] = { "Hip-hop y urbano", "House y techno", "Hardcore", "Otros" };
    auto rank = [] (const juce::String& f) { for (int i = 0; i < 4; ++i) if (f == U (order[i])) return i; return 4; };
    std::stable_sort (out.begin(), out.end(), [&rank] (const std::pair<juce::String, juce::StringArray>& x, const std::pair<juce::String, juce::StringArray>& y)
                      { return rank (x.first) < rank (y.first); });
    return out;
}

bool genreUses (const juce::String& style, Instrument t, int piece)
{
    const auto& p = genreFor (style);
    if (p.uses.isEmpty()) return true;
    const auto ids = juce::StringArray::fromTokens (p.uses, " ", {});
    if (t == Instrument::Drums)
    {
        if (piece < 0)      // el kit: si usa alguna pieza
        {
            for (auto& pc : DrumMap::all()) if (ids.contains (pc.id)) return true;
            return false;
        }
        return ids.contains (DrumMap::all()[(size_t) piece].id);
    }
    return ids.contains (infoFor (t).id);
}

int applyGenreTracks (SongSettings& s)
{
    int on = 0;
    for (int i = 0; i < DrumMap::kNumPieces; ++i)
        on += (s.pieces[(size_t) i].enabled = genreUses (s.style, Instrument::Drums, i)) ? 1 : 0;
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums)
            on += (s.instruments[(size_t) info.type].enabled = genreUses (s.style, info.type)) ? 1 : 0;
    return on;
}

float genreSwing (const juce::String& style) { return Style::drumsFor (style).swing; }
int swingChoices() { return (int) LiveTweaks::swingValues().size(); }
int nearestSwing (float amount)
{
    int best = 0;
    for (int i = 1; i < swingChoices(); ++i)
        if (std::abs (LiveTweaks::swingValues()[(size_t) i] - amount) < std::abs (LiveTweaks::swingValues()[(size_t) best] - amount)) best = i;
    return best;
}

juce::StringArray availableStyles()
{
    juce::StringArray a;
    for (auto& g : Style::genres()) a.add (g.profile.name);
    return a;
}

// ============================================================================= API pública

namespace RuleGenerator
{
Theory::Progression progressionFor (const SongSettings& s, juce::Random& rng)
{
    auto p = Theory::parse (s.chordsText, s.bars);
    return p.empty() ? Style::automaticProgression (s, rng) : p;
}

float swingFor (const SongSettings& s)
{
    if (s.swing < 0)    // el swing propio del género (0 en techno, house... y hardcore), más lo que pone la emoción
    {
        const auto* p = Mood::find (s.mood);
        return juce::jlimit (0.0f, 0.5f, genreSwing (s.style) + (p != nullptr ? p->swing : 0.0f));
    }
    return LiveTweaks::swingValues()[(size_t) juce::jlimit (0, (int) swingChoices() - 1, s.swing)];
}

Track toFine (const Track& coarse)
{
    Track t = coarse;
    for (auto& n : t.notes) { n.step *= kSixteenth; n.length *= kSixteenth; }
    return t;
}

Track toCoarse (const Track& fine)
{
    Track t = fine;
    for (auto& n : t.notes)
    {
        n.step = (n.step + kSixteenth / 2) / kSixteenth;
        n.length = juce::jmax (1, (n.length + kSixteenth / 2) / kSixteenth);
    }
    return t;
}

void snapToGrid (Track& t, int cell)
{
    if (cell <= 1) return;
    for (auto& n : t.notes)
    {
        const int end = n.step + n.length;
        n.step = (int) std::lround ((double) n.step / cell) * cell;
        n.length = juce::jmax (cell, (int) std::lround ((double) (end - n.step) / cell) * cell);
    }
    std::vector<Note> out;
    for (auto& n : t.notes)
    {
        bool dup = false;
        for (auto& o : out) if (o.step == n.step && o.pitch == n.pitch) { dup = true; o.velocity = juce::jmax (o.velocity, n.velocity); }
        if (! dup) out.push_back (n);
    }
    t.notes = std::move (out);
}

void finish (Track& t, const SongSettings& s, const Theory::Progression& prog, const Track* fineDrums, juce::Random& rng, int gridSteps)
{
    gridSteps = validStepsPerBar (gridSteps);
    correct (t, s, s.bars * gridSteps);
    const int mul = kStepsPerBar / gridSteps;
    for (auto& n : t.notes) { n.step *= mul; n.length *= mul; }
    // El patrón base cae en la rejilla elegida (8 = corcheas, 12 y 24 = tresillos...). Los adornos del botón "Más"
    // (tresillos, redobles, fusas) se añaden después, como con 16.
    const int cell = s.gridCell();
    if (cell > 1 && kSixteenth % cell != 0) snapToGrid (t, cell);
    RhythmShaper::shape (t, s, prog, fineDrums, rng);
    // Rejillas finas (32 o más): algún golpe doble de charles en el medio paso, para que se note la rejilla.
    if (t.type == Instrument::Drums && cell < kSixteenth && ! s.instruments[(size_t) Instrument::Drums].locked)
    {
        const int offset = juce::jmax (cell, (int) std::lround ((double) kSixteenth / 2 / cell) * cell);
        std::vector<Note> extra;
        for (auto& n : t.notes)
        {
            if (n.pitch != DrumMap::noteFor ("hat") && n.pitch != DrumMap::noteFor ("shaker")) continue;
            if (rng.nextFloat() > 0.12f) continue;
            bool busy = false;
            for (auto& o : t.notes) if (o.pitch == n.pitch && o.step > n.step && o.step < n.step + kSixteenth) busy = true;
            if (! busy) extra.push_back ({ n.step + offset, juce::jmin (n.length, offset), n.pitch, juce::jmax (30, n.velocity - 30) });
        }
        t.notes.insert (t.notes.end(), extra.begin(), extra.end());
        std::sort (t.notes.begin(), t.notes.end(), [] (const Note& a, const Note& b) { return a.step < b.step; });
    }
    correct (t, s, s.bars * kStepsPerBar);
}

}

// ============================================================================= Variedad entre variaciones
// Cada variación (1-8) aplica una "receta" distinta sobre el patrón base, para que no salgan iguales
// cuando el estilo es muy fijo (kick a negras, rumble, clap en 2 y 4...). La 1 es siempre el patrón base.
namespace
{
    juce::int64 trackSeed (juce::int64 seed, Instrument t) { return seed ^ (juce::int64) (0x9E3779B97F4A7C15ull * (juce::uint64) ((int) t + 1)); }

enum Recipe { RBase, RFill, RSync, RBreak, RResponse, RGhosts, RRoll, RFillSync, kNumRecipes };

    juce::String recipeName (int r)
    {
        switch (r)
        {
            case RFill:     return "relleno al final de frase";
            case RSync:     return U ("síncopas");
            case RBreak:    return "corte al final";
            case RResponse: return "pregunta y respuesta";
            case RGhosts:   return "acentos y fantasmas";
            case RRoll:     return "redoble";
            case RFillSync: return U ("relleno y síncopas");
            default:        return {};
        }
    }

    // Carácter de cada variación (2.0.60, pedido de Pablo: 4 variaciones claramente distintas y con nombre).
    // El número es la receta (mismo orden que Recipe); Llena y Sobria además cambian la densidad.
    juce::String characterName (int c)
    {
        switch (c)
        {
            case RFill:     return "Llena";
            case RSync:     return U ("Síncopas");
            case RBreak:    return "Sobria";
            case RResponse: return "Pregunta y respuesta";
            case RGhosts:   return "Fantasmas";
            case RRoll:     return "Redoble";
            case RFillSync: return U ("Relleno y síncopas");
            default:        return "Recta";
        }
    }

    void applyCharacter (SongSettings& s, int c)
    {
        const float shift = c == RFill ? 0.2f : c == RBreak ? -0.25f : 0.0f;
        if (shift == 0.0f) return;
        // La Sobria no baja de 0,3 (por debajo, las líneas melódicas se quedan en 4-6 notas); si ya estaba más baja, se respeta.
        for (auto& cfg : s.instruments)
            if (! cfg.locked) cfg.density = juce::jlimit (juce::jmin (cfg.density, 0.3f), 1.0f, cfg.density + shift);
        for (auto& p : s.pieces) p.density = juce::jlimit (0.05f, 1.0f, p.density + shift);
    }

    bool hasStep (const std::vector<Note>& lane, int st)
    {
        return std::any_of (lane.begin(), lane.end(), [st] (const Note& n) { return n.step == st; });
    }
    void addHit (std::vector<Note>& lane, int st, int pitch, int vel, int total)
    {
        if (st >= 0 && st < total && ! hasStep (lane, st)) lane.push_back ({ st, 1, pitch, juce::jlimit (20, 127, vel) });
    }

    // Una pieza de percusión (pasos de semicorchea).
    void varyDrumLane (std::vector<Note>& lane, const juce::String& id, int pitch, int recipe, int bars, juce::Random& rng)
    {
        const int total = bars * 16;
        const int phrase = juce::jmin (4, bars) * 16;
        const bool kick = id == "kick", backbeat = id == "snare" || id == "clap";
        const bool hats = id == "hat" || id == "shaker";
        const int vel = lane.empty() ? 100 : lane.front().velocity;

        auto fill = [&]
        {
            for (int end = phrase; end <= total; end += phrase)
            {
                const int b = end - 4;   // último tiempo de la frase
                if (kick)          { addHit (lane, b + 2, pitch, vel - 10, total); addHit (lane, b + 3, pitch, vel - 5, total); }
                else if (backbeat) for (int k = 0; k < 4; ++k) addHit (lane, b + k, pitch, 70 + k * 12, total);
                else if (hats)     for (int k = 0; k < 4; ++k) addHit (lane, b + k, pitch, vel - 10 + k * 5, total);
                else               { addHit (lane, b + 1, pitch, vel, total); addHit (lane, b + 3, pitch, vel, total); }
            }
        };
        auto sync = [&]
        {
            for (int bar = 0; bar < bars; ++bar)
            {
                const int b = bar * 16;
                if (kick)          { if (bar % 2 == 1) addHit (lane, b + 10, pitch, vel - 15, total); else addHit (lane, b + 14, pitch, vel - 20, total); }
                else if (backbeat) addHit (lane, b + (bar % 2 == 0 ? 7 : 15), pitch, 60, total);
                else if (hats)
                {
                    const auto before = lane.size();
                    addHit (lane, b + 3, pitch, vel - 15, total);
                    addHit (lane, b + 11, pitch, vel - 15, total);
                    if (lane.size() == before && bar % 2 == 1)   // ya estaban todas: se abre aire en los compases pares
                        lane.erase (std::remove_if (lane.begin(), lane.end(), [b] (const Note& n) { return n.step == b + 5 || n.step == b + 13; }), lane.end());
                }
                else               addHit (lane, b + (bar % 2 == 0 ? 6 : 11), pitch, vel, total);
            }
        };

        switch (recipe)
        {
            case RFill:     fill(); break;
            case RSync:     sync(); break;
            case RFillSync: fill(); sync(); break;
            case RBreak:
            {
                // Silencio en la segunda mitad del último compás (el último tiempo si es un loop de 1 compás).
                const int from = total - (bars > 1 ? 8 : 4);
                lane.erase (std::remove_if (lane.begin(), lane.end(), [from] (const Note& n) { return n.step >= from; }), lane.end());
                if (backbeat || hats) addHit (lane, total - 1, pitch, 110, total + 1);   // golpe de vuelta
                break;
            }
            case RResponse:
            {
                // Compases impares: respuesta con el patrón desplazado una corchea en el último tiempo.
                for (int bar = 1; bar < bars; bar += 2)
                {
                    const int b = bar * 16;
                    if (kick) { addHit (lane, b + 6, pitch, vel - 20, total); addHit (lane, b + 15, pitch, vel - 25, total); }
                    else
                    {
                        lane.erase (std::remove_if (lane.begin(), lane.end(), [b] (const Note& n) { return n.step >= b + 12 && n.step < b + 16; }), lane.end());
                        addHit (lane, b + 13, pitch, vel, total);
                        addHit (lane, b + 14, pitch, vel - 10, total);
                    }
                }
                if (bars == 1) sync();
                break;
            }
            case RGhosts:
            {
                // Acentos en el tiempo y notas fantasma una semicorchea antes de los golpes (kick: antes del 2 y del 4).
                for (auto& n : lane) n.velocity = juce::jlimit (20, 127, n.step % 4 == 0 ? vel + 10 : vel - 18);
                for (int bar = 0; bar < bars; ++bar)
                {
                    const int b = bar * 16;
                    if (kick)          { addHit (lane, b + 3, pitch, 55, total); addHit (lane, b + 11, pitch, 55, total); }
                    else if (backbeat) { addHit (lane, b + 3, pitch, 45, total); addHit (lane, b + 9, pitch, 45, total); }
                    else               for (int k = 1; k < 16; k += 4) if (rng.nextFloat() < 0.5f) addHit (lane, b + k, pitch, 45, total);
                }
                break;
            }
            case RRoll:
            {
                // Redoble en el último compás que va creciendo.
                const int b = total - 16;
                if (kick)          for (int k = 8; k < 16; k += 2) addHit (lane, b + k, pitch, vel - 10, total);
                else if (backbeat) for (int k = 8; k < 16; ++k) addHit (lane, b + k, pitch, 60 + (k - 8) * 8, total);
                else if (hats)
                {
                    const auto before = lane.size();
                    for (int k = 0; k < 16; ++k) addHit (lane, b + k, pitch, 55 + k * 3, total);
                    if (lane.size() == before)   // ya era continuo: el último compás va a corcheas
                        lane.erase (std::remove_if (lane.begin(), lane.end(), [b] (const Note& n) { return n.step >= b && n.step % 2 == 1; }), lane.end());
                }
                else               for (int k = 12; k < 16; ++k) addHit (lane, b + k, pitch, vel, total);
                break;
            }
            default: break;
        }
        std::sort (lane.begin(), lane.end(), [] (const Note& a, const Note& c) { return a.step < c.step; });
    }

    void varyDrums (Track& t, const SongSettings& s, int recipe, juce::Random& rng)
    {
        std::vector<Note> out;
        for (size_t i = 0; i < DrumMap::all().size(); ++i)
        {
            auto& piece = DrumMap::all()[i];
            std::vector<Note> lane;
            for (auto& n : t.notes) if (n.pitch == piece.note) lane.push_back (n);
            const juce::String id (piece.id);
            if (s.pieces[i].enabled && ! s.pieces[i].locked && id != "riser")
            {
                if (id == "cymbal")
                {
                    // Crash: al empezar, cada 2 compases o cada 4, y en algunas recetas al final.
                    lane.clear();
                    const int every = recipe % 3 == 0 ? s.bars : (recipe % 3 == 1 ? 2 : 4);
                    for (int b = 0; b < s.bars; b += juce::jmax (1, every)) lane.push_back ({ b * 16, 1, piece.note, 105 });
                    if (recipe == RFill || recipe == RRoll) addHit (lane, s.bars * 16 - 1, piece.note, 95, s.bars * 16);
                }
                else
                    varyDrumLane (lane, id, piece.note, recipe, s.bars, rng);
            }
            out.insert (out.end(), lane.begin(), lane.end());
        }
        std::sort (out.begin(), out.end(), [] (const Note& a, const Note& c) { return a.step < c.step; });
        t.notes = out;
    }

    // Instrumentos melódicos (pasos de semicorchea): variaciones que no cambian la armonía.
    void varyMelodic (Track& t, const SongSettings& s, int recipe)
    {
        if (t.notes.empty()) return;
        const int total = s.bars * 16;
        const int phrase = juce::jmin (4, s.bars) * 16;
        const bool sustained = t.type == Instrument::Chords || t.type == Instrument::Pad;
        auto byStep = [] (const Note& a, const Note& c) { return a.step < c.step || (a.step == c.step && a.pitch < c.pitch); };
        std::sort (t.notes.begin(), t.notes.end(), byStep);

        auto octaveAnswer = [&]
        {
            int k = 0;
            for (auto& n : t.notes)
                if (n.step % 16 >= 8 && (n.step / 16) % 2 == 1 && k++ % 2 == 0) n.pitch += sustained ? 0 : 12;
            if (sustained)   // acordes y pads: segunda mitad de los compases pares, una inversión arriba
                for (auto& n : t.notes) if ((n.step / 16) % 2 == 1 && n.pitch == std::min_element (t.notes.begin(), t.notes.end(), [] (const Note& a, const Note& c) { return a.pitch < c.pitch; })->pitch) n.pitch += 12;
        };
        auto fill = [&]
        {
            for (int end = phrase; end <= total; end += phrase)
            {
                // Última nota antes del final de frase: se repite en semicorcheas subiendo por la escala.
                const Note* last = nullptr;
                for (auto& n : t.notes) if (n.step < end - 4) last = &n;
                if (last == nullptr) continue;
                const Note base = *last;
                t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [end] (const Note& n) { return n.step >= end - 4 && n.step < end; }), t.notes.end());
                for (int k = 0; k < 4; ++k)
                    t.notes.push_back ({ end - 4 + k, 1, sustained ? base.pitch : scaleStep (base.pitch, k, s.key), 80 + k * 10 });
            }
        };

        switch (recipe)
        {
            case RFill:     fill(); break;
            case RSync:
            {
                // Anticipa a la semicorchea anterior las notas que caen en el tiempo 1 de los compases pares.
                bool moved = false;
                for (auto& n : t.notes) if (n.step % 16 == 0 && (n.step / 16) % 2 == 1 && n.step > 0) { n.step -= 1; n.length += 1; moved = true; }
                if (! moved && ! sustained)   // nada en el 1: la última nota de cada compás par sube una octava
                    for (int bar = 1; bar < s.bars; bar += 2)
                    {
                        Note* last = nullptr;
                        for (auto& n : t.notes) if (n.step >= bar * 16 && n.step < bar * 16 + 16) last = &n;
                        if (last != nullptr) last->pitch += 12;
                    }
                break;
            }
            case RFillSync: fill(); octaveAnswer(); break;
            case RBreak:
            {
                const int from = total - (s.bars > 1 ? 8 : 4);
                t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [from] (const Note& n) { return n.step >= from; }), t.notes.end());
                for (auto& n : t.notes) n.length = juce::jmin (n.length, from - n.step);
                break;
            }
            case RResponse: octaveAnswer(); break;
            case RGhosts:
                for (auto& n : t.notes) n.velocity = juce::jlimit (30, 127, n.step % 4 == 0 ? 112 : (n.step % 2 == 0 ? 88 : 64));
                if (! sustained)
                {
                    for (auto& n : t.notes) n.length = 1;
                    if ((int) t.notes.size() >= s.bars * 8)   // línea muy llena: se quitan las semicorcheas "e" de los compases pares
                        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [] (const Note& n) { return n.step % 4 == 1 && (n.step / 16) % 2 == 1; }), t.notes.end());
                }
                break;
            case RRoll:
                if (sustained)   // acordes y pads: el último compás repite el acorde en corcheas
                {
                    std::vector<Note> lastChord;
                    for (auto& n : t.notes) if (n.step <= total - 16 && n.step + n.length > total - 16) lastChord.push_back (n);
                    t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [total] (const Note& n) { return n.step >= total - 16; }), t.notes.end());
                    for (auto& n : t.notes) n.length = juce::jmin (n.length, total - 16 - n.step);
                    for (int st = total - 16; st < total; st += 2)
                        for (auto n : lastChord) { n.step = st; n.length = 1; n.velocity = 70 + (st - total + 16) * 3; t.notes.push_back (n); }
                }
                else             // legato: cada nota dura hasta la siguiente
                    for (size_t i = 0; i + 1 < t.notes.size(); ++i)
                        if (t.notes[i + 1].step > t.notes[i].step) t.notes[i].length = t.notes[i + 1].step - t.notes[i].step;
                break;
            default: break;
        }
        t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [total] (const Note& n) { return n.step < 0 || n.step >= total || n.length <= 0; }), t.notes.end());
        std::sort (t.notes.begin(), t.notes.end(), byStep);
    }
}

namespace RuleGenerator
{
// Ninguna pieza de percusión elegida se queda sin generar (Pablo, 13 dic). Si salió vacía (poca densidad, patrón escaso,
// loop corto para el riser, o una IA que no escribió nada), se pone un golpe en su sitio más probable.
void fillEmptyPieces (Track& t, const SongSettings& s)
{
    if (t.type != Instrument::Drums) return;
    if (s.part != Arrange::Groove && s.part != Arrange::Drop) return;   // en intro, build, break y outro los silencios son a propósito
    const auto& tmpl = s.style.equalsIgnoreCase ("Libre") ? Style::drumsFor ("Libre") : Style::drumsFor (s.style);
    for (size_t i = 0; i < DrumMap::all().size(); ++i)
    {
        auto& piece = DrumMap::all()[i];
        if (! s.pieces[i].enabled || s.pieces[i].locked) continue;
        if (std::any_of (t.notes.begin(), t.notes.end(), [&] (const Note& n) { return n.pitch == piece.note; })) continue;
        const juce::String id (piece.id);
        if (id == "riser")
        {
            const int len = juce::jmin (s.bars * kStepsPerBar, kStepsPerBar);
            t.notes.push_back ({ s.bars * kStepsPerBar - len, len, piece.note, 100 });
            continue;
        }
        auto prob = defaultPattern (id);
        for (auto& lt : tmpl.lanes)
            if (DrumMap::noteFor (lt.piece) == piece.note) prob = lt.prob;
        int best = -1;
        float bestP = 0.0f;
        for (int k = 0; k < 16; ++k) if (prob[(size_t) k] > bestP) { bestP = prob[(size_t) k]; best = k; }
        if (best < 0) best = 14;
        t.notes.push_back ({ best * kSixteenth, kSixteenth, piece.note, 85 });   // un solo golpe: no pisa a la densidad
    }
    std::sort (t.notes.begin(), t.notes.end(), [] (const Note& a, const Note& b) { return a.step < b.step; });
}

Track generateTrack (Instrument type, const SongSettings& s, const Theory::Progression& prog, const Track* drumTrack, juce::Random& rng, int variation)
{
    // Los generadores piensan en semicorcheas; luego se pasa a la rejilla fina y se aplican las opciones rítmicas.
    std::optional<Track> coarseDrums;
    if (drumTrack != nullptr) coarseDrums = toCoarse (*drumTrack);
    const Track* cd = coarseDrums ? &*coarseDrums : nullptr;

    const int recipe = variation % kNumRecipes;
    auto build = [&]
    {
        Track t;
        switch (type)
        {
            case Instrument::Drums:  t = drums (s, rng); break;
            case Instrument::Bass:   t = bass (s, prog, cd, rng); break;
            case Instrument::Chords: t = chords (s, prog, rng); break;
            case Instrument::Pad:    t = pad (s, prog, rng); break;
            case Instrument::Lead:   t = lead (s, prog, rng); break;
            case Instrument::Pluck:  t = pluck (s, prog, rng); break;
            case Instrument::Synth:  t = synth (s, prog, rng); break;
        }
        if (recipe != RBase)
        {
            if (type == Instrument::Drums) varyDrums (t, s, recipe, rng);
            else if (! s.instruments[(size_t) type].locked) varyMelodic (t, s, recipe);
        }
        finish (t, s, prog, drumTrack, rng);
        return t;
    };
    Track t = build();
    // 2.0.61: una línea melódica pobre (menos de 2 notas por compás o que no entra hasta pasado el primer compás) se
    // vuelve a sortear, hasta 8 veces, quedándose con la mejor. Si la densidad está baja a mano, se respeta.
    if ((type == Instrument::Lead || type == Instrument::Pluck || type == Instrument::Synth)
        && s.instruments[(size_t) type].density >= 0.3f && ! s.instruments[(size_t) type].locked)
    {
        auto poor = [&s, type] (const Track& x)
        {
            int first = 1 << 30;
            std::vector<std::set<int>> perBar ((size_t) juce::jmax (1, s.bars));
            std::vector<int> longest ((size_t) juce::jmax (1, s.bars), 0);
            for (auto& n : x.notes)
            {
                first = juce::jmin (first, n.step);
                if (const int b = n.step / kStepsPerBar; b >= 0 && b < s.bars)
                {
                    perBar[(size_t) b].insert (n.step);
                    longest[(size_t) b] = juce::jmax (longest[(size_t) b], n.length);
                }
            }
            // 2.0.62: tampoco vale un compás casi vacío antes del último (se cuentan golpes, no notas: un acorde es
            // un golpe). Lead y pluck: menos de 2 golpes; synth (stabs): ninguno (2.0.63, House Sobria) o, desde la
            // 2.0.64, un solo golpe corto (menos de un tiempo).
            const size_t minHits = type == Instrument::Synth ? 1 : 2;
            bool emptyBar = false;
            for (int b = 0; b + 1 < s.bars; ++b)
            {
                const auto hits = perBar[(size_t) b].size();
                emptyBar |= hits < minHits;
                if (type == Instrument::Synth && hits == 1 && longest[(size_t) b] < kStepsPerBar / 4) emptyBar = true;
            }
            return (int) x.notes.size() < s.bars * 2 || first >= kStepsPerBar || emptyBar;
        };
        for (int tries = 0; tries < 8 && poor (t); ++tries)
        {
            Track again = build();
            if (! poor (again) || again.notes.size() > t.notes.size()) t = std::move (again);
        }
    }
    return t;
}

namespace
{
    // Una ventana de una pista que se repite cada srcBars compases: compases [fromBar, fromBar + bars), desde 0.
    Track windowOf (const Track& src, int srcBars, int fromBar, int bars)
    {
        Track t = src;
        t.notes.clear();
        const int period = juce::jmax (1, srcBars) * kStepsPerBar;
        const int from = fromBar * kStepsPerBar, to = from + bars * kStepsPerBar;
        for (int base = (from / period) * period; base < to; base += period)
            for (auto n : src.notes)
            {
                if (n.step < 0 || n.step >= period) continue;
                n.step += base;
                if (n.step < from || n.step >= to) continue;
                n.step -= from;
                n.length = juce::jmax (1, juce::jmin (n.length, to - from - n.step));
                t.notes.push_back (n);
            }
        return t;
    }
}

// Una variación (o una sección del tema entero) con su semilla y su parte.
static Variation buildVariation (const SongSettings& userSettings, int index, juce::int64 seed, const Variation* locked,
                                 const juce::String& moodOverride, int part, int character = -1)
{
    Variation v;
    v.character = character;
    const int recipe = character >= 0 ? character : index % kNumRecipes;
    v.bars = userSettings.bars;
    v.key = userSettings.key.toString();
    v.seed = seed;
    v.index = index;
    v.part = part;
    // La parte (intro, drop...) cambia la copia de los ajustes; luego descripción, emoción, energía y
    // "Variar estilo", sorteados con la semilla de la variación.
    const auto partUser = Arrange::partSettings (userSettings, part);
    const auto resolved = Mood::resolve (partUser, v.seed, moodOverride);
    SongSettings s = resolved.settings;
    if (character >= 0) applyCharacter (s, character);
    v.mood = resolved.mood;
    v.swing = swingFor (s);
    juce::Random vr (v.seed);
    auto prog = Mood::progression (s, resolved.mood, vr);
    v.chords = Theory::toText (prog);
    v.name = character >= 0 ? userSettings.style + U (" · ") + characterName (character) + (index >= kNumRecipes ? " " + juce::String (index / kNumRecipes + 1) : juce::String())
                            : userSettings.style + " " + juce::String (index + 1);
    if (part != Arrange::Groove) v.name << U (" · ") << Arrange::name (part);
    if (resolved.mood.isNotEmpty()) v.name << U (" · ") << resolved.mood;
    v.description = v.key + U (" · ") + v.chords + U (" · reglas");
    if (part != Arrange::Groove) v.description << U (" · ") << Arrange::name (part);
    if (auto r = recipeName (recipe); r.isNotEmpty()) v.description << U (" · ") << r;
    if (! resolved.picks.isEmpty()) v.description << U (" · ") << resolved.picks.joinIntoString (", ");

    for (auto& info : allInstruments())
    {
        if (! isEnabled (s, info.type)) continue;
        auto& cfg = s.instruments[(size_t) info.type];
        if (info.type != Instrument::Drums && cfg.locked && locked != nullptr)
            if (auto* keep = locked->find (info.type)) { v.tracks.push_back (*keep); continue; }
        juce::Random tr (trackSeed (v.seed, info.type));
        auto t = generateTrack (info.type, s, prog, v.find (Instrument::Drums), tr, recipe);
        Arrange::shapeTrack (t, s, part, s.bars);
        if (info.type == Instrument::Drums) { fillEmptyPieces (t, s); applyLockedPieces (t, s, locked); }
        v.tracks.push_back (std::move (t));
    }
    // Las pistas fijadas mandan: las demás no chocan con ellas.
    if (locked != nullptr)
    {
        const auto fixed = lockedMelodic (s, v);
        if (! fixed.empty())
        {
            int moved = 0;
            for (auto& t : v.tracks)
                if (t.type != Instrument::Drums && ! s.instruments[(size_t) t.type].locked)
                    moved += avoidClashes (t, fixed, prog, s);
            if (moved > 0) v.description << U (" · ") << juce::String (moved) << U (" notas ajustadas a tu pista fijada");
        }
    }
    return v;
}

Variation generateVariation (const SongSettings& userSettings, int index, juce::Random& rng, const Variation* locked, const juce::String& moodOverride, int character)
{
    if (userSettings.part == Arrange::Song) return generateSong (userSettings, index, rng, locked, moodOverride);
    // Cada variación tiene su semilla y cada pista su propio generador aleatorio: así una pista
    // se puede rehacer sola (regenerateTrack) sin que cambien las demás.
    juce::int64 seed = 0;
    do seed = rng.nextInt64(); while (seed == 0);
    return buildVariation (userSettings, index, seed, locked, moodOverride, juce::jlimit (0, (int) Arrange::kNumParts - 1, userSettings.part), character);
}

Variation generateSong (const SongSettings& user, int index, juce::Random& rng, const Variation* locked, const juce::String& moodOverride, juce::int64 seed)
{
    if (seed == 0) do seed = rng.nextInt64(); while (seed == 0);
    const auto plan = Arrange::songPlan (user.bars);
    const int total = Arrange::songBars (user.bars);

    Variation song;
    song.seed = seed;
    song.index = index;
    song.part = Arrange::Song;
    song.bars = total;

    juce::StringArray sections;
    int offset = 0, drops = 0;
    for (auto& sec : plan)
    {
        SongSettings ss = user;
        ss.bars = sec.bars;
        ss.part = sec.part;
        // Las pistas fijadas siguen su curso a lo largo del tema (se repiten si son más cortas).
        std::optional<Variation> secLocked;
        if (locked != nullptr)
        {
            secLocked = Variation();
            secLocked->bars = sec.bars;
            for (auto& t : locked->tracks) secLocked->tracks.push_back (windowOf (t, locked->bars, offset, sec.bars));
        }
        // Mismas semillas: misma tonalidad, acordes, emoción y motivos; el segundo drop con otra receta.
        const int idx = (sec.part == Arrange::Drop && drops++ > 0) ? index + 4 : index;
        auto part = buildVariation (ss, idx, seed, secLocked ? &*secLocked : nullptr, moodOverride, sec.part);

        if (song.tracks.empty() && sections.isEmpty())
        {
            song.key = part.key;
            song.swing = part.swing;
            song.mood = part.mood;
        }
        if (sec.part == Arrange::Drop) song.chords = part.chords;
        for (auto& t : part.tracks)
        {
            auto* dst = song.find (t.type);
            if (dst == nullptr)
            {
                Track fresh = t;
                fresh.notes.clear();
                auto pos = std::find_if (song.tracks.begin(), song.tracks.end(), [&t] (const Track& x) { return (int) x.type > (int) t.type; });
                dst = &*song.tracks.insert (pos, std::move (fresh));
            }
            for (auto n : t.notes)
            {
                if (n.step >= sec.bars * kStepsPerBar) continue;
                n.step += offset * kStepsPerBar;
                dst->notes.push_back (n);
            }
        }
        sections.add (Arrange::name (sec.part) + " " + juce::String (sec.bars));
        offset += sec.bars;
    }
    for (auto& t : song.tracks)
        std::sort (t.notes.begin(), t.notes.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });

    song.name = user.style + U (" Tema ") + juce::String (index + 1);
    if (song.mood.isNotEmpty()) song.name << U (" · ") << song.mood;
    song.description = song.key + U (" · ") + song.chords + U (" · reglas · ") + juce::String (total) + U (" compases: ")
                     + sections.joinIntoString (", ");
    return song;
}

std::vector<const Track*> lockedMelodic (const SongSettings& s, const Variation& v)
{
    std::vector<const Track*> r;
    for (auto& t : v.tracks)
        if (t.type != Instrument::Drums && s.instruments[(size_t) t.type].locked && ! t.notes.empty()) r.push_back (&t);
    return r;
}

LockedHarmony harmonyFromLocked (const SongSettings& s, const Variation& locked)
{
    LockedHarmony h;
    Melody::Source src;
    src.bars = juce::jlimit (1, Melody::kMaxBars, locked.bars);
    for (auto* t : lockedMelodic (s, locked))
    {
        h.from.add (infoFor (t->type).label);
        for (auto& n : t->notes) if (n.step < src.bars * kStepsPerBar) src.notes.push_back (n);
    }
    if (src.notes.size() < 2) return {};
    std::sort (src.notes.begin(), src.notes.end(), [] (const Note& a, const Note& b) { return a.step < b.step; });

    // Si todas sus notas caben en la tonalidad elegida, se respeta (p. ej. una frigia); si no, la detectada.
    int outside = 0;
    for (auto& n : src.notes) outside += s.key.contains (n.pitch) ? 0 : 1;
    const bool keep = outside == 0;
    const auto a = keep ? Melody::analyse (src, s.key) : Melody::analyse (src);
    h.found = ! a.chords.empty();
    h.key = keep ? s.key : a.key;
    h.keptKey = keep;
    h.chords = Theory::toText (a.chords);
    h.bars = src.bars;
    return h;
}

int avoidClashes (Track& t, const std::vector<const Track*>& fixed, const Theory::Progression& prog, const SongSettings& s)
{
    if (fixed.empty() || prog.empty()) return 0;
    const auto range = s.rangeFor (t.type);
    const bool chordal = t.type == Instrument::Chords || t.type == Instrument::Pad;
    const bool melodic = t.type == Instrument::Lead || t.type == Instrument::Synth || t.type == Instrument::Pluck;
    auto clashesAt = [&fixed] (int step, int length, int pitch)
    {
        for (auto* f : fixed)
            for (auto& fn : f->notes)
                if (fn.step < step + length && step < fn.step + fn.length)
                {
                    const int d = ((pitch - fn.pitch) % 12 + 12) % 12;
                    if (d == 1 || d == 11) return true;
                }
        return false;
    };
    auto soundsWith = [&fixed] (int step)
    {
        for (auto* f : fixed)
            for (auto& fn : f->notes)
                if (fn.step <= step && step < fn.step + fn.length) return true;
        return false;
    };

    int changed = 0;
    std::vector<Note> out;
    for (auto n : t.notes)
    {
        if (clashesAt (n.step, n.length, n.pitch))
        {
            const auto& chord = Theory::chordAt (prog, n.step / kSixteenth);
            // Notas del acorde, de la más cercana a la más lejana, dentro del rango.
            std::vector<int> cands;
            for (auto pc : chord.pitchClasses())
                for (int oct = -1; oct <= 1; ++oct)
                {
                    const int c = (n.pitch / 12 + oct) * 12 + pc;
                    if (c >= range.first - 12 && c <= range.second + 12) cands.push_back (c);
                }
            std::sort (cands.begin(), cands.end(), [&n] (int a, int b) { return std::abs (a - n.pitch) < std::abs (b - n.pitch); });
            bool fixedIt = false;
            for (auto c : cands)
                if (c != n.pitch && ! clashesAt (n.step, n.length, c)) { n.pitch = c; fixedIt = true; break; }
            ++changed;
            if (! fixedIt && chordal) continue;     // en un acorde se puede quitar una voz
        }
        // Las melodías dejan hueco a la frase fijada: algo más suaves mientras suena.
        if (melodic && soundsWith (n.step)) n.velocity = juce::jmax (30, n.velocity - 14);
        out.push_back (n);
    }
    // Sin notas repetidas en el mismo paso y altura (al mover pueden coincidir).
    std::sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    out.erase (std::unique (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.step == b.step && a.pitch == b.pitch; }), out.end());
    t.notes = std::move (out);
    return changed;
}

bool regenerateTrack (Variation& v, const SongSettings& userSettings, Instrument type, int piece)
{
    if (v.seed == 0) return false;
    auto* old = v.find (type);
    auto removeTrack = [&v, type]
    {
        v.tracks.erase (std::remove_if (v.tracks.begin(), v.tracks.end(), [type] (const Track& t) { return t.type == type; }), v.tracks.end());
    };
    auto place = [&v, &old, type] (Track t)
    {
        if (old != nullptr) *old = std::move (t);
        else
        {
            // Pista nueva: en su sitio según el orden de los instrumentos.
            auto pos = std::find_if (v.tracks.begin(), v.tracks.end(), [type] (const Track& x) { return (int) x.type > (int) type; });
            v.tracks.insert (pos, std::move (t));
        }
    };
    auto mergePiece = [&old, piece] (const SongSettings& s, Track& t)
    {
        // Solo cambia esa pieza: las demás conservan sus golpes.
        const int note = DrumMap::all()[(size_t) piece].note;
        std::vector<Note> merged;
        for (auto& n : old->notes) if (n.pitch != note) merged.push_back (n);
        if (s.pieces[(size_t) piece].enabled) for (auto& n : t.notes) if (n.pitch == note) merged.push_back (n);
        t.notes = std::move (merged);
        std::sort (t.notes.begin(), t.notes.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    };
    const juce::String mood = userSettings.mood == Mood::randomName() ? v.mood : juce::String();

    if (v.part == Arrange::Song)
    {
        // Tema entero: se rehace con la misma semilla (las demás pistas, como están, hacen de fijadas) y se toma la pista.
        if (v.bars != Arrange::songBars (userSettings.bars)) return false;
        if (! isEnabled (userSettings, type)) { removeTrack(); return true; }
        juce::Random unused;
        const auto fresh = generateSong (userSettings, v.index, unused, &v, mood, v.seed);
        const auto* ft = fresh.find (type);
        if (ft == nullptr) { removeTrack(); return true; }
        Track t = *ft;
        if (type == Instrument::Drums && old != nullptr && piece >= 0) mergePiece (userSettings, t);
        place (std::move (t));
        if (type == Instrument::Drums) v.swing = fresh.swing;
        return true;
    }

    if (v.bars != userSettings.bars) return false;
    const auto partUser = Arrange::partSettings (userSettings, v.part);
    if (! isEnabled (partUser, type)) { removeTrack(); return true; }
    // Misma emoción y mismos sorteos que cuando se generó (con "Al azar", la que le tocó).
    const auto resolved = Mood::resolve (partUser, v.seed, mood);
    SongSettings s = resolved.settings;
    if (v.character >= 0) applyCharacter (s, v.character);
    juce::Random vr (v.seed);
    const auto prog = Mood::progression (s, resolved.mood, vr);
    juce::Random tr (trackSeed (v.seed, type));
    auto t = generateTrack (type, s, prog, type == Instrument::Drums ? nullptr : v.find (Instrument::Drums), tr, v.character >= 0 ? v.character : v.index);
    Arrange::shapeTrack (t, s, v.part, s.bars);
    if (type == Instrument::Drums) fillEmptyPieces (t, s);
    if (type == Instrument::Drums && old != nullptr)
    {
        if (piece >= 0) mergePiece (s, t);
        else applyLockedPieces (t, s, &v);
    }
    if (type != Instrument::Drums && ! s.instruments[(size_t) type].locked)
        avoidClashes (t, lockedMelodic (s, v), prog, s);
    place (std::move (t));
    if (type == Instrument::Drums) v.swing = swingFor (s);
    return true;
}

bool isEnabled (const SongSettings& s, Instrument t)
{
    return t == Instrument::Drums ? s.percussionEnabled() : s.instruments[(size_t) t].enabled;
}

void applyLockedPieces (Track& drums, const SongSettings& s, const Variation* locked)
{
    const Track* old = locked != nullptr ? locked->find (Instrument::Drums) : nullptr;
    if (old == nullptr) return;
    for (size_t i = 0; i < s.pieces.size(); ++i)
    {
        if (! s.pieces[i].enabled || ! s.pieces[i].locked) continue;
        const int note = DrumMap::all()[i].note;
        drums.notes.erase (std::remove_if (drums.notes.begin(), drums.notes.end(), [note] (const Note& n) { return n.pitch == note; }), drums.notes.end());
        for (auto& n : old->notes) if (n.pitch == note) drums.notes.push_back (n);
    }
    std::sort (drums.notes.begin(), drums.notes.end(), [] (const Note& a, const Note& b) { return a.step < b.step; });
}

void correct (Track& t, const SongSettings& s, int totalSteps)
{
    const auto range = s.rangeFor (t.type);
    const bool pad = t.type == Instrument::Pad && RhythmOptions::effectiveExtra (s, Instrument::Pad, -1, 2) >= 2;   // capa de octava
    // La nota pedal del pad va una octava por debajo de los acordes (en su octava chocaba con la nota del acorde y se perdía).
    const bool padPedal = t.type == Instrument::Pad && RhythmOptions::effectiveExtra (s, Instrument::Pad, -1, 1) == 2;
    // El pito (synth, rol newstyle) es cromático y muy agudo a propósito: ni escala ni rango normal.
    const bool pito = t.type == Instrument::Synth && s.synthIsPito();
    const int lo = range.first - (pad ? 12 : 0) - (padPedal ? 12 : 0), hi = range.second + (pad ? 12 : 0);
    const bool fine = totalSteps > s.bars * kCoarseStepsPerBar;
    std::vector<Note> out;
    for (auto n : t.notes)
    {
        if (n.step < 0 || n.step >= totalSteps) continue;
        n.length = juce::jlimit (1, totalSteps - n.step, n.length);
        n.velocity = juce::jlimit (1, 127, n.velocity);
        if (t.type == Instrument::Drums)
        {
            const int idx = DrumMap::indexForNote (n.pitch);
            if (idx < 0 || ! s.pieces[(size_t) idx].enabled) continue;    // solo los elementos elegidos
            if (n.pitch != DrumMap::kRiserNote) n.length = fine ? juce::jlimit (1, kSixteenth, n.length) : 1;
        }
        else if (pito)
            n.pitch = Theory::fitRange (n.pitch, lo, hi);
        else
            n.pitch = Theory::fitRange (Theory::snapToScale (n.pitch, s.key), lo, hi);

        bool dup = false;
        for (auto& o : out) if (o.step == n.step && o.pitch == n.pitch) { dup = true; o.velocity = juce::jmax (o.velocity, n.velocity); }
        if (! dup) out.push_back (n);
    }
    std::sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    t.notes = std::move (out);
}
}
