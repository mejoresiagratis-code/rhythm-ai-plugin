#include "OllamaGenerator.h"
#include <set>
#include <chrono>
#include <iterator>
#include <map>
#include <algorithm>
#include "Tweaks.h"
#include "Arrange.h"
#include "Mood.h"
#include "Rhythm.h"

namespace
{
    juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> props)
    {
        auto* o = new juce::DynamicObject();
        for (auto& p : props) o->setProperty (p.first, p.second);
        return juce::var (o);
    }

    juce::var strArr (const juce::StringArray& a)
    {
        juce::Array<juce::var> r;
        for (auto& s : a) r.add (s);
        return r;
    }

    // Elementos de percusión que escribe la IA (el riser lo pone el motor de reglas).
    juce::StringArray drumPiecesFor (const SongSettings& s)
    {
        juce::StringArray r;
        for (size_t i = 0; i < s.pieces.size(); ++i)
            if (s.pieces[i].enabled && ! s.pieces[i].locked && DrumMap::all()[i].note != DrumMap::kRiserNote)
                r.add (DrumMap::all()[i].id);
        return r;
    }

    juce::var schemaFor (const SongSettings& s, const std::vector<Instrument>& wanted)
    {
        auto* pistasProps = new juce::DynamicObject();
        juce::StringArray required;

        for (auto type : wanted)
        {
            auto id = infoFor (type).id;
            required.add (id);
            if (type == Instrument::Drums)
            {
                auto* pieces = new juce::DynamicObject();
                for (auto& p : drumPiecesFor (s)) pieces->setProperty (p, obj ({ { "type", "string" } }));
                pistasProps->setProperty (id, obj ({ { "type", "object" }, { "properties", juce::var (pieces) },
                                                     { "required", strArr (drumPiecesFor (s)) } }));
            }
            else
            {
                auto note = obj ({ { "type", "array" }, { "items", obj ({ { "type", "integer" } }) }, { "minItems", 4 }, { "maxItems", 4 } });
                pistasProps->setProperty (id, obj ({ { "type", "array" }, { "items", note } }));
            }
        }

        return obj ({ { "type", "object" },
                      { "properties", obj ({ { "nombre", obj ({ { "type", "string" } }) },
                                             { "descripcion", obj ({ { "type", "string" } }) },
                                             { "pistas", obj ({ { "type", "object" }, { "properties", juce::var (pistasProps) },
                                                                { "required", strArr (required) } }) } }) },
                      { "required", strArr ({ "nombre", "descripcion", "pistas" }) } });
    }

    juce::String describeInstrument (const SongSettings& s, Instrument type)
    {
        auto& info = infoFor (type);
        auto& cfg = s.instruments[(size_t) type];
        const auto range = s.rangeFor (type);
        const int lo = range.first, hi = range.second;
        juce::String d;
        if (type == Instrument::Drums)
        {
            d << "- " << info.id << U (" (percusión, cada elemento es un sample distinto): ");
            juce::StringArray parts;
            static const char* const patterns[] = { "del género", "simple", "complejo" };
            for (size_t i = 0; i < s.pieces.size(); ++i)
                if (s.pieces[i].enabled && ! s.pieces[i].locked && DrumMap::all()[i].note != DrumMap::kRiserNote)
                {
                    auto changes = RhythmOptions::describeChanges (s.pieces[i].rhythm, s.pieces[i].extra, Instrument::Drums, (int) i);
                    parts.add (juce::String (DrumMap::all()[i].id) + " (densidad " + juce::String (juce::roundToInt (s.pieces[i].density * 100))
                               + U ("%, patrón ") + U (patterns[juce::jlimit (0, 2, s.pieces[i].pattern)])
                               + (changes.isNotEmpty() ? "; " + changes : juce::String()) + ")");
                }
            d << parts.joinIntoString (", ") << ". Swing: "
              << (s.swing < 0 ? U ("el del género") : LiveTweaks::swingLabels()[s.swing + 1])
              << ". Redobles al final: " << (cfg.toggle ? U ("sí") : juce::String ("no"));
            return d << "\n";
        }
        auto optionText = [] (const juce::StringArray& opts, int idx) { return opts[juce::jlimit (0, opts.size() - 1, idx)]; };
        d << "- " << info.id << " (" << info.label << "): densidad " << juce::roundToInt (cfg.density * 100) << "%, "
          << info.optionAName << " = " << optionText (info.optionA, cfg.optionA) << ", "
          << info.optionBName << " = " << optionText (info.optionB, cfg.optionB) << ", "
          << info.toggleName << " = " << (cfg.toggle ? U ("sí") : juce::String ("no"));
        d << ". Notas MIDI entre " << lo << " y " << hi;
        auto changes = RhythmOptions::describeChanges (cfg.rhythm, cfg.extra, type, -1);
        if (changes.isNotEmpty()) d << U (". Ritmo pedido: ") << changes;
        if (type == Instrument::Pluck) d << ". Es un pluck de techno: notas cortas y repetitivas";
        return d << "\n";
    }

    const juce::String systemPrompt = U (
        "Eres un productor musical experto. Escribes patrones MIDI para FL Studio en JSON.\n"
        "La rejilla (pasos por compás de 4/4) se indica en cada petición. El paso 0 es el primer tiempo.\n"
        "Batería: una cadena por pieza con un carácter por paso: X = golpe fuerte, x = golpe normal, "
        "g = nota fantasma, . = silencio. Puedes separar compases con |.\n"
        "Instrumentos melódicos: lista de notas [paso, duracion_en_pasos, nota_midi, velocity]. "
        "Un acorde son varias notas con el mismo paso. Usa solo notas de la tonalidad, respeta el rango "
        "y sigue la progresión de acordes indicada. Las partes deben encajar entre sí "
        "(el bajo con el bombo, la melodía sobre los acordes).\n"
        "'nombre': 2-4 palabras en español. 'descripcion': una frase en español sobre el groove.");
}

