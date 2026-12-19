#include "Style.h"
#include "BinaryData.h"

namespace Style
{
namespace
{
    struct Data
    {
        std::vector<Genre> genres;
        std::vector<const Drums*> drums;
        std::vector<std::pair<juce::String, juce::String>> aliases;   // texto, género
        juce::String fallback;
        std::vector<Mood::Profile> moods;
        juce::StringArray errors;
    };

    juce::var readResource (const juce::String& file, juce::StringArray& errors)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (file == BinaryData::originalFilenames[i])
            {
                int size = 0;
                const char* bytes = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
                juce::var v;
                const auto result = juce::JSON::parse (juce::String::fromUTF8 (bytes, size), v);
                if (result.failed()) { errors.add (file + ": " + result.getErrorMessage()); return {}; }
                return v;
            }
        errors.add (file + ": no está en el plugin");
        return {};
    }

    std::vector<int> ints (const juce::var& v)
    {
        std::vector<int> r;
        if (auto* a = v.getArray()) for (auto& x : *a) r.push_back ((int) x);
        return r;
    }

    juce::StringArray strings (const juce::var& v)
    {
        juce::StringArray r;
        if (auto* a = v.getArray()) for (auto& x : *a) r.add (x.toString());
        return r;
    }

    std::vector<Rule> rules (const juce::var& v, const char* key, bool rhythm)
    {
        std::vector<Rule> r;
        if (auto* a = v.getArray())
            for (auto& x : *a)
            {
                Rule rule;
                rule.track = x["pista"].toString();
                rule.option = rhythm ? rhythmKeys().indexOf (x[key].toString()) : (int) x[key];
                rule.value = (int) x["valor"];
                if (rule.option >= 0) r.push_back (rule);
            }
        return r;
    }

    Genre readGenre (const juce::var& v, const juce::String& file, juce::StringArray& errors)
    {
        Genre g;
        g.file = file;
        auto& p = g.profile;
        p.name = v["nombre"].toString();
        p.family = v["familia"].toString();
        p.bpm = (double) v["tempo"];
        p.minor = (bool) v["menor"];
        p.hint = v["descripcion_ia"].toString();
        p.uses = strings (v["pistas"]).joinIntoString (" ");
        const auto sg = v["segun_genero"];
        p.bassMove = (int) sg["bajo_movimiento"];
        p.bassLong = (bool) sg["bajo_notas_largas"] ? 1 : 0;
        p.chordRhythm = (int) sg["acordes_ritmo"];
        p.leadStyle = (int) sg["lead_estilo"];
        p.pluckPattern = (int) sg["pluck_patron"];
        // Rol del synth: un número (0 Riff, 1 Stab, 2 Contramelodía, 3 Pito) o, si el género usa un rol
        // del "Rol extra" (Hoover...), {"suena": "Hoover", "si_quitas_el_hoover": "Stab"}: un solo sitio.
        juce::String extraRole;
        if (const auto role = sg["synth_rol"]; role.isObject())
        {
            static const juce::StringArray baseRoles { "Riff", "Stab", juce::String::fromUTF8 ("Contramelodía"), "Pito (newstyle)" };
            extraRole = role["suena"].toString();
            p.synthRole = juce::jmax (0, baseRoles.indexOf (role["si_quitas_el_hoover"].toString(), true));
        }
        else
            p.synthRole = (int) role;

        const auto drums = v["bateria"];
        if (drums.isObject())
        {
            g.hasDrums = true;
            g.drums.swing = (float) (double) drums["swing"];
            if (auto* lanes = drums["carriles"].getArray())
                for (auto& l : *lanes)
                {
                    Lane lane;
                    lane.piece = l["pieza"].toString();
                    lane.vel = (int) l["vel"];
                    if (auto* prob = l["prob"].getArray())
                        for (int k = 0; k < juce::jmin (16, prob->size()); ++k) lane.prob[(size_t) k] = (float) (double) (*prob)[k];
                    g.drums.lanes.push_back (lane);
                }
        }
        g.rhythm = rules (v["mas_ritmo"], "opcion", true);
        g.extras = rules (v["mas_extras"], "extra", false);
        if (extraRole.isNotEmpty())
        {
            static const juce::StringArray extraRoles { "Hoover", "Riff de una nota", "Acid", "Stab de rave" };
            if (const int k = extraRoles.indexOf (extraRole, true); k >= 0)
                g.extras.push_back ({ "synth", 0, k + 2 });
            else
                errors.add (file + ": synth_rol.suena desconocido: " + extraRole);
        }
        g.moods = strings (v["emociones"]);
        const auto va = v["variar"];
        g.variety = { ints (va["bajo"]), ints (va["lead"]), ints (va["acordes"]), ints (va["pluck"]), ints (va["synth"]), strings (va["agrupaciones"]) };
        if (auto* a = v["progresiones"]["menor"].getArray()) for (auto& x : *a) g.minorProgs.push_back (ints (x));
        if (auto* a = v["progresiones"]["mayor"].getArray()) for (auto& x : *a) g.majorProgs.push_back (ints (x));
        if (auto* o = v["valores"].getDynamicObject())
            for (auto& kv : o->getProperties())
            {
                Level l;
                l.track = kv.name.toString();
                if (kv.value.hasProperty ("densidad")) l.density = (float) (double) kv.value["densidad"];
                if (kv.value.hasProperty ("octava")) { l.octave = (int) kv.value["octava"]; l.hasOctave = true; }
                g.levels.push_back (l);
            }
        g.reserved = v["reservado"];
        return g;
    }

