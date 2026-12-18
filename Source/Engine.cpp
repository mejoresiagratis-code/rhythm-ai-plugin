#include "Engine.h"
#include <set>
#include "Mood.h"
#include "Rhythm.h"
#include "Arrange.h"
#include "Description.h"
#include "Tweaks.h"
#include "Style.h"
#include <functional>

namespace Engine
{
namespace Origin
{
    const char* const style = "estilo";
    const char* const mood = "emocion";
    const char* const part = "parte";
    const char* const user = "usuario";
    const char* const description = "descripcion";
    const char* const random = "azar";
    const char* const factory = "fabrica";
}

juce::int64 newSeed (juce::Random& rng) { return 1 + (juce::int64) rng.nextInt ((int) kMaxSeed); }

std::vector<Variation> generate (const SongSettings& s, int count, juce::int64 seed, const Variation* locked, const juce::StringArray* avoidChords)
{
    juce::Random r (seed);
    const auto moods = Mood::plan (s, count, r);   // "Al azar": una emoción distinta en cada variación
    // Carácter de cada variación (2.0.60): las 4 primeras, claramente distintas (Recta, Llena, Sobria y Síncopas en
    // orden al azar); las demás, el resto de recetas. Con su propio generador para no mover los sorteos de siempre.
    juce::Random cr (seed ^ 0x5DEECE66Dll);
    std::vector<int> first { 0, 1, 3, 2 }, rest { 4, 5, 6, 7 };
    for (int i = (int) first.size() - 1; i > 0; --i) std::swap (first[(size_t) i], first[(size_t) cr.nextInt (i + 1)]);
    for (int i = (int) rest.size() - 1; i > 0; --i) std::swap (rest[(size_t) i], rest[(size_t) cr.nextInt (i + 1)]);
    std::vector<int> order = first;
    order.insert (order.end(), rest.begin(), rest.end());

    // Acordes: sin repetir dentro de la tanda y, si se puede, tampoco los de la tanda anterior (memoria del plugin).
    const bool freeChords = s.chordsText.trim().isEmpty() && s.part != Arrange::Song;
    juce::StringArray used;
    std::vector<Variation> out;
    for (int i = 0; i < count; ++i)
    {
        const int ch = order[(size_t) i % order.size()];
        auto v = RuleGenerator::generateVariation (s, i, r, locked, moods[i], ch);
        for (int tries = 0; freeChords && tries < 16; ++tries)
        {
            // 2.0.62: como mucho 2 variaciones de la tanda acaban en el mismo acorde (en Techno salían las 4 en Mi).
            const auto ending = juce::StringArray::fromTokens (v.chords, " ", {});
            int sameEnding = 0;
            for (auto& u : used) if (juce::StringArray::fromTokens (u, " ", {}).joinIntoString (" ").endsWith (" " + ending[ending.size() - 1])) ++sameEnding;
            const bool repeatsBatch = used.contains (v.chords) || (tries < 10 && sameEnding >= 2);
            const bool repeatsLast = avoidChords != nullptr && tries < 10 && avoidChords->contains (v.chords);
            if (! repeatsBatch && ! repeatsLast) break;
            v = RuleGenerator::generateVariation (s, i, r, locked, moods[i], ch);
        }
        used.add (v.chords);
        out.push_back (std::move (v));
    }
    return out;
}

bool regenerateTrack (Variation& v, const SongSettings& s, Instrument t, int piece)
{
    return RuleGenerator::regenerateTrack (v, s, t, piece);
}

Variation liveTweak (const Variation& v) { return LiveTweaks::apply (v); }

std::vector<Clip> toClips (const Variation& v, int ppq)
{
    std::vector<Clip> out;
    const int stepsPerBeat = kStepsPerBar / 4;
    auto toTicks = [ppq, stepsPerBeat] (int steps) { return (int) ((juce::int64) steps * ppq / stepsPerBeat); };
    auto finish = [&v] (Clip& c)
    {
        juce::uint64 h = 1469598103934665603ull;   // FNV-1a de (variación, semilla, pista, notas)
        auto mix = [&h] (juce::int64 x) { for (int b = 0; b < 8; ++b) { h ^= (juce::uint64) ((x >> (b * 8)) & 0xff); h *= 1099511628211ull; } };
        mix (v.index); mix (v.seed);
        for (auto ch : c.track) mix ((juce::int64) ch);
        for (auto& n : c.notes) { mix (n.tick); mix (n.length); mix (n.pitch); mix (n.velocity); }
        c.hash = h;
    };
    for (auto& t : v.tracks)
    {
        const auto playable = t.playable (v.totalSteps());
        if (t.type == Instrument::Drums)
        {
            for (auto& piece : DrumMap::all())
            {
                Clip c { piece.id, ppq, v.bars, {}, v.index, v.seed, 0 };
                for (auto& n : playable.notes)
                    if (n.pitch == piece.note) c.notes.push_back ({ toTicks (n.step), toTicks (n.length), n.pitch, n.velocity });
                if (c.notes.empty()) continue;
                finish (c);
                out.push_back (std::move (c));
            }
            continue;
        }
        Clip c { infoFor (t.type).id, ppq, v.bars, {}, v.index, v.seed, 0 };
        for (auto& n : playable.notes) c.notes.push_back ({ toTicks (n.step), toTicks (n.length), n.pitch, n.velocity });
        finish (c);
        out.push_back (std::move (c));
    }
    return out;
}

// ----------------------------------------------------------------------------- traza

namespace
{
    using Get = std::function<int (const SongSettings&)>;