OllamaGenerator::OllamaGenerator() : juce::Thread ("OllamaGenerator") {}

OllamaGenerator::~OllamaGenerator()
{
    alive->store (false);
    stopThread (4000);
}

bool OllamaGenerator::start (const SongSettings& s, const juce::String& model, const juce::String& host,
                             std::optional<Variation> locked, VariationCallback v, StatusCallback st, bool rulesFill)
{
    if (isThreadRunning()) return false;
    settings = s;
    rulesOn = rulesFill;
    modelName = model.isNotEmpty() ? model : defaultModel();
    hostUrl = host.isNotEmpty() ? host : defaultHost();
    lockedSource = std::move (locked);
    onVariation = std::move (v);
    onStatus = std::move (st);
    startThread();
    return true;
}

juce::String OllamaGenerator::buildRequestBody (const SongSettings& s, const Theory::Progression& prog,
                                                const juce::String& model, const std::vector<Instrument>& wanted)
{
    juce::String user;
    user << U ("Género: ") << s.style << "\n" << genreFor (s.style).hint << "\n";
    user << U ("Donde una opción diga \"Según género\", decide tú lo típico del género.\n");
    user << U ("Si se pide una figura o agrupación (tresillos, galope, clave, fusas...), acércate con la rejilla de semicorcheas: "
               "el plugin la ajusta después.\n");
    if (s.description.isNotEmpty()) user << U ("Descripción: ") << s.description << "\n";
    if (auto* mood = Mood::find (s.mood)) user << U ("Emoción: ") << mood->name << " (" << mood->hint << U (").\n");
    if (s.part != Arrange::Groove && s.part != Arrange::Song) user << U ("Parte de la canción: ") << Arrange::help (s.part) << "\n";
    const int grid = validStepsPerBar (s.stepsPerBar);
    user << U ("Rejilla: ") << grid << U (" pasos por compás (") << gridChoiceLabel (grid).fromFirstOccurrenceOf ("(", false, false).upToLastOccurrenceOf (")", false, false)
         << U ("). Tempo: ") << juce::roundToInt (s.bpm) << " BPM. Compases: " << s.bars
         << " (pasos 0 a " << s.bars * grid - 1 << U ("; cada cadena de batería tiene ") << s.bars * grid << " caracteres)\n"
         << "Tonalidad: " << s.key.toString() << "\n"
         << U ("Progresión:");
    for (auto& c : prog)   // la progresión está en semicorcheas: se pasa a la rejilla pedida
        user << " " << c.symbol << " (pasos " << c.start * grid / kCoarseStepsPerBar << "-" << (c.start + c.length) * grid / kCoarseStepsPerBar - 1 << ")";
    user << "\nInstrumentos:\n";
    for (auto t : wanted) user << describeInstrument (s, t);

    // Los modelos qwen3 / qwen3.5 "piensan" antes de contestar y dejan la respuesta vacía o muy tardía: se apaga ese modo.
    const bool thinker = model.containsIgnoreCase ("qwen3");
    auto body = obj ({
        { "model", model },
        { "stream", false },
        { "format", schemaFor (s, wanted) },
        { "messages", juce::Array<juce::var> { obj ({ { "role", "system" }, { "content", systemPrompt } }),
                                               obj ({ { "role", "user" }, { "content", user } }) } },
        { "options", obj ({ { "temperature", 0.9 }, { "num_ctx", 8192 } }) },
    });
    if (thinker) if (auto* o = body.getDynamicObject()) o->setProperty ("think", false);
    return juce::JSON::toString (body, true);
}