    Mood::Profile readMood (const juce::var& v)
    {
        Mood::Profile m;
        m.name = v["nombre"].toString();
        m.hint = v["descripcion_ia"].toString();
        m.energy = (int) v["energia"];
        if (auto* a = v["progresiones_menor"].getArray()) for (auto& x : *a) m.minorProgs.push_back (ints (x));
        if (auto* a = v["progresiones_mayor"].getArray()) for (auto& x : *a) m.majorProgs.push_back (ints (x));
        m.dynamics = (int) v["dinamica"];
        m.leadContour = (int) v["lead_contorno"];
        m.leadIntervals = (int) v["lead_intervalos"];
        m.humanize = (int) v["humanizar"];
        m.swing = (float) (double) v["swing"];
        m.openHat = (int) v["open_hat"];
        m.bassMoves = ints (v["bajo_movimientos"]);
        m.leadStyles = ints (v["lead_estilos"]);
        m.chordRhythms = ints (v["acordes_ritmos"]);
        return m;
    }

    const Data& data()
    {
        static const Data d = []
        {
            Data r;
            const auto index = readResource ("indice.json", r.errors);
            for (auto& file : strings (index["generos"]))
            {
                const auto v = readResource (file, r.errors);
                if (! v.isObject()) continue;
                r.genres.push_back (readGenre (v, file, r.errors));
            }
            if (auto* a = index["alias"].getArray())
                for (auto& x : *a) r.aliases.push_back ({ x[0].toString(), x[1].toString() });
            r.fallback = index["por_defecto"].toString();
            if (r.genres.empty())     // nunca debería pasar: un género mínimo para no quedarse sin nada
            {
                Genre libre;
                libre.profile = { "Libre", 110, true, 0, 0, 0, 0, 0, 0, {}, "Otros", {} };
                r.genres.push_back (libre);
                r.fallback = "Libre";
            }
            for (auto& g : r.genres) if (g.hasDrums) r.drums.push_back (&g.drums);
            if (r.drums.empty()) { static const Drums none; r.drums.push_back (&none); }

            const auto moods = readResource (index.getProperty ("emociones", "emociones.json").toString(), r.errors);
            if (auto* a = moods["emociones"].getArray()) for (auto& x : *a) r.moods.push_back (readMood (x));
           #if JUCE_DEBUG
            for (auto& e : r.errors) DBG ("Estilos: " << e);
           #endif
            jassert (r.errors.isEmpty());
            return r;
        }();
        return d;
    }