    // Las etapas por las que pasan los ajustes al generar (las mismas que buildVariation).
    struct Stages
    {
        SongSettings user, part, desc, gen, mood, full;      // gen = desc + densidad y octava del género
        juce::String moodName, partName;
        juce::int64 seed = 0;
    };

    Stages stagesFor (const SongSettings& user, juce::int64 seed, int part, const juce::String& forcedMood)
    {
        Stages st;
        st.seed = seed;
        st.partName = Arrange::name (part);
        st.user = user;
        st.part = Arrange::partSettings (user, part);
        st.desc = st.part;
        Description::applyToCopy (st.desc);
        st.gen = st.desc;
        Style::applyLevels (st.gen);
        auto noVary = st.part;
        noVary.vary = 0;
        st.mood = Mood::resolve (noVary, seed, forcedMood).settings;
        const auto full = Mood::resolve (st.part, seed, forcedMood);
        st.full = full.settings;
        st.moodName = full.mood;
        return st;
    }

    // Quién decidió el valor: el último que lo cambió. 0 = "Según género" (lo decide el estilo).
    juce::String originOf (const Stages& st, const Get& get, bool genreWhenZero, juce::String& detail)
    {
        static const SongSettings factory;
        const int u = get (st.user), p = get (st.part), d = get (st.desc), g = get (st.gen), m = get (st.mood), r = get (st.full);
        if (r != m) { detail = "Variar estilo, semilla " + juce::String (st.seed); return Origin::random; }
        if (m != g) { detail = st.moodName; return Origin::mood; }
        if (g != d) { detail = Style::find (st.user.style).file; return Origin::style; }
        if (d != p) { detail = U ("palabras de la descripción"); return Origin::description; }
        if (p != u) { detail = "parte " + st.partName; return Origin::part; }
        if (r == 0 && genreWhenZero) return Origin::style;
        return u != get (factory) ? Origin::user : Origin::factory;
    }

    juce::String trackLabel (Instrument t, int piece)
    {
        if (piece >= 0) return DrumMap::all()[(size_t) piece].label;
        return infoFor (t).label;
    }

    // Valor por género de los desplegables que tienen "Según género" (índice 0).
    int genreOption (const GenreProfile& g, Instrument t, bool optionA)
    {
        if (t == Instrument::Bass)   return optionA ? g.bassLong : g.bassMove;
        if (t == Instrument::Chords) return optionA ? -1 : g.chordRhythm;
        if (t == Instrument::Lead)   return optionA ? -1 : g.leadStyle;
        if (t == Instrument::Pluck)  return optionA ? g.pluckPattern : -1;
        if (t == Instrument::Synth)  return optionA ? g.synthRole : -1;
        return -1;
    }

