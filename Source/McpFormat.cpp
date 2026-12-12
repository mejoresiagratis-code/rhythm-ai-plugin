#include "McpFormat.h"
#include "Rhythm.h"
#include "Mood.h"
#include "Arrange.h"
#include <algorithm>

namespace McpFormat
{
namespace
{
    // Nombres en inglés y en español para la tónica.
    int parseRoot (juce::String s)
    {
        s = s.trim().replace (U ("♯"), "#").replace (U ("♭"), "b");
        static const char* const en[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* const flats[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        const auto es = Theory::rootNames();
        for (int i = 0; i < 12; ++i)
            if (s.equalsIgnoreCase (en[i]) || s.equalsIgnoreCase (flats[i]) || s.equalsIgnoreCase (es[i])) return i;
        static const char* const esFlats[] = { "Do", "Reb", "Re", "Mib", "Mi", "Fa", "Solb", "Sol", "Lab", "La", "Sib", "Si" };
        for (int i = 0; i < 12; ++i) if (s.equalsIgnoreCase (esFlats[i])) return i;
        return -1;
    }

    juce::String plain (juce::String s)
    {
        s = s.toLowerCase().trim();
        const char* from[] = { "á", "é", "í", "ó", "ú" };
        const char* to[] = { "a", "e", "i", "o", "u" };
        for (int i = 0; i < 5; ++i) s = s.replace (U (from[i]), to[i]);
        return s;
    }

    int parseScale (const juce::String& text)
    {
        const auto s = plain (text);
        const auto names = Theory::scaleNames();
        for (int i = 0; i < names.size(); ++i) if (plain (names[i]) == s) return i;
        struct Alias { const char* name; int index; };
        static const Alias aliases[] = { { "major", 0 }, { "minor", 1 }, { "natural minor", 1 }, { "menor natural", 1 }, { "dorian", 2 },
                                         { "phrygian", 3 }, { "lydian", 4 }, { "mixolydian", 5 }, { "harmonic minor", 6 },
                                         { "minor pentatonic", 7 }, { "major pentatonic", 8 }, { "pentatonica", 7 } };
        for (auto& a : aliases) if (s == a.name) return a.index;
        return -1;
    }

    int scaleSteps (int stepsPerBar) { return kStepsPerBar / juce::jmax (1, stepsPerBar); }

    // Velocity de un carácter en una cadena de batería.
    int velocityFor (juce::juce_wchar c)
    {
        switch (c)
        {
            case 'X': return 120;
            case 'x': return 95;
            case 'o': return 75;
            case 'g': return 45;
            default:  return 0;
        }
    }
}

int parseNoteName (const juce::String& text)
{
    auto s = text.trim();
    if (s.isEmpty()) return -1;
    if (s.containsOnly ("0123456789")) return juce::jlimit (0, 127, s.getIntValue());
    int i = 1;
    juce::String name = s.substring (0, 1).toUpperCase();
    if (s.length() > 1 && (s[1] == '#' || s[1] == 'b')) { name += juce::String::charToString (s[1]); i = 2; }
    const int root = parseRoot (name);
    const auto octaveText = s.substring (i);
    if (root < 0 || octaveText.isEmpty() || ! octaveText.containsOnly ("-0123456789")) return -1;
    const int midi = (octaveText.getIntValue() + 1) * 12 + root;   // C4 = 60
    return juce::isPositiveAndBelow (midi, 128) ? midi : -1;
}

juce::StringArray applySettings (SongSettings& s, const juce::var& v, juce::StringArray& errors)
{
    juce::StringArray changed;
    if (! v.isObject()) return changed;

    if (v.hasProperty ("genero"))
    {
        const auto g = v["genero"].toString().trim();
        juce::String match;
        for (auto& st : availableStyles()) if (plain (st) == plain (g)) match = st;
        s.style = match.isNotEmpty() ? match : g;
        changed.add (U ("género ") + s.style);
        if (match.isNotEmpty())
        {
            // Como al elegirlo en el plugin: su tempo y su escala típicos (si no vienen en la orden).
            auto& profile = genreFor (s.style);
            if (! v.hasProperty ("bpm")) { s.bpm = profile.bpm; changed.add (juce::String (s.bpm, 0) + U (" BPM (del género)")); }
            if (! v.hasProperty ("escala")) s.key.scale = profile.minor ? 1 : 0;
            // Como en el plugin: se encienden las pistas del género y se apagan las que no usa
            // ("instrumentos" y "percusion", si vienen, mandan después).
            applyGenreTracks (s);
            changed.add (U ("pistas del género activadas"));
        }
    }
    if (v.hasProperty ("bpm"))
    {
        const double bpm = (double) v["bpm"];
        if (bpm < 50.0 || bpm > 300.0) errors.add (U ("bpm fuera de rango (50-300): ") + v["bpm"].toString());
        else { s.bpm = bpm; changed.add (juce::String (s.bpm, 0) + " BPM"); }
    }
    if (v.hasProperty ("compases"))
    {
        const int b = (int) v["compases"];
        if (b == 1 || b == 2 || b == 4 || b == 8 || b == 16 || b == 32) { s.bars = b; changed.add (juce::String (b) + U (" compases")); }
        else errors.add (U ("compases debe ser 1, 2, 4, 8, 16 o 32 para generar (para variaciones propias usa hasta 64)"));
    }
    if (v.hasProperty ("parte"))
    {
        const int p = Arrange::fromName (v["parte"].toString());
        if (p >= 0) { s.part = p; changed.add (U ("parte: ") + Arrange::name (p)); }
        else errors.add (U ("parte: Intro, Build-up, Drop, Break, Groove, Outro o Tema entero"));
    }
    if (v.hasProperty ("tonica"))
    {
        const int r = parseRoot (v["tonica"].toString());
        if (r >= 0) { s.key.root = r; changed.add (U ("tónica ") + Theory::rootNames()[r]); }
        else errors.add (U ("tónica desconocida: ") + v["tonica"].toString());
    }
    if (v.hasProperty ("escala"))
    {
        const int sc = parseScale (v["escala"].toString());
        if (sc >= 0) { s.key.scale = sc; changed.add (U ("escala ") + Theory::scales()[(size_t) sc].name); }
        else errors.add (U ("escala desconocida: ") + v["escala"].toString());
    }
    if (v.hasProperty ("acordes"))
    {
        const auto c = v["acordes"].toString().trim();
        if (c.isEmpty() || ! Theory::parse (c, s.bars).empty()) { s.chordsText = c; changed.add (c.isEmpty() ? U ("acordes automáticos") : U ("acordes ") + c); }
        else errors.add (U ("no entiendo los acordes: ") + c);
    }
    if (v.hasProperty ("descripcion")) { s.description = v["descripcion"].toString().trim(); changed.add (U ("descripción")); }
    if (v.hasProperty ("variaciones")) { s.variations = juce::jlimit (1, 8, (int) v["variaciones"]); changed.add (juce::String (s.variations) + " variaciones"); }
    if (v.hasProperty ("emocion"))
    {
        const auto m = v["emocion"].toString().trim();
        if (m.isEmpty() || plain (m) == plain (U ("Según género"))) { s.mood = {}; changed.add (U ("emoción según género")); }
        else if (plain (m) == plain (Mood::randomName())) { s.mood = Mood::randomName(); changed.add (U ("emoción al azar")); }
        else if (auto* p = Mood::find (m)) { s.mood = p->name; changed.add (U ("emoción ") + p->name); }
        else
        {
            juce::String found;
            for (auto& mp : Mood::all()) if (plain (mp.name) == plain (m)) found = mp.name;
            if (found.isNotEmpty()) { s.mood = found; changed.add (U ("emoción ") + found); }
            else errors.add (U ("emoción desconocida: ") + m);
        }
    }
    auto indexIn = [] (const juce::var& value, const juce::StringArray& names)
    {
        if (value.isInt() || value.isDouble()) return juce::isPositiveAndBelow ((int) value, names.size()) ? (int) value : -1;
        for (int i = 0; i < names.size(); ++i) if (plain (names[i]) == plain (value.toString())) return i;
        return -1;
    };
    if (v.hasProperty ("variar_estilo"))
    {
        const int i = indexIn (v["variar_estilo"], Mood::varyNames());
        if (i >= 0) { s.vary = i; changed.add (U ("variar estilo: ") + Mood::varyNames()[i]); }
        else errors.add (U ("variar_estilo: No, Un poco o Mucho (o 0-2)"));
    }
    if (v.hasProperty ("energia"))
    {
        const int i = indexIn (v["energia"], Mood::energyNames());
        if (i >= 0) { s.energy = i; changed.add (U ("energía: ") + Mood::energyNames()[i]); }
        else errors.add (U ("energia: Según emoción, Baja, Media, Alta o Máxima (o 0-4)"));
    }
    if (v.hasProperty ("pasos_por_compas"))
    {
        const int n = (int) v["pasos_por_compas"];
        if (validStepsPerBar (n) == n) { s.stepsPerBar = n; changed.add (U ("pasos por compás: ") + juce::String (n)); }
        else errors.add (U ("pasos_por_compas: 4, 8, 12, 16, 24, 32, 48 o 96"));
    }

    if (auto* obj = v["instrumentos"].getDynamicObject())
        for (auto& p : obj->getProperties())
        {
            const int idx = instrumentIndex (p.name.toString());
            if (idx > 0) { s.instruments[(size_t) idx].enabled = (bool) p.value; changed.add (p.name.toString() + ((bool) p.value ? " on" : " off")); }
            else errors.add (U ("instrumento desconocido: ") + p.name.toString() + U (" (la percusión va en \"percusion\")"));
        }
    if (auto* obj = v["percusion"].getDynamicObject())
        for (auto& p : obj->getProperties())
        {
            const int note = DrumMap::noteFor (p.name.toString());
            const int idx = note >= 0 ? DrumMap::indexForNote (note) : -1;
            if (idx >= 0) { s.pieces[(size_t) idx].enabled = (bool) p.value; changed.add (p.name.toString() + ((bool) p.value ? " on" : " off")); }
            else errors.add (U ("pieza desconocida: ") + p.name.toString());
        }
    return changed;
}

bool parseVariation (const juce::var& v, const SongSettings& s, Variation& out, juce::String& error)
{
    if (! v.isObject()) { error = U ("la variación debe ser un objeto JSON"); return false; }
    out = {};
    out.name = v.getProperty ("nombre", "Claude").toString();
    out.description = v.getProperty ("descripcion", "").toString();
    out.bars = (int) v.getProperty ("compases", s.bars);
    if (out.bars < 1 || out.bars > 64) { error = U ("compases debe ir de 1 a 64"); return false; }
    const int ppb = (int) v.getProperty ("pasos_por_compas", 16);
    if (ppb <= 0 || kStepsPerBar % ppb != 0) { error = U ("pasos_por_compas debe dividir 96 (4, 8, 12, 16, 24, 32, 48 o 96)"); return false; }
    const int mul = scaleSteps (ppb);
    const int total = out.totalSteps();
    out.swing = juce::jlimit (0.0f, 0.5f, (float) (double) v.getProperty ("swing", 0.0));
    out.key = s.key.toString();
    out.chords = v.getProperty ("acordes", s.chordsText).toString();
    const bool snap = (bool) v.getProperty ("ajustar_a_escala", true);

    auto* tracks = v["pistas"].getDynamicObject();
    if (tracks == nullptr) { error = U ("falta \"pistas\""); return false; }

    juce::StringArray warnings;
    for (auto& p : tracks->getProperties())
    {
        const auto id = p.name.toString();
        const int idx = instrumentIndex (id);
        if (idx < 0) { warnings.add (U ("pista desconocida ") + id); continue; }
        Track t { static_cast<Instrument> (idx), {}, true };

        if (t.type == Instrument::Drums)
        {
            auto* pieces = p.value.getDynamicObject();
            if (pieces == nullptr) { error = U ("\"bateria\" debe ser un objeto {pieza: patrón}"); return false; }
            for (auto& pc : pieces->getProperties())
            {
                const int note = DrumMap::noteFor (pc.name.toString());
                if (note < 0) { warnings.add (U ("pieza desconocida ") + pc.name.toString()); continue; }
                if (pc.value.isString())
                {
                    int step = 0;
                    for (auto c : pc.value.toString())
                    {
                        if (c == '|' || c == ' ') continue;
                        if (const int vel = velocityFor (c); vel > 0 && step * mul < total)
                            t.notes.push_back ({ step * mul, note == DrumMap::kRiserNote ? 4 * kStepsPerBeat : kSixteenth, note, vel });
                        ++step;
                    }
                }
                else if (auto* hits = pc.value.getArray())
                    for (auto& h : *hits)
                    {
                        if (! h.isArray() || h.size() < 2) continue;
                        const int step = (int) h[0] * mul;
                        const int len = h.size() >= 3 ? juce::jmax (1, (int) h[1] * mul) : kSixteenth;
                        const int vel = (int) h[h.size() >= 3 ? 2 : 1];
                        t.notes.push_back ({ step, note == DrumMap::kRiserNote ? len : juce::jmin (len, kSixteenth), note, vel });
                    }
            }
        }
        else if (auto* notes = p.value.getArray())
        {
            const auto range = s.rangeFor (t.type);
            for (auto& n : *notes)
            {
                if (! n.isArray() || n.size() < 3) continue;
                const int pitch = n[2].isString() ? parseNoteName (n[2].toString()) : (int) n[2];
                if (pitch < 0 || pitch > 127) { warnings.add (U ("nota inválida ") + n[2].toString()); continue; }
                Note note { (int) n[0] * mul, juce::jmax (1, (int) n[1] * mul), pitch, n.size() >= 4 ? (int) n[3] : 100 };
                if (snap) note.pitch = Theory::fitRange (Theory::snapToScale (note.pitch, s.key), range.first - 12, range.second + 12);
                t.notes.push_back (note);
            }
        }

        // Limpieza: dentro del bucle, velocity válida, sin duplicados.
        std::vector<Note> clean;
        for (auto n : t.notes)
        {
            if (n.step < 0 || n.step >= total) continue;
            n.length = juce::jlimit (1, total - n.step, n.length);
            n.velocity = juce::jlimit (1, 127, n.velocity);
            const bool dup = std::any_of (clean.begin(), clean.end(), [&] (const Note& o) { return o.step == n.step && o.pitch == n.pitch; });
            if (! dup) clean.push_back (n);
        }
        std::sort (clean.begin(), clean.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
        t.notes = std::move (clean);
        if (! t.notes.empty() && out.find (t.type) == nullptr) out.tracks.push_back (std::move (t));
    }
    if (out.tracks.empty()) { error = U ("ninguna pista tiene notas válidas") + (warnings.isEmpty() ? juce::String() : " (" + warnings.joinIntoString ("; ") + ")"); return false; }
    if (! warnings.isEmpty()) error = warnings.joinIntoString ("; ");   // avisos, no impiden cargarla
    return true;
}

int stepsPerBarFor (const Variation& v)
{
    for (auto& t : v.tracks)
        for (auto& n : t.notes)
            if (n.step % kSixteenth != 0 || n.length % kSixteenth != 0) return kStepsPerBar;
    return kCoarseStepsPerBar;
}

juce::var settingsToVar (const SongSettings& s)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("genero", s.style);
    o->setProperty ("bpm", s.bpm);
    o->setProperty ("compases", s.bars);
    o->setProperty ("parte", Arrange::name (s.part));
    o->setProperty ("tonica", Theory::rootNames()[s.key.root]);
    o->setProperty ("escala", Theory::scales()[(size_t) s.key.scale].name);
    o->setProperty ("acordes", s.chordsText);
    o->setProperty ("descripcion", s.description);
    o->setProperty ("variaciones", s.variations);
    o->setProperty ("emocion", s.mood.isEmpty() ? U ("Según género") : s.mood);
    o->setProperty ("variar_estilo", Mood::varyNames()[juce::jlimit (0, 2, s.vary)]);
    o->setProperty ("energia", Mood::energyNames()[juce::jlimit (0, 4, s.energy)]);
    o->setProperty ("pasos_por_compas", validStepsPerBar (s.stepsPerBar));
    auto* inst = new juce::DynamicObject();
    for (auto& info : allInstruments())
        if (info.type != Instrument::Drums) inst->setProperty (info.id, s.instruments[(size_t) info.type].enabled);
    o->setProperty ("instrumentos", juce::var (inst));
    auto* perc = new juce::DynamicObject();
    for (size_t i = 0; i < DrumMap::all().size(); ++i) perc->setProperty (DrumMap::all()[i].id, s.pieces[i].enabled);
    o->setProperty ("percusion", juce::var (perc));
    return juce::var (o);
}

juce::var variationToVar (const Variation& v, bool withNotes)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", v.name);
    o->setProperty ("descripcion", v.description);
    o->setProperty ("compases", v.bars);
    o->setProperty ("tonalidad", v.key);
    o->setProperty ("acordes", v.chords);
    o->setProperty ("swing", v.swing);
    const int ppb = stepsPerBarFor (v);
    const int div = kStepsPerBar / ppb;
    if (withNotes) o->setProperty ("pasos_por_compas", ppb);
    auto* tracks = new juce::DynamicObject();
    for (auto& t : v.tracks)
    {
        if (! withNotes) { tracks->setProperty (infoFor (t.type).id, (int) t.notes.size()); continue; }
        if (t.type == Instrument::Drums)
        {
            auto* pieces = new juce::DynamicObject();
            for (auto& piece : DrumMap::all())
            {
                juce::Array<juce::var> hits;
                for (auto& n : t.notes)
                    if (n.pitch == piece.note) hits.add (juce::Array<juce::var> { n.step / div, juce::jmax (1, n.length / div), n.velocity });
                if (! hits.isEmpty()) pieces->setProperty (piece.id, hits);
            }
            tracks->setProperty (infoFor (t.type).id, juce::var (pieces));
        }
        else
        {
            juce::Array<juce::var> notes;
            for (auto& n : t.notes) notes.add (juce::Array<juce::var> { n.step / div, juce::jmax (1, n.length / div), n.pitch, n.velocity });
            tracks->setProperty (infoFor (t.type).id, notes);
        }
    }
    o->setProperty (withNotes ? "pistas" : "notas_por_pista", juce::var (tracks));
    return juce::var (o);
}

juce::var vocabulary()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("generos", availableStyles());
    o->setProperty ("tonicas", Theory::rootNames());
    o->setProperty ("escalas", Theory::scaleNames());
    juce::StringArray moods { U ("Según género"), Mood::randomName() };
    moods.addArray (Mood::namesFor (U ("Libre")));
    o->setProperty ("emociones", moods);
    o->setProperty ("variar_estilo", Mood::varyNames());
    o->setProperty ("energia", Mood::energyNames());
    juce::StringArray parts;
    for (int p : Arrange::menuOrder()) parts.add (Arrange::name (p));
    o->setProperty ("partes", parts);
    juce::StringArray grids;
    for (int n : kGridChoices) grids.add (gridChoiceLabel (n));
    o->setProperty ("pasos_por_compas", grids);
    juce::StringArray inst, pieces;
    for (auto& info : allInstruments()) if (info.type != Instrument::Drums) inst.add (juce::String (info.id) + " (" + juce::String (info.low) + "-" + juce::String (info.high) + ")");
    for (auto& p : DrumMap::all()) pieces.add (juce::String (p.id) + " (" + juce::String (p.note) + ")");
    o->setProperty ("instrumentos_y_rango", inst);
    o->setProperty ("piezas_de_percusion", pieces);
    return juce::var (o);
}
}
