#include "Arrange.h"
#include "Text.h"

namespace Arrange
{
namespace
{
    int pieceIndex (const char* id)
    {
        const auto& all = DrumMap::all();
        for (size_t i = 0; i < all.size(); ++i)
            if (juce::String (all[i].id) == id) return (int) i;
        return -1;
    }

    // Solo si sigue en "Según género" (0): lo elegido a mano manda.
    void setIfGenre (int& value, int v) { if (value == 0) value = v; }

    void pieceExtra (SongSettings& s, const char* id, int option, int v)
    {
        const int p = pieceIndex (id);
        if (p >= 0) setIfGenre (s.pieces[(size_t) p].extra[(size_t) option], v);
    }

    // Sin redobles de cambio: build-up de caja/clap y redoble del kick en "No".
    void noFills (SongSettings& s)
    {
        pieceExtra (s, "snare", 2, 1);
        pieceExtra (s, "clap", 2, 1);
        pieceExtra (s, "kick", 2, 1);
        pieceExtra (s, "tom", 0, 1);
    }

    void pieceOff (SongSettings& s, const char* id)
    {
        const int p = pieceIndex (id);
        if (p >= 0 && ! s.pieces[(size_t) p].locked) s.pieces[(size_t) p].enabled = false;
    }

    void instrumentOff (SongSettings& s, Instrument t)
    {
        auto& c = s.instruments[(size_t) t];
        if (! c.locked) c.enabled = false;
    }

    bool anyOn (const SongSettings& s)
    {
        if (s.percussionEnabled()) return true;
        for (size_t i = 1; i < s.instruments.size(); ++i) if (s.instruments[i].enabled) return true;
        return false;
    }

    bool pieceIs (int pitch, std::initializer_list<const char*> ids)
    {
        for (auto* id : ids) if (DrumMap::noteFor (id) == pitch) return true;
        return false;
    }

    bool pieceLocked (const SongSettings& s, int pitch)
    {
        const int idx = DrumMap::indexForNote (pitch);
        return idx >= 0 && s.pieces[(size_t) idx].locked;
    }

    // Quita lo que empieza antes de 'from' (entrada a mitad).
    template <typename Pred>
    void enterAt (std::vector<Note>& notes, int from, Pred affects)
    {
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return affects (n) && n.step < from; }), notes.end());
    }

    // Quita lo que empieza en 'to' o después y recorta lo que suena hasta ahí (salida).
    template <typename Pred>
    void stopAt (std::vector<Note>& notes, int to, Pred affects)
    {
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return affects (n) && n.step >= to; }), notes.end());
        for (auto& n : notes)
            if (affects (n) && n.step + n.length > to) n.length = juce::jmax (1, to - n.step);
    }

    // Silencio entre 'from' y 'to' (el hueco antes del drop).
    template <typename Pred>
    void silence (std::vector<Note>& notes, int from, int to, Pred affects)
    {
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return affects (n) && n.step >= from && n.step < to; }), notes.end());
        for (auto& n : notes)
            if (affects (n) && n.step < from && n.step + n.length > from) n.length = juce::jmax (1, from - n.step);
    }
}

juce::String name (int part)
{
    switch (part)
    {
        case Intro: return "Intro";
        case Build: return "Build-up";
        case Drop:  return "Drop";
        case Break: return "Break";
        case Outro: return "Outro";
        case Song:  return "Tema entero";
        default:    return "Groove";
    }
}

juce::String help (int part)
{
    switch (part)
    {
        case Intro: return U ("Intro: energía baja, sin lead/pluck/synth; bajo, acordes y percusión de adorno entran a mitad.");
        case Build: return U ("Build-up: energía que sube, redoble de caja y riser hasta el final; el último tiempo se queda casi en silencio.");
        case Drop:  return U ("Drop: energía máxima, sin redobles; el pad y el riser se guardan para el break y el build-up.");
        case Break: return U ("Break: sin batería ni bajo (queda el crash); acordes, pad y melodías con energía baja.");
        case Outro: return U ("Outro: las melodías salen a mitad, el bajo y la percusión de adorno a 3/4; quedan kick y hats.");
        case Song:  return U ("Tema entero: intro, build-up, drop, break, build-up, drop y outro seguidos, con la misma tonalidad y acordes. "
                              "Cada sección dura los compases elegidos (de 4 a 16).");
        default:    return U ("Groove: el loop para repetir, sin redobles al final (los pone el build-up).");
    }
}

const std::vector<int>& menuOrder()
{
    static const std::vector<int> order { Intro, Build, Drop, Break, Groove, Outro, Song };
    return order;
}

int fromName (const juce::String& text)
{
    auto t = text.trim().toLowerCase().replace (U ("é"), "e").replace (U ("á"), "a").replace (U ("ó"), "o").replace (U ("ú"), "u").replace (U ("í"), "i");
    if (t.isEmpty()) return -1;
    if (t.containsOnly ("0123456789")) { const int i = t.getIntValue(); return i >= 0 && i < kNumParts ? i : -1; }
    t = t.removeCharacters ("- _");
    if (t == "groove" || t == "loop") return Groove;
    if (t == "intro") return Intro;
    if (t == "build" || t == "buildup" || t == "subida") return Build;
    if (t == "drop") return Drop;
    if (t == "break" || t == "breakdown" || t == "puente") return Break;
    if (t == "outro" || t == "final") return Outro;
    if (t == "temaentero" || t == "tema" || t == "cancion" || t == "cancionentera" || t == "temacompleto" || t == "song") return Song;
    return -1;
}