    juce::String label (const juce::StringArray& names, int i) { return juce::isPositiveAndBelow (i, names.size()) ? names[i] : juce::String (i); }

    void explainTrack (std::vector<TraceRow>& rows, const Stages& st, Instrument t, int piece)
    {
        const auto name = trackLabel (t, piece);
        const auto& s = st.full;
        const auto& style = Style::find (s.style);
        const juce::String id = piece >= 0 ? juce::String (DrumMap::all()[(size_t) piece].id)
                                           : (t == Instrument::Drums ? juce::String ("kit") : juce::String (infoFor (t).id));
        const bool melodic = t != Instrument::Drums;
        auto cfgI = [t] (const SongSettings& x) -> const InstrumentConfig& { return x.instruments[(size_t) t]; };
        auto cfgP = [piece] (const SongSettings& x) -> const PieceConfig& { return x.pieces[(size_t) piece]; };
        auto add = [&rows, &name] (const juce::String& setting, const juce::String& value, const juce::String& origin, const juce::String& detail)
        {
            rows.push_back ({ name, setting, value, origin, detail });
        };
        auto addGet = [&] (const juce::String& setting, const Get& get, const juce::String& value, bool genreWhenZero, juce::String genreDetail = {})
        {
            juce::String detail;
            const auto o = originOf (st, get, genreWhenZero, detail);
            add (setting, value, o, o == juce::String (Origin::style) ? genreDetail : detail);
        };

        // Densidad y octava.
        if (piece >= 0)
        {
            addGet ("Densidad", [&cfgP] (const SongSettings& x) { return juce::roundToInt (cfgP (x).density * 100.0f); },
                    juce::String (juce::roundToInt (cfgP (s).density * 100.0f)) + " %", false);
            static const juce::StringArray patterns { U ("Según género"), "Simple", "Complejo" };
            addGet (U ("Patrón"), [&cfgP] (const SongSettings& x) { return cfgP (x).pattern; },
                    cfgP (s).pattern == 0 ? U ("del estilo (") + style.file + ")" : label (patterns, cfgP (s).pattern), true, style.file);
        }
        else
        {
            addGet ("Densidad", [&cfgI] (const SongSettings& x) { return juce::roundToInt (cfgI (x).density * 100.0f); },
                    juce::String (juce::roundToInt (cfgI (s).density * 100.0f)) + " %", false);
            if (t != Instrument::Drums)
            {
                addGet ("Octava", [&cfgI] (const SongSettings& x) { return cfgI (x).octave; }, juce::String (cfgI (s).octave), false);
                const auto& info = infoFor (t);
                for (bool a : { true, false })
                {
                    const auto& names = a ? info.optionA : info.optionB;
                    const int raw = a ? cfgI (s).optionA : cfgI (s).optionB;
                    const int g = genreOption (style.profile, t, a);
                    const bool byGenre = g >= 0 && raw == 0;
                    juce::String value = byGenre ? label (names, g + 1) : label (names, raw);
                    // Rol del synth y voicing de los acordes: su extra (Hoover, Quinta...) manda si está puesto,
                    // como en el panel. Una sola fila con el valor que suena (#24).
                    const bool merged = a && (t == Instrument::Synth || t == Instrument::Chords);
                    const int extraNow = merged ? RhythmOptions::effectiveExtra (s, t, -1, 0) : 0;
                    if (merged && extraNow >= 2) value = label (RhythmOptions::extrasForInstrument (t)[0].values, extraNow);
                    addGet (a ? info.optionAName : info.optionBName,
                            [&cfgI, a, merged] (const SongSettings& x) { return (a ? cfgI (x).optionA : cfgI (x).optionB) + (merged ? 100 * cfgI (x).extra[0] : 0); },
                            value, g >= 0 || merged, style.file);
                }
                if (t == Instrument::Bass)
                {
                    // Seguir kick + Evitar el kick = Relación con el kick (Evitar manda, como en el panel).
                    const bool avoid = RhythmOptions::effectiveExtra (s, t, -1, 2) == 2;
                    juce::String detail;
                    auto get = [&cfgI] (const SongSettings& x) { return cfgI (x).extra[2] * 2 + (cfgI (x).toggle ? 1 : 0); };
                    auto origin = originOf (st, get, false, detail);
                    if (cfgI (s).extra[2] == 0 && avoid) { origin = Origin::style; detail = style.file; }
                    add (U ("Relación con el kick"), avoid ? U ("Evita el kick") : cfgI (s).toggle ? U ("Sigue al kick") : U ("Libre"), origin, detail);
                }
                else
                    addGet (info.toggleName, [&cfgI] (const SongSettings& x) { return cfgI (x).toggle ? 1 : 0; }, cfgI (s).toggle ? U ("Sí") : "No", false);
            }
        }

        // Opciones de "Más": ritmo comunes y extras propios.
        const auto& common = RhythmOptions::common();
        for (int o = 0; o < (int) common.size() && o < kNumRhythmOptions; ++o)
        {
            const int eff = RhythmOptions::effectiveRhythm (s, t, piece, o);
            const auto value = eff == 0 ? U ("lo del generador") : label (common[(size_t) o].values, eff);
            const bool rule = Style::ruleValue (style.rhythm, id, melodic, o, -1) >= 0;
            addGet (common[(size_t) o].name,
                    [t, piece, o] (const SongSettings& x) { return (piece >= 0 ? x.pieces[(size_t) piece].rhythm : x.instruments[(size_t) t].rhythm)[(size_t) o]; },
                    value, true, rule ? style.file : U ("valor neutro"));
        }
        const auto& extras = piece >= 0 ? RhythmOptions::extrasForPiece (piece) : RhythmOptions::extrasForInstrument (t);
        for (int o = 0; o < (int) extras.size() && o < kNumExtras; ++o)
        {
            if (piece < 0 && ((o == 0 && (t == Instrument::Synth || t == Instrument::Chords)) || (o == 2 && t == Instrument::Bass)))
                continue;   // ya están en Rol / Voicing / Relación con el kick
            const int eff = RhythmOptions::effectiveExtra (s, t, piece, o);
            addGet (U ("Más/") + extras[(size_t) o].name,
                    [t, piece, o] (const SongSettings& x) { return (piece >= 0 ? x.pieces[(size_t) piece].extra : x.instruments[(size_t) t].extra)[(size_t) o]; },
                    label (extras[(size_t) o].values, eff), true,
                    Style::ruleValue (style.extras, id, melodic, o, -1) >= 0 ? style.file : U ("valor neutro"));
        }
    }