    const Genre* named (const juce::String& name)
    {
        for (auto& g : data().genres) if (g.profile.name == name) return &g;
        return nullptr;
    }
}

const std::vector<Genre>& genres() { return data().genres; }

const Genre& find (const juce::String& style)
{
    const auto& d = data();
    const Genre* best = nullptr;      // el nombre más largo gana: "Hard techno" antes que "Techno"
    for (auto& g : d.genres)
        if (style.containsIgnoreCase (g.profile.name) && (best == nullptr || g.profile.name.length() > best->profile.name.length())) best = &g;
    if (best != nullptr) return *best;
    for (auto& a : d.aliases)
        if (style.containsIgnoreCase (a.first))
            if (auto* g = named (a.second)) return *g;
    if (auto* g = named (d.fallback)) return *g;
    return d.genres.back();
}

bool known (const juce::String& style)
{
    if (style.trim().isEmpty()) return false;
    const auto& d = data();
    for (auto& g : d.genres) if (style.containsIgnoreCase (g.profile.name)) return true;
    for (auto& a : d.aliases) if (style.containsIgnoreCase (a.first) && named (a.second) != nullptr) return true;
    return false;
}

const Drums& drumsFor (const juce::String& style)
{
    const auto& g = find (style);
    return g.hasDrums ? g.drums : *data().drums.front();
}

const std::vector<const Drums*>& allDrums() { return data().drums; }

int ruleValue (const std::vector<Rule>& rules, const juce::String& trackId, bool melodic, int option, int fallback)
{
    int group = -1, all = -1;
    for (auto& r : rules)
    {
        if (r.option != option) continue;
        if (r.track == trackId) return r.value;
        if (melodic && r.track == "melodicas") group = r.value;
        else if (r.track == "*") all = r.value;
    }
    return group >= 0 ? group : all >= 0 ? all : fallback;
}

const Level* levelFor (const Genre& g, const juce::String& trackId)
{
    for (auto& l : g.levels) if (l.track == trackId) return &l;
    return nullptr;
}

void applyLevels (SongSettings& s)
{
    const auto& g = find (s.style);
    if (g.levels.empty()) return;
    for (auto& info : allInstruments())
    {
        if (info.type == Instrument::Drums) continue;
        auto& c = s.instruments[(size_t) info.type];
        if (c.locked) continue;
        if (const auto* l = levelFor (g, info.id))
        {
            if (l->density >= 0.0f && c.density == 0.5f) c.density = l->density;
            if (l->hasOctave && c.octave == 0) c.octave = l->octave;
        }
    }
    for (int i = 0; i < DrumMap::kNumPieces; ++i)
    {
        auto& pc = s.pieces[(size_t) i];
        if (pc.locked) continue;
        if (const auto* l = levelFor (g, DrumMap::all()[(size_t) i].id))
            if (l->density >= 0.0f && pc.density == 0.5f) pc.density = l->density;
    }
}

Theory::Progression automaticProgression (const SongSettings& s, juce::Random& rng)
{
    const auto& g = find (s.style);
    const auto& pool = Theory::scales()[(size_t) s.key.scale].minorHarmony ? g.minorProgs : g.majorProgs;
    if (pool.empty()) return Theory::automatic (s.key, s.bars, rng);
    return Theory::varied (s.key, pool[(size_t) rng.nextInt ((int) pool.size())], s.bars, rng);
}

const std::vector<Mood::Profile>& moods() { return data().moods; }
juce::StringArray loadErrors() { return data().errors; }

const juce::StringArray& rhythmKeys()
{
    static const juce::StringArray k { "figura", "puntillo", "tresillos", "agrupacion", "posicion", "redoble", "redoble_velocidad",
                                       "acento", "dinamica", "fantasmas", "humanizar", "frase" };
    jassert (k.size() == kNumRhythmOptions);
    return k;
}
}
