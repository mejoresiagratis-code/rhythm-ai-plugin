// Sondeo de Calidad (QA): para cada género, emoción y "Variar estilo", genera las 8 variaciones como el plugin
// y vuelca el valor efectivo de cada ajuste de cada pista, su origen y si cambia entre variaciones.
// Salida: CSV (argv[1]) y resumen (argv[2]).
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <map>
#include <set>
#include <fstream>
#include "../Source/Generator.h"
#include "../Source/Mood.h"
#include "../Source/Rhythm.h"
#include "../Source/Arrange.h"

namespace
{
constexpr int kVars = 8;

struct Cell { std::vector<juce::String> values; };   // un valor por variación
using Key = std::pair<juce::String, juce::String>;     // (pista, ajuste)
using Table = std::map<Key, Cell>;

juce::String csv (juce::String s)
{
    if (s.containsAnyOf (",\"\n")) return "\"" + s.replace ("\"", "\"\"") + "\"";
    return s;
}

juce::String effOpt (int option, int genreDefault) { return juce::String (option <= 0 ? genreDefault : option - 1); }

// Valor efectivo de las opciones A/B de cada instrumento (como Generator.cpp:eff).
juce::String optText (Instrument t, bool isA, const SongSettings& s)
{
    const auto& info = infoFor (t);
    const auto& c = s.instruments[(size_t) t];
    const auto& g = genreFor (s.style);
    const auto& names = isA ? info.optionA : info.optionB;
    const int raw = isA ? c.optionA : c.optionB;
    int idx = -1; bool hasGenre = names[0].startsWith (U ("Según"));
    if (hasGenre)
    {
        int def = -1;
        if (t == Instrument::Bass) def = isA ? g.bassLong : g.bassMove;
        if (t == Instrument::Chords && ! isA) def = g.chordRhythm;
        if (t == Instrument::Lead && ! isA) def = g.leadStyle;
        if (t == Instrument::Pluck && isA) def = g.pluckPattern;
        if (t == Instrument::Synth && isA) def = g.synthRole;
        idx = (raw <= 0 ? def : raw - 1) + 1;
    }
    else idx = raw;
    return juce::isPositiveAndBelow (idx, names.size()) ? names[idx] : juce::String (idx);
}

void addSettings (Table& tab, int vi, const SongSettings& s, const Variation& v)
{
    auto put = [&] (const juce::String& track, const juce::String& name, const juce::String& val)
    {
        auto& c = tab[{ track, name }];
        c.values.resize (kVars);
        c.values[(size_t) vi] = val;
    };
    const auto& com = RhythmOptions::common();
    put ("(global)", "tempo BPM", juce::String (genreFor (s.style).bpm));
    put ("(global)", "swing efectivo", juce::String (RuleGenerator::swingFor (s), 3));
    put ("(global)", "emocion usada", v.mood.isEmpty() ? juce::String ("-") : v.mood);
    put ("(global)", "acordes", v.chords);
    put ("(global)", "escala", v.key);
    put ("(global)", "receta variacion", juce::String (vi));

    for (auto& info : allInstruments())
    {
        if (info.type == Instrument::Drums) continue;
        const auto t = info.type;
        const auto& c = s.instruments[(size_t) t];
        if (! c.enabled) continue;
        const auto tr = info.label;
        put (tr, "densidad %", juce::String (juce::roundToInt (c.density * 100)));
        put (tr, "octava", juce::String (c.octave));
        put (tr, "A: " + info.optionAName, optText (t, true, s));
        put (tr, "B: " + info.optionBName, optText (t, false, s));
        put (tr, "T: " + info.toggleName, c.toggle ? "si" : "no");
        for (int o = 0; o < kNumRhythmOptions; ++o)
        {
            const int e = RhythmOptions::effectiveRhythm (s, t, -1, o);
            const auto& vals = com[(size_t) o].values;
            put (tr, "Mas/" + com[(size_t) o].name, juce::isPositiveAndBelow (e, vals.size()) ? vals[e] : juce::String (e));
        }
        const auto& ex = RhythmOptions::extrasForInstrument (t);
        for (size_t o = 0; o < ex.size(); ++o)
        {
            const int e = RhythmOptions::effectiveExtra (s, t, -1, (int) o);
            put (tr, "Extra/" + ex[o].name, juce::isPositiveAndBelow (e, ex[o].values.size()) ? ex[o].values[e] : juce::String (e));
        }
        // Resultado medido.
        if (auto* trk = v.find (t))
        {
            double p = 0, vel = 0, len = 0; int lo = 999, hi = -1, off = 0;
            for (auto& n : trk->notes) { p += n.pitch; vel += n.velocity; len += n.length; lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); off += (n.step % kStepsPerBeat) != 0 ? 1 : 0; }
            const double k = juce::jmax<size_t> (1, trk->notes.size());
            put (tr, "=notas", juce::String ((int) trk->notes.size()));
            put (tr, "=nota media", juce::String (p / k, 1));
            put (tr, "=rango", juce::String (lo) + "-" + juce::String (hi));
            put (tr, "=velocity media", juce::String (vel / k, 0));
            put (tr, "=duracion media (pasos/96)", juce::String (len / k, 1));
            put (tr, "=% fuera del tiempo", juce::String (juce::roundToInt (100.0 * off / k)));
            juce::String steps; for (auto& n : trk->notes) steps << n.step << ".";
            put (tr, "=ritmo (huella de pasos)", juce::String::toHexString (steps.hashCode64()).substring (0, 8));
        }
    }
    const auto* drums = v.find (Instrument::Drums);
    for (int p = 0; p < DrumMap::kNumPieces; ++p)
    {
        const auto& pc = s.pieces[(size_t) p];
        if (! pc.enabled) continue;
        const auto tr = "Perc/" + DrumMap::all()[(size_t) p].label;
        put (tr, "densidad %", juce::String (juce::roundToInt (pc.density * 100)));
        put (tr, "patron", pc.pattern == 0 ? "Segun estilo" : pc.pattern == 1 ? "Simple" : "Complejo");
        for (int o = 0; o < kNumRhythmOptions; ++o)
        {
            const int e = RhythmOptions::effectiveRhythm (s, Instrument::Drums, p, o);
            const auto& vals = com[(size_t) o].values;
            put (tr, "Mas/" + com[(size_t) o].name, juce::isPositiveAndBelow (e, vals.size()) ? vals[e] : juce::String (e));
        }
        const auto& ex = RhythmOptions::extrasForPiece (p);
        for (size_t o = 0; o < ex.size(); ++o)
        {
            const int e = RhythmOptions::effectiveExtra (s, Instrument::Drums, p, (int) o);
            put (tr, "Extra/" + ex[o].name, juce::isPositiveAndBelow (e, ex[o].values.size()) ? ex[o].values[e] : juce::String (e));
        }
        if (drums != nullptr)
        {
            const int note = DrumMap::all()[(size_t) p].note;
            int n = 0, on = 0; double vel = 0; std::set<int> tunes;
            for (auto& x : drums->notes) if (x.pitch == note) { ++n; vel += x.velocity; on += x.step % kStepsPerBeat == 0 ? 1 : 0; tunes.insert (x.tune); }
            put (tr, "=golpes", juce::String (n));
            put (tr, "=% en el tiempo", juce::String (n ? juce::roundToInt (100.0 * on / n) : 0));
            put (tr, "=velocity media", juce::String (n ? vel / n : 0.0, 0));
            put (tr, "=afinaciones distintas", juce::String ((int) tunes.size()));
            juce::String steps; for (auto& x : drums->notes) if (x.pitch == note) steps << x.step << ".";
            put (tr, "=ritmo (huella de pasos)", juce::String::toHexString (steps.hashCode64()).substring (0, 8));
        }
    }
}