    std::vector<TraceRow> explainStages (const Stages& st, const Variation* v, int part)
    {
        std::vector<TraceRow> rows;
        const auto& s = st.full;
        const auto& g = Style::find (s.style);
        auto global = [&rows] (const juce::String& setting, const juce::String& value, const juce::String& origin, const juce::String& detail = {})
        {
            rows.push_back ({ "General", setting, value, origin, detail });
        };
        global (U ("Género"), g.profile.name, Origin::user, g.file);
        global ("Parte", Arrange::name (part), Origin::user);
        {
            juce::String origin = Origin::user, detail;
            if (st.user.mood == Mood::randomName()) { origin = Origin::random; detail = "semilla " + juce::String (st.seed); }
            else if (st.desc.mood != st.part.mood) origin = Origin::description;
            else if (st.moodName.isEmpty()) origin = Origin::style;
            global (U ("Emoción"), st.moodName.isEmpty() ? U ("Según género") : st.moodName, origin, detail);
        }
        global ("Tempo", juce::String (st.user.bpm, 1) + " BPM", std::abs (st.user.bpm - g.profile.bpm) > 0.01 ? Origin::user : Origin::style);
        global ("Tonalidad", s.key.toString(), st.desc.key.root != st.part.key.root || st.desc.key.scale != st.part.key.scale ? Origin::description : Origin::user);
        if (s.chordsText.isNotEmpty())
            global ("Acordes", s.chordsText, st.desc.chordsText != st.part.chordsText ? Origin::description : Origin::user);
        else
            global ("Acordes", v != nullptr ? v->chords : U ("automáticos"), st.moodName.isNotEmpty() ? Origin::mood : Origin::random,
                    (st.moodName.isNotEmpty() ? U ("progresiones de ") + st.moodName + ", " : juce::String()) + "semilla " + juce::String (st.seed));
        {
            const float sw = v != nullptr ? v->swing : RuleGenerator::swingFor (s);
            global ("Swing", juce::String (juce::roundToInt (sw * 100.0f)) + " %", s.swing < 0 ? Origin::style : Origin::user,
                    s.swing < 0 ? g.file : juce::String());
        }
        global ("Semilla", juce::String (st.seed), Origin::random, U ("misma semilla y mismos ajustes = mismas notas"));
        global ("Compases", juce::String (s.bars), st.desc.bars != st.part.bars ? Origin::description : Origin::user);

        for (auto& info : allInstruments())
        {
            if (! RuleGenerator::isEnabled (s, info.type)) continue;
            if (v != nullptr && v->find (info.type) == nullptr) continue;
            if (info.type == Instrument::Drums)
            {
                explainTrack (rows, st, Instrument::Drums, -1);
                for (int i = 0; i < DrumMap::kNumPieces; ++i)
                    if (s.pieces[(size_t) i].enabled) explainTrack (rows, st, Instrument::Drums, i);
                continue;
            }
            explainTrack (rows, st, info.type, -1);
        }
        return rows;
    }