SongSettings partSettings (const SongSettings& user, int part)
{
    SongSettings s = user;
    s.part = part;
    if (part == Song) return s;
    if (part == Groove)
    {
        // El loop para repetir no acaba siempre en redoble: los redobles los pone el build-up.
        noFills (s);
        return s;
    }

    auto energy = [&s] (int e) { if (s.energy == 0) s.energy = e; };   // la elegida a mano manda
    const int riser = pieceIndex ("riser");
    switch (part)
    {
        case Intro:
            energy (1);
            noFills (s);
            instrumentOff (s, Instrument::Lead);
            instrumentOff (s, Instrument::Pluck);
            instrumentOff (s, Instrument::Synth);
            pieceOff (s, "riser");
            break;
        case Build:
            energy (3);
            pieceExtra (s, "snare", 2, s.bars >= 2 ? 3 : 2);
            pieceExtra (s, "clap", 2, s.bars >= 2 ? 3 : 2);
            pieceExtra (s, "kick", 2, 2);
            s.instruments[(size_t) Instrument::Drums].toggle = true;   // redoble de caja o toms al final de frase
            if (riser >= 0) setIfGenre (s.pieces[(size_t) riser].extra[0], s.bars >= 4 ? 4 : s.bars >= 2 ? 3 : 2);
            for (auto& c : s.instruments) setIfGenre (c.rhythm[(size_t) RDynamics], 6);   // creciente
            for (auto& p : s.pieces)      setIfGenre (p.rhythm[(size_t) RDynamics], 6);
            break;
        case Drop:
            energy (4);
            noFills (s);
            pieceOff (s, "riser");
            instrumentOff (s, Instrument::Pad);   // el pad se queda para el break y el build-up
            break;
        case Break:
            energy (1);
            noFills (s);
            for (auto& p : DrumMap::all())
                if (juce::String (p.id) != "cymbal") pieceOff (s, p.id);
            instrumentOff (s, Instrument::Bass);
            break;
        case Outro:
            energy (2);
            noFills (s);
            pieceOff (s, "riser");
            break;
        default: break;
    }
    // Si la parte lo apaga todo (p. ej. Break con solo batería), suenan las pistas elegidas.
    if (! anyOn (s))
    {
        for (size_t i = 0; i < s.instruments.size(); ++i) s.instruments[i].enabled = user.instruments[i].enabled;
        for (size_t i = 0; i < s.pieces.size(); ++i) s.pieces[i].enabled = user.pieces[i].enabled;
    }
    return s;
}

void shapeTrack (Track& t, const SongSettings& s, int part, int bars)
{
    if (part != Intro && part != Build && part != Outro) return;
    const bool drums = t.type == Instrument::Drums;
    if (! drums && s.instruments[(size_t) t.type].locked) return;
    const int total = bars * kStepsPerBar;
    auto& notes = t.notes;

    if (part == Intro)
    {
        const int half = (total / 2) / kStepsPerBeat * kStepsPerBeat;
        if (drums)
            enterAt (notes, half, [&s] (const Note& n) { return ! pieceLocked (s, n.pitch) && ! pieceIs (n.pitch, { "kick", "hat", "shaker", "cymbal", "riser" }); });
        else if (t.type == Instrument::Bass || t.type == Instrument::Chords)
            enterAt (notes, half, [] (const Note&) { return true; });
    }
    else if (part == Build)
    {
        // El último tiempo, casi en silencio: solo el redoble y el riser llegan al cambio.
        const int lastBeat = total - kStepsPerBeat;
        if (drums)
            silence (notes, lastBeat, total, [&s] (const Note& n) { return ! pieceLocked (s, n.pitch) && ! pieceIs (n.pitch, { "snare", "clap", "riser", "tom" }); });
        else if (t.type == Instrument::Bass && bars >= 2)
            silence (notes, total - kStepsPerBar, total, [] (const Note&) { return true; });   // el bajo deja el último compás
        else
            silence (notes, lastBeat, total, [] (const Note&) { return true; });
    }
    else if (part == Outro)
    {
        const int half = (total / 2) / kStepsPerBeat * kStepsPerBeat;
        const int threeQ = (total * 3 / 4) / kStepsPerBeat * kStepsPerBeat;
        if (drums)
            stopAt (notes, threeQ, [&s] (const Note& n) { return ! pieceLocked (s, n.pitch) && ! pieceIs (n.pitch, { "kick", "hat", "cymbal" }); });
        else if (t.type == Instrument::Bass)
            stopAt (notes, threeQ, [] (const Note&) { return true; });
        else if (t.type != Instrument::Pad)
            stopAt (notes, half, [] (const Note&) { return true; });
    }
}

int songUnit (int bars) { return bars <= 4 ? 4 : bars <= 8 ? 8 : 16; }

std::vector<Section> songPlan (int bars)
{
    const int u = songUnit (bars);
    return { { Intro, u }, { Build, u / 2 }, { Drop, u }, { Break, u }, { Build, u / 2 }, { Drop, u }, { Outro, u } };
}

int songBars (int bars)
{
    int total = 0;
    for (auto& sec : songPlan (bars)) total += sec.bars;
    return total;
}
}