// Genera las 8 variaciones como el plugin y devuelve la tabla y las firmas de cada variación.
Table run (const juce::String& style, const juce::String& mood, int vary, std::vector<juce::String>* sigs, Table* noPart = nullptr)
{
    SongSettings s;
    s.style = style;
    applyGenreTracks (s);
    s.bpm = genreFor (style).bpm;
    s.key.scale = genreFor (style).minor ? 1 : 0;
    s.bars = 4;
    s.mood = mood;
    s.vary = vary;
    Table tab;
    juce::Random rng (20261210);   // mismas semillas en todas las combinaciones: se pueden comparar
    juce::Random planRng (7);
    const auto plan = Mood::plan (s, kVars, planRng);
    for (int i = 0; i < kVars; ++i)
    {
        auto v = RuleGenerator::generateVariation (s, i, rng, nullptr, plan[i]);
        auto partUser = Arrange::partSettings (s, s.part);
        const auto res = Mood::resolve (partUser, v.seed, plan[i]);
        addSettings (tab, i, res.settings, v);
        if (noPart != nullptr) addSettings (*noPart, i, Mood::resolve (s, v.seed, plan[i]).settings, v);   // sin la parte (Groove)
        if (sigs != nullptr)
        {
            juce::String sig;
            for (auto& t : v.tracks) for (auto& n : t.notes) sig << n.step << "," << n.pitch << "," << n.length << ";";
            sigs->push_back (sig);
        }
    }
    return tab;
}