// Crítico básico (#35): ritmos de percusión que la IA escribe pobres y que no se deben ofrecer.
// Pobre = bombo y caja pisando casi los mismos golpes, una pieza en casi todos los pasos, o un compás casi vacío.
static bool drumsLookPoor (const Track& t, int grid, int bars)
{
    auto steps = [&] (int note) { std::set<int> r; for (auto& n : t.notes) if (n.pitch == note) r.insert (n.step); return r; };
    const auto kick = steps (36), snare = steps (38);
    if (kick.size() >= 4 && ! snare.empty())
    {
        int both = 0;
        for (int k : kick) both += (int) snare.count (k);
        if (both * 2 > (int) kick.size()) return true;
    }
    for (auto& piece : DrumMap::all())
    {
        if (piece.note == DrumMap::kRiserNote) continue;
        const auto st = steps (piece.note);
        if (grid >= 8 && (int) st.size() >= bars * grid * 9 / 10 && bars * grid > 0) return true;
    }
    if (bars >= 2)
    {
        std::vector<int> perBar ((size_t) bars, 0);
        for (auto& n : t.notes) if (n.pitch != DrumMap::kRiserNote) { const int b = n.step / juce::jmax (1, grid); if (b >= 0 && b < bars) ++perBar[(size_t) b]; }
        const int most = *std::max_element (perBar.begin(), perBar.end());
        for (int c : perBar) if (most >= 6 && c * 4 < most) return true;
    }
    return false;
}

// Crítico de melódicos: una nota repetida sin cambiar nunca (pluck/lead/synth), acordes tocados como notas sueltas,
// o dos instrumentos con exactamente el mismo ritmo. Lo que sale pobre se descarta y se rehace con reglas.
// 0 = bien; 1 pocas notas; 2 menos de 3 notas distintas; 3 pad corto; 4 acordes como notas sueltas.
static int melodicPoorReason (const Track& t)
{
    const bool melodic = t.type == Instrument::Lead || t.type == Instrument::Pluck || t.type == Instrument::Synth || t.type == Instrument::Pad;
    if (melodic && t.notes.size() < 4) return 1;   // una o dos notas en total no es una frase
    if (t.notes.size() < 4) return 0;
    std::set<int> pitches;
    for (auto& n : t.notes) pitches.insert (n.pitch);
    // Una melodía de una o dos notas no es una melodía (lead, pluck, synth); un pad que no cambia con los acordes tampoco.
    if ((t.type == Instrument::Lead || t.type == Instrument::Pluck || t.type == Instrument::Synth) && t.notes.size() >= 6 && pitches.size() < 3)
        return 2;
    if (t.type == Instrument::Pad && t.notes.size() >= 4 && pitches.size() < 3)
        return 2;
    // Un pad son notas largas (más de medio compás de media); si la IA lo escribe como notas cortas, no sigue al género.
    if (t.type == Instrument::Pad)
    {
        long total = 0;
        for (auto& n : t.notes) total += n.length;
        if (total / (long) t.notes.size() < kStepsPerBar / 2) return 3;
    }
    if (t.type == Instrument::Chords)
    {
        std::map<int, int> perOnset;
        for (auto& n : t.notes) ++perOnset[n.step];
        int chordsOnsets = 0;
        for (auto& kv : perOnset) chordsOnsets += kv.second >= 3 ? 1 : 0;
        if (chordsOnsets * 2 < (int) perOnset.size()) return 4;
    }
    return 0;
}