    juce::String csvField (const juce::String& f)
    {
        if (! f.containsAnyOf (",\"\n")) return f;
        return "\"" + f.replace ("\"", "\"\"") + "\"";
    }
}

std::vector<TraceRow> explain (const SongSettings& user, const Variation& v)
{
    if (v.seed == 0) return {};
    // Tema entero: los valores de su drop (las demás partes solo apagan pistas y cambian redobles).
    const int part = v.part == Arrange::Song ? (int) Arrange::Drop : v.part;
    return explainStages (stagesFor (user, v.seed, part, v.mood), &v, part);
}

std::vector<TraceRow> styleTable (const juce::String& style, const juce::String& mood, int part, int vary, juce::int64 seed)
{
    SongSettings s;
    s.style = style;
    s.bpm = genreFor (style).bpm;
    s.mood = mood;
    s.vary = juce::jlimit (0, 2, vary);
    applyGenreTracks (s);
    if (part == Arrange::Song) part = Arrange::Drop;   // Tema entero: los valores de su drop
    s.part = part;
    auto rows = explainStages (stagesFor (s, seed, part, {}), nullptr, part);
    for (auto& r : rows)
    {
        if (r.origin == juce::String (Origin::random) && r.detail.isEmpty()) r.detail = U ("depende de la semilla");
        // Sin generar nadie ha tocado nada: lo que la traza llama "usuario" es el valor de fábrica.
        if (r.origin == juce::String (Origin::user) && r.setting != "Parte" && r.setting != U ("Género")) r.origin = Origin::factory;
    }
    rows.erase (std::remove_if (rows.begin(), rows.end(), [] (const TraceRow& r) { return r.setting == "Semilla"; }), rows.end());
    return rows;
}

juce::String originLetter (const juce::String& o)
{
    if (o == Origin::style) return "G";
    if (o == Origin::mood) return "E";
    if (o == Origin::part) return "P";
    if (o == Origin::user) return "U";
    if (o == Origin::description) return "D";
    if (o == Origin::random) return "A";
    if (o == "critico") return "C";
    return juce::String::fromUTF8 ("\xc2\xb7");
}

std::vector<PatternRow> patternTable (const PatternQuery& q)
{
    const int part = q.part == Arrange::Song ? (int) Arrange::Drop : q.part;
    const auto rowsA = q.variation != nullptr ? explain (q.generatedWith, *q.variation)
                                              : styleTable (q.styleA, q.mood, part, q.vary, q.seed);
    const juce::int64 seed = q.variation != nullptr ? q.variation->seed : q.seed;
    const auto rowsB = styleTable (q.styleB, q.variation != nullptr ? q.generatedWith.mood : q.mood, part, q.vary, seed);
    auto key = [] (const TraceRow& r) { return r.track + "\x01" + r.setting; };
    std::map<juce::String, TraceRow> b;
    for (auto& r : rowsB) b[key (r)] = r;

    // ¿Sale igual en los 22 géneros (con la misma emoción, parte y semilla)? Entonces el género no lo toca.
    std::map<juce::String, std::set<juce::String>> values;
    std::map<juce::String, int> seen;
    const int genres = (int) Style::genres().size();
    for (auto& g : Style::genres())
        for (auto& r : styleTable (g.profile.name, q.mood, part, q.vary, seed))
        {
            values[key (r)].insert (r.value);
            ++seen[key (r)];
        }

    std::vector<PatternRow> out;
    for (auto& r : rowsA)
    {
        // Semilla, género y parte ya están en los filtros de arriba.
        if (r.track == "General" && (r.setting == "Semilla" || r.setting == U ("Género") || r.setting == "Parte")) continue;
        PatternRow p;
        p.track = r.track;
        p.setting = r.setting;
        p.a = r;
        if (auto it = b.find (key (r)); it != b.end()) p.b = it->second;
        const auto k = key (r);
        p.sameEverywhere = r.track != "General" && seen[k] == genres && values[k].size() == 1;
        if (r.origin == juce::String (Origin::random))
        {
            p.level = 2;
            p.warning = U ("¡al azar! ") + r.detail;
        }
        else if (r.origin == juce::String (Origin::part))
        {
            p.level = 2;
            p.warning = U ("¡pisado por la parte! (") + r.detail + ")";
        }
        else if (p.sameEverywhere && (r.origin == juce::String (Origin::style) || r.origin == juce::String (Origin::factory)))
        {
            p.level = 2;
            p.warning = U ("igual en todos los géneros");
        }
        else if (p.b.value.isEmpty())
        {
            p.level = 1;
            p.warning = U ("solo en ") + Style::find (q.styleA).profile.name;
        }
        else if (p.b.value == r.value)
        {
            p.level = 0;
            p.warning = "igual";
        }
        else
        {
            p.level = 1;
            p.warning = r.origin == juce::String (Origin::user) ? U ("tocado por ti")
                      : r.origin == juce::String (Origin::mood) ? U ("cambia por emoción")
                      : r.origin == juce::String (Origin::description) ? U ("de la descripción")
                      : U ("cambia por género");
        }
        out.push_back (p);
    }
    return out;
}

juce::String patternText (const std::vector<PatternRow>& rows, const PatternQuery& q)
{
    const auto a = Style::find (q.styleA).profile.name, b = Style::find (q.styleB).profile.name;
    juce::String t;
    t << U ("Rhythm AI 2 · Patrones por género: ") << a << U (" comparado con ") << b
      << U (" · emoción ") << (q.mood.isEmpty() ? U ("según género") : q.mood)
      << U (" · parte ") << Arrange::name (q.part) << U (" · Variar estilo ") << q.vary
      << U (" · semilla ") << (q.variation != nullptr ? q.variation->seed : q.seed) << "\n";
    t << U ("Origen: G género, E emoción, P parte, U usuario, D descripción, A azar, C crítico, · de fábrica.\n\n");
    t << U ("pista | ajuste | ") << a << " | " << b << U (" | aviso\n");
    for (auto& r : rows)
        t << r.track << " | " << r.setting << " | " << r.a.value << " (" << originLetter (r.a.origin) << ") | "
          << (r.b.value.isEmpty() ? juce::String (U ("—")) : r.b.value + " (" + originLetter (r.b.origin) + ")") << " | " << r.warning << "\n";
    return t;
}

juce::String toCsv (const std::vector<TraceRow>& rows, const CsvContext& c)
{
    juce::String out = juce::String::fromUTF8 ("\xef\xbb\xbf");
    out << "familia,genero,emocion,parte,semilla,variacion,pista,ajuste,valor,origen,detalle_origen\n";
    for (auto& r : rows)
    {
        juce::StringArray f { c.family, c.genre, c.mood, c.part, c.seed != 0 ? juce::String (c.seed) : juce::String(),
                              c.variation > 0 ? juce::String (c.variation) : juce::String(), r.track, r.setting, r.value, r.origin, r.detail };
        for (auto& x : f) x = csvField (x);
        out << f.joinIntoString (",") << "\n";
    }
    return out;
}
}