juce::String mode (const std::vector<juce::String>& v)
{
    std::map<juce::String, int> c;
    for (auto& x : v) ++c[x];
    juce::String best; int n = -1;
    for (auto& [k, m] : c) if (m > n) { best = k; n = m; }
    return best;
}
int distinct (const std::vector<juce::String>& v) { return (int) std::set<juce::String> (v.begin(), v.end()).size(); }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::ofstream out (argc > 1 ? argv[1] : "/tmp/equipo/calidad-ajustes.csv");
    std::ofstream sum (argc > 2 ? argv[2] : "/tmp/qa-build/probe-resumen.txt");
    out << "\xEF\xBB\xBF";   // BOM para Excel
    out << "familia,genero,emocion,parte,variar_estilo,pista,ajuste,valor_mas_comun,valores_en_las_8_variaciones,valores_distintos,cambia_entre_variaciones,origen,valor_solo_genero\n";

    // Para el resumen: valor modal por (pista, ajuste) en cada género (sin emoción ni variar) y en cada emoción.
    std::map<Key, std::map<juce::String, juce::String>> byGenre;           // ajuste -> género -> valor
    std::map<Key, std::set<juce::String>> moodChanges;                      // ajuste -> géneros donde la emoción lo cambia
    std::map<Key, std::set<juce::String>> varyChanges;
    std::map<Key, std::set<juce::String>> randomInBase;                     // cambia entre variaciones sin emoción ni variar
    std::map<Key, int> genresPresent;
    int rows = 0, sameVariationSets = 0, sets = 0;
    juce::StringArray identicalReport;

    for (auto& fam : styleFamilies())
        for (auto& style : fam.second)
        {
            const auto base = run (style, {}, 0, nullptr);
            for (auto& [k, c] : base)
            {
                byGenre[k][style] = mode (c.values);
                ++genresPresent[k];
                if (distinct (c.values) > 1) randomInBase[k].insert (style);
            }
            juce::StringArray moods { "" };
            moods.addArray (Mood::namesFor (style));
            moods.add (Mood::randomName());
            for (auto& mood : moods)
            {
                const auto moodOnly = mood.isEmpty() ? base : run (style, mood, 0, nullptr);
                for (int vary : { 0, 2 })
                {
                    std::vector<juce::String> sigs;
                    Table noPart;
                    const auto tab = run (style, mood, vary, &sigs, &noPart);
                    ++sets;
                    std::set<juce::String> uniq (sigs.begin(), sigs.end());
                    if ((int) uniq.size() < kVars)
                    {
                        ++sameVariationSets;
                        identicalReport.add (style + " / " + (mood.isEmpty() ? juce::String ("segun genero") : mood) + " / variar " + juce::String (vary)
                                             + ": " + juce::String ((int) uniq.size()) + " distintas de 8");
                    }
                    for (auto& [k, c] : tab)
                    {
                        const bool measured = k.second.startsWith ("=");
                        juce::StringArray origins;
                        auto gIt = base.find (k);
                        auto mIt = moodOnly.find (k);
                        for (int i = 0; i < kVars; ++i)
                        {
                            const auto& val = c.values[(size_t) i];
                            juce::String o;
                            if (measured) o = "resultado del motor";
                            else if (k.second == "densidad %" && gIt != base.end() && val == gIt->second.values[(size_t) i]) o = "usuario (por defecto)";
                            else if (k.second == "receta variacion") o = "numero de variacion";
                            else if (auto np = noPart.find (k); np != noPart.end() && ! k.first.startsWith ("(global)") && val != np->second.values[(size_t) i]) o = "parte (Groove)";
                            else if (gIt != base.end() && val == gIt->second.values[(size_t) i]) o = "genero";
                            else if (mIt != moodOnly.end() && val == mIt->second.values[(size_t) i]) o = mood == Mood::randomName() ? "emocion (al azar)" : "emocion";
                            else o = "variar estilo";
                            origins.addIfNotAlreadyThere (o);
                        }
                        const int d = distinct (c.values);
                        if (d > 1 && ! measured && k.second != "receta variacion") origins.add ("azar (semilla)");
                        if (! measured && gIt != base.end() && mode (c.values) != mode (gIt->second.values))
                        {
                            if (vary == 0) moodChanges[k].insert (style);
                            else if (mIt != moodOnly.end() && mode (c.values) != mode (mIt->second.values)) varyChanges[k].insert (style);
                        }
                        juce::StringArray all;
                        for (auto& x : c.values) all.add (x);
                        out << csv (fam.first) << "," << csv (style) << "," << csv (mood.isEmpty() ? "Segun genero" : mood) << ",Groove,"
                            << (vary == 0 ? "No" : "Mucho") << "," << csv (k.first) << "," << csv (k.second) << "," << csv (mode (c.values)) << ","
                            << csv (all.joinIntoString (" | ")) << "," << d << "," << (d > 1 ? "si" : "no") << "," << csv (origins.joinIntoString (" + ")) << ","
                            << csv (gIt != base.end() ? mode (gIt->second.values) : juce::String ("-")) << "\n";
                        ++rows;
                    }
                }
            }
        }

    sum << "Filas CSV: " << rows << "\nConjuntos de 8 variaciones: " << sets << ", con alguna repetida: " << sameVariationSets << "\n";
    for (auto& r : identicalReport) sum << "  " << r << "\n";
    const int nGenres = availableStyles().size();
    sum << "\n== Ajustes (no medidos) cuyo valor NO cambia entre generos (mismo valor en todos los generos donde la pista existe) ==\n";
    for (auto& [k, m] : byGenre)
    {
        if (k.second.startsWith ("=")) continue;
        std::set<juce::String> vals;
        for (auto& [g, v] : m) vals.insert (v);
        if (vals.size() == 1) sum << "  " << k.first << " | " << k.second << " = " << *vals.begin() << "  (" << (int) m.size() << "/" << nGenres << " generos)\n";
    }
    sum << "\n== Ajustes que la EMOCION nunca cambia (en ningun genero) ==\n";
    for (auto& [k, m] : byGenre)
        if (! k.second.startsWith ("=") && moodChanges[k].empty()) sum << "  " << k.first << " | " << k.second << "\n";
    sum << "\n== Ajustes que la emocion SI cambia (generos) ==\n";
    for (auto& [k, g] : moodChanges) if (! g.empty()) sum << "  " << k.first << " | " << k.second << ": " << (int) g.size() << " generos\n";
    sum << "\n== Ajustes que Variar estilo=Mucho cambia (ademas de la emocion) ==\n";
    for (auto& [k, g] : varyChanges) if (! g.empty()) sum << "  " << k.first << " | " << k.second << ": " << (int) g.size() << " generos\n";
    sum << "\n== Ajustes que cambian entre las 8 variaciones SIN emocion ni Variar (azar puro) ==\n";
    for (auto& [k, g] : randomInBase) if (! k.second.startsWith ("=")) sum << "  " << k.first << " | " << k.second << ": " << (int) g.size() << " generos\n";
    sum << "\n== Tabla por genero (sin emocion ni variar): valor modal ==\n";
    for (auto& [k, m] : byGenre)
    {
        if (k.second.startsWith ("=")) continue;
        sum << "  " << k.first << " | " << k.second << ": ";
        for (auto& [g, v] : m) sum << g << "=" << v << "; ";
        sum << "\n";
    }
    std::cout << "filas " << rows << std::endl;
    return 0;
}