juce::String IaRejects::shortText() const
{
    // Nombres cortos; lo "lejos del género" (notas y duración) va junto. Solo las 3 causas más frecuentes.
    std::vector<std::pair<int, juce::String>> items {
        { missing, U ("vacías") }, { few, U ("cortas") }, { oneNote, U ("1-2 notas") }, { padShort, "pad" }, { chordsLoose, "acordes" },
        { sameRhythm, "ritmo" }, { poorDrums, U ("batería") }, { farCount + farLen, U ("género") } };
    std::sort (items.begin(), items.end(), [] (const auto& x, const auto& y) { return x.first > y.first; });
    juce::StringArray p;
    for (size_t k = 0; k < items.size() && k < 3; ++k)
        if (items[k].first > 0) p.add (items[k].second + " " + juce::String (items[k].first));
    return p.joinIntoString (", ");
}

juce::String IaRejects::fullText() const
{
    juce::StringArray p;
    if (missing)     p.add (U ("sin notas ") + juce::String (missing));
    if (few)         p.add (U ("pocas ") + juce::String (few));
    if (oneNote)     p.add (U ("1-2 alturas ") + juce::String (oneNote));
    if (padShort)    p.add (U ("pad corto ") + juce::String (padShort));
    if (chordsLoose) p.add (U ("acordes sueltos ") + juce::String (chordsLoose));
    if (sameRhythm)  p.add (U ("mismo ritmo ") + juce::String (sameRhythm));
    if (poorDrums)   p.add (U ("batería pobre ") + juce::String (poorDrums));
    if (farCount)    p.add (U ("lejos del género (notas) ") + juce::String (farCount));
    if (farLen)      p.add (U ("lejos del género (duración) ") + juce::String (farLen));
    return p.isEmpty() ? U ("sin descartes") : p.joinIntoString (", ");
}

static std::set<int> onsetsOf (const Track& t) { std::set<int> r; for (auto& n : t.notes) r.insert (n.step); return r; }

bool OllamaGenerator::parseVariation (const juce::String& responseBody, const SongSettings& s, const Theory::Progression& prog,
                                      const std::vector<Instrument>& wanted, Variation& out, juce::String& error, IaRejects* rej, bool critics)
{
    IaRejects local;
    auto& R = rej != nullptr ? *rej : local;
    auto json = juce::JSON::parse (responseBody);
    if (json["error"].toString().isNotEmpty()) { error = json["error"].toString(); return false; }

    auto content = juce::JSON::parse (json["message"]["content"].toString());
    if (! content.isObject()) { error = U ("respuesta no válida del modelo"); return false; }

    const int grid = validStepsPerBar (s.stepsPerBar);
    const int total = s.bars * grid;   // la IA escribe en la rejilla elegida
    juce::Random rng;
    out.name = content["nombre"].toString().substring (0, 40);
    out.description = content["descripcion"].toString().substring (0, 160);

    auto pistas = content["pistas"];
    for (auto type : wanted)
    {
        Track t { type, {}, true };
        auto data = pistas[infoFor (type).id];

        if (type == Instrument::Drums)
        {
            if (auto* pieces = data.getDynamicObject())
                for (auto& p : pieces->getProperties())
                {
                    const int note = DrumMap::noteFor (p.name.toString());
                    if (note < 0) continue;
                    auto grid = p.value.toString().removeCharacters ("| \n\t");
                    for (int i = 0; i < juce::jmin (total, grid.length()); ++i)
                    {
                        auto c = grid[i];
                        int vel = c == 'X' ? 110 : c == 'x' ? 90 : (c == 'g' || c == 'G') ? 50 : 0;
                        if (vel > 0) t.notes.push_back ({ i, 1, note, vel });
                    }
                }
        }
        else if (auto* notes = data.getArray())
        {
            for (auto& n : *notes)
                if (n.size() >= 4)
                    t.notes.push_back ({ (int) n[0], (int) n[1], (int) n[2], (int) n[3] });
        }

        if (t.notes.empty()) { ++R.missing; continue; }   // la IA no escribió esta pista
        if (critics && type == Instrument::Drums && drumsLookPoor (t, grid, s.bars)) { ++R.poorDrums; continue; }   // se rehace con reglas
        RuleGenerator::finish (t, s, prog, out.find (Instrument::Drums), rng, grid);
        if (critics && type != Instrument::Drums)
            if (const int why = melodicPoorReason (t))
            {
                (why == 1 ? R.few : why == 2 ? R.oneNote : why == 3 ? R.padShort : R.chordsLoose)++;
                continue;
            }
        // Dos melódicos con casi el mismo ritmo (o tocando las mismas notas): el segundo se rehace con reglas.
        if (critics && type != Instrument::Drums && type != Instrument::Bass && t.notes.size() >= 6)
        {
            const auto mine = onsetsOf (t);
            std::set<int> myPitchClasses;
            for (auto& n : t.notes) myPitchClasses.insert (n.pitch % 12);
            bool same = false;
            for (auto& o : out.tracks)
            {
                if (o.type == Instrument::Drums || o.type == Instrument::Bass || o.notes.size() < 6) continue;
                const auto theirs = onsetsOf (o);
                std::vector<int> both;
                std::set_intersection (mine.begin(), mine.end(), theirs.begin(), theirs.end(), std::back_inserter (both));
                const double jac = (double) both.size() / (double) juce::jmax<size_t> (1, mine.size() + theirs.size() - both.size());
                std::set<int> theirPc;
                for (auto& n : o.notes) theirPc.insert (n.pitch % 12);
                if (jac >= 0.7 || (myPitchClasses == theirPc && jac >= 0.4)) same = true;
            }
            if (same) { ++R.sameRhythm; continue; }
        }
        if (! t.notes.empty()) out.tracks.push_back (std::move (t));
    }
    return ! out.tracks.empty();
}

void OllamaGenerator::post (std::function<void()> fn)
{
    juce::MessageManager::callAsync ([flag = alive, fn = std::move (fn)] { if (flag->load()) fn(); });
}

// Compara lo que escribió la IA con lo que las reglas del género hacen para el mismo instrumento (#35, regla de Pablo 13 dic):
// cuántas notas por compás y cuánto dura cada una. Fuera de 0,4x a 2,5x del género, no sigue al género y se rehace con reglas.
static bool followsGenre (const std::vector<Note>& ai, const std::vector<Note>& ref, int bars, IaRejects* rej = nullptr)
{
    if (ref.empty()) return true;
    if (ai.empty()) return false;
    auto avgLen = [] (const std::vector<Note>& v) { double t = 0; for (auto& n : v) t += n.length; return t / (double) v.size(); };
    const double countRatio = (double) ai.size() / (double) ref.size();
    const double lenRatio = avgLen (ai) / juce::jmax (1.0, avgLen (ref));
    juce::ignoreUnused (bars);
    const bool countOk = countRatio >= 0.4 && countRatio <= 2.5, lenOk = lenRatio >= 0.4 && lenRatio <= 2.5;
    if (rej != nullptr) { if (! countOk) ++rej->farCount; else if (! lenOk) ++rej->farLen; }
    return countOk && lenOk;
}

void OllamaGenerator::run()
{
    juce::Random rng;
    const auto moods = Mood::plan (settings, settings.variations, rng);
    int produced = 0, delivered = 0, aiTracks = 0, ruleTracks = 0;
    IaRejects totalRej;
    int aiFailures = 0;
    const auto startedAt = std::chrono::steady_clock::now();
    juce::String lastError;

    for (int i = 0; i < settings.variations && ! threadShouldExit(); ++i)
    {
        // Descripción (palabras clave), emoción y "Variar estilo", como en el motor de reglas.
        // La parte (intro, drop...) cambia la copia de los ajustes, como en el motor de reglas.
        const auto resolved = Mood::resolve (Arrange::partSettings (settings, settings.part), rng.nextInt64(), moods[i]);
        const SongSettings& s = resolved.settings;
        post ([this, i] { onStatus (U ("IA local: variación ") + juce::String (i + 1) + " de " + juce::String (settings.variations)
                                    + (i == 0 ? U (" (la primera vez tarda más mientras carga el modelo)...") : "..."), false); });

        auto prog = Mood::progression (s, resolved.mood, rng);

        std::vector<Instrument> wanted;
        for (auto& info : allInstruments())
        {
            auto& cfg = s.instruments[(size_t) info.type];
            if (info.type == Instrument::Drums)
            {
                if (drumPiecesFor (s).size() > 0) wanted.push_back (info.type);
            }
            else if (cfg.enabled && ! (cfg.locked && lockedSource && lockedSource->find (info.type)))
                wanted.push_back (info.type);
        }

        Variation v;
        v.bars = s.bars;
        v.swing = RuleGenerator::swingFor (s);
        v.key = s.key.toString();
        v.chords = Theory::toText (prog);

        juce::String error;
        bool ok = false;
        const bool aiDown = aiFailures >= 2 || (std::chrono::steady_clock::now() - startedAt) > std::chrono::minutes (5);
        if (! wanted.empty() && ! aiDown)
        {
            int status = 0;
            auto url = juce::URL (hostUrl + "/api/chat").withPOSTData (buildRequestBody (s, prog, modelName, wanted));
            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                               .withExtraHeaders ("Content-Type: application/json\r\n")
                               .withConnectionTimeoutMs (i == 0 ? 150000 : 75000)   // la 1.ª tarda más (carga el modelo); si no llega, lo cubren las reglas
                               .withStatusCode (&status)
                               .withHttpRequestCmd ("POST");

            if (auto stream = url.createInputStream (options))
                { IaRejects rj; ok = parseVariation (stream->readEntireStreamAsString(), s, prog, wanted, v, error, &rj, rulesOn); totalRej.add (rj); }
            else
                error = "no se pudo conectar con Ollama";

            if (! ok && status == 404) error = "falta el modelo. Abre una terminal y ejecuta: ollama pull " + modelName;
        }

        if (! ok && ! wanted.empty())
        {
            if (aiDown) { if (lastError.isEmpty()) lastError = U ("sin respuesta a tiempo"); }
            else { lastError = error; ++aiFailures; }
            // Nunca faltan variaciones: lo que la IA no entregue (o tras 2 fallos seguidos, todo lo que quede) lo hacen las reglas.
        }
        else if (ok) aiFailures = 0;

        // Lo que la IA no haya escrito (o los bloqueados) se completa con reglas.
        Variation full;
        full.bars = v.bars; full.swing = v.swing; full.key = v.key; full.chords = v.chords;
        full.name = v.name.isNotEmpty() ? v.name : s.style + " IA " + juce::String (i + 1);
        full.part = s.part;
        if (v.name.isEmpty() && s.part != Arrange::Groove) full.name << U (" · ") << Arrange::name (s.part);
        if (resolved.mood.isNotEmpty()) full.name << U (" · ") << resolved.mood;
        full.mood = resolved.mood;
        full.description = (v.description.isNotEmpty() ? v.description + U (" · ") : juce::String()) + v.key + U (" · ") + v.chords;

        const Variation* lockedPtr = lockedSource ? &*lockedSource : nullptr;
        for (auto& info : allInstruments())
        {
            auto& cfg = s.instruments[(size_t) info.type];
            if (! RuleGenerator::isEnabled (s, info.type)) continue;

            if (! rulesOn)
            {
                // Reglas apagadas: solo lo que escribió la IA, tal cual (sin rellenar ni comparar con el género).
                if (info.type != Instrument::Drums && cfg.locked && lockedSource)
                    if (auto* keep = lockedSource->find (info.type)) { full.tracks.push_back (*keep); continue; }
                if (auto* ai = v.find (info.type))
                {
                    Track t = *ai;
                    if (info.type == Instrument::Drums) RuleGenerator::applyLockedPieces (t, s, lockedPtr);
                    full.tracks.push_back (std::move (t));
                    ++aiTracks;
                }
                continue;
            }
            if (info.type == Instrument::Drums)
            {
                // Percusión: lo que escribió la IA + reglas para lo que falte (riser, elementos vacíos) + fijados.
                auto rules = RuleGenerator::generateTrack (info.type, s, prog, nullptr, rng);
                Track t = v.find (Instrument::Drums) ? *v.find (Instrument::Drums) : rules;
                if (v.find (Instrument::Drums))
                {
                    // Cada pieza de la IA se compara con la del género: si no la sigue, se queda la de las reglas.
                    for (auto& pc : DrumMap::all())
                    {
                        std::vector<Note> mine, ref;
                        for (auto& n : t.notes) if (n.pitch == pc.note) mine.push_back (n);
                        for (auto& n : rules.notes) if (n.pitch == pc.note) ref.push_back (n);
                        if (! mine.empty() && ! ref.empty() && ! followsGenre (mine, ref, s.bars, &totalRej))
                            t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [&] (const Note& n) { return n.pitch == pc.note; }), t.notes.end());
                    }
                }
                if (v.find (Instrument::Drums))
                    for (auto& n : rules.notes)
                        if (std::none_of (t.notes.begin(), t.notes.end(), [&] (const Note& o) { return o.pitch == n.pitch; }))
                            t.notes.push_back (n);
                if (v.find (Instrument::Drums)) ++aiTracks; else ++ruleTracks;
                RuleGenerator::fillEmptyPieces (t, s);
                RuleGenerator::applyLockedPieces (t, s, lockedPtr);
                full.tracks.push_back (std::move (t));
                continue;
            }
            if (cfg.locked && lockedSource)
                if (auto* keep = lockedSource->find (info.type)) { full.tracks.push_back (*keep); continue; }
            auto ruleTrack = RuleGenerator::generateTrack (info.type, s, prog, full.find (Instrument::Drums), rng);
            if (auto* ai = v.find (info.type))
                if (followsGenre (ai->notes, ruleTrack.notes, s.bars, &totalRej)) { full.tracks.push_back (*ai); ++aiTracks; continue; }
            ++ruleTracks;
            full.tracks.push_back (std::move (ruleTrack));
        }

        // Red de seguridad: ningún instrumento del género se queda sin generar. Si algo salió vacío
        // (la IA no escribió nada útil o se corrigió hasta quedar sin notas), se rehace con reglas.
        for (auto& t : full.tracks)
        {
            if (! rulesOn || ! t.notes.empty() || (s.instruments[(size_t) t.type].locked && lockedSource)) continue;
            for (int tries = 0; tries < 4 && t.notes.empty(); ++tries)
                t = RuleGenerator::generateTrack (t.type, s, prog, full.find (Instrument::Drums), rng);
        }

        // Forma de la parte (entradas y salidas), también sobre lo que escribió la IA.
        for (auto& t : full.tracks) Arrange::shapeTrack (t, s, s.part, full.bars);

        // Las pistas fijadas mandan: lo demás no choca con ellas.
        if (lockedSource)
        {
            const auto fixed = RuleGenerator::lockedMelodic (s, full);
            if (! fixed.empty())
                for (auto& t : full.tracks)
                    if (t.type != Instrument::Drums && ! s.instruments[(size_t) t.type].locked)
                        RuleGenerator::avoidClashes (t, fixed, prog, s);
        }

        if (! rulesOn && full.tracks.empty()) continue;   // sin reglas no se inventa nada: variación vacía, no se ofrece
        if (ok) ++produced;
        ++delivered;
        post ([this, full, i] { onVariation (full, i); });
    }

    juce::String summary;
    if (! rulesOn)
        summary = delivered == 0
            ? U ("La IA local no entregó nada (") + (lastError.isEmpty() ? U ("sin pistas útiles") : lastError) + U (") y el motor de reglas está apagado: no hay variaciones. Enciende «Reglas» para que complete.")
            : U ("Listo: ") + juce::String (delivered) + U (" variaciones solo con la IA local (reglas apagadas: no se rellenó ni se descartó nada; IA ") + juce::String (aiTracks) + U (" pistas).");
    else if (produced > 0 || (delivered > 0 && totalRej.total() > 0 && lastError.isEmpty()))
    {
        summary = "Listo: " + juce::String (delivered) + U (" variaciones. IA ") + juce::String (aiTracks) + "/" + juce::String (aiTracks + ruleTracks)
                  + U (" pistas") + (totalRej.total() > 0 ? U (" · descartes: ") + totalRej.shortText() : juce::String());
        // Registro con el detalle, para afinar los filtros con datos reales.
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("RhythmAI");
        dir.createDirectory();
        dir.getChildFile ("ia-descartes.log").appendText (juce::Time::getCurrentTime().toString (true, true) + "  " + settings.style + "  IA " + juce::String (aiTracks)
                                                          + "/" + juce::String (aiTracks + ruleTracks) + "  " + totalRej.fullText() + "\n");
    }
    else
        summary = U ("Ollama no respondió a tiempo (") + lastError + U ("). Las ") + juce::String (delivered) + U (" variaciones son del motor de reglas del género.");
    post ([this, summary] { onStatus (summary, true); });
}
