// Pruebas de consola: generan variaciones con todos los instrumentos y estilos,
// comprueban que las notas son válidas y prueban el parser de respuestas de Ollama.
#include <juce_core/juce_core.h>
#include "Golden.h"
#include <set>
#include <map>
#include <juce_events/juce_events.h>
#include "../Source/Generator.h"
#include "../Source/OllamaGenerator.h"
#include "../Source/Tweaks.h"
#include "../Source/Rhythm.h"
#include "../Source/Melody.h"
#include "../Source/McpFormat.h"
#include "../Source/SamplePlayer.h"
#include "../Source/McpServer.h"
#include "../Source/FlpReader.h"
#include "../Source/Mood.h"
#include "../Source/Description.h"
#include "../Source/Arrange.h"
#include "../Source/AudioToMidi.h"
#include "../Source/Style.h"
#include "../Source/Engine.h"
#include "../Source/Compose.h"
#include "../Source/FlSend.h"

static int failures = 0;
static int pick (std::initializer_list<int> v, int i) { return *(v.begin() + i); }
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "FALLO: " << msg << std::endl; } } while (0)

static void checkVariation (const Variation& v, const SongSettings& user, const juce::String& ctx)
{
    SongSettings s = user;
    Style::applyLevels (s);          // la octava propia del género (Fase 2, #34) cambia el rango

    CHECK (! v.tracks.empty(), ctx << " sin pistas");
    for (auto& t : v.tracks)
    {
        const auto range = s.rangeFor (t.type);
        const int layer = (t.type == Instrument::Pad && RhythmOptions::effectiveExtra (s, Instrument::Pad, -1, 2) >= 2) ? 12 : 0;   // capa de octava
        const int pedal = (t.type == Instrument::Pad && RhythmOptions::effectiveExtra (s, Instrument::Pad, -1, 1) == 2) ? 12 : 0;   // nota pedal
        const int lo = range.first - layer - pedal, hi = range.second + layer;
        CHECK (! t.notes.empty() || t.type == Instrument::Synth, ctx << U (" pista vacía ") << infoFor (t.type).id);
        for (auto& n : t.notes)
        {
            CHECK (n.step >= 0 && n.step < v.totalSteps(), ctx << " paso fuera " << n.step);
            CHECK (n.step + n.length <= v.totalSteps(), ctx << " nota demasiado larga");
            CHECK (n.velocity >= 1 && n.velocity <= 127, ctx << " velocity " << n.velocity);
            if (t.type != Instrument::Drums)
            {
                CHECK (s.key.contains (n.pitch) || (t.type == Instrument::Synth && s.synthIsPito()), ctx << " " << infoFor (t.type).id << " fuera de escala " << n.pitch);
                CHECK (n.pitch >= lo && n.pitch <= hi, ctx << " " << infoFor (t.type).id << " fuera de rango " << n.pitch);
            }
        }
    }
}

// Audio sintético: kick (barrido de 150 a 50 Hz) en cada tiempo y hat (ruido corto) a contratiempo.
static std::vector<float> syntheticDrums (double bpm, int bars, double sr, double offset)
{
    std::vector<float> y ((size_t) ((offset + bars * 4 * 60.0 / bpm + 1.0) * sr), 0.0f);
    juce::Random r (7);
    const double beat = 60.0 / bpm;
    for (int b = 0; b < bars * 4; ++b)
    {
        const size_t k0 = (size_t) ((offset + b * beat) * sr);
        double ph = 0;
        for (size_t i = 0; i < (size_t) (0.25 * sr) && k0 + i < y.size(); ++i)
        {
            const double t = (double) i / sr, f = 50.0 + 100.0 * std::exp (-t * 30.0);
            ph += 2.0 * juce::MathConstants<double>::pi * f / sr;
            y[k0 + i] += (float) (0.8 * std::sin (ph) * std::exp (-t * 8.0));
        }
        const size_t h0 = (size_t) ((offset + (b + 0.5) * beat) * sr);
        for (size_t i = 0; i < (size_t) (0.04 * sr) && h0 + i < y.size(); ++i)
        {
            // ruido agudo (diferencia de muestras = paso alto)
            const float n = r.nextFloat() * 2.0f - 1.0f;
            y[h0 + i] += 0.3f * n * (float) std::exp (-(double) i / sr * 80.0);
        }
    }
    return y;
}

static std::vector<float> syntheticMelody (const std::vector<std::pair<double, int>>& notes, double noteLen, double sr)
{
    std::vector<float> y ((size_t) ((notes.back().first + noteLen + 1.0) * sr), 0.0f);
    for (auto& [start, pitch] : notes)
    {
        const double f = 440.0 * std::pow (2.0, (pitch - 69) / 12.0);
        const size_t k0 = (size_t) (start * sr);
        for (size_t i = 0; i < (size_t) (noteLen * sr); ++i)
        {
            const double t = (double) i / sr;
            const double env = std::min (1.0, t * 200.0) * std::min (1.0, (noteLen - t) * 50.0);
            double v = 0;
            for (int h = 1; h <= 4; ++h) v += std::sin (2.0 * juce::MathConstants<double>::pi * f * h * t) / h;
            y[k0 + i] += (float) (0.3 * env * v);
        }
    }
    return y;
}

static int audioToMidiCli (int argc, char** argv)
{
    // RhythmAITests --audio <archivo> <melodia|bateria> <carpeta de salida> [libonnxruntime] [bpm preferido]
    if (argc < 5) { std::cout << "uso: --audio archivo melodia|bateria carpeta [libonnxruntime] [bpm]" << std::endl; return 2; }
    if (argc > 5) AudioToMidi::setRuntimeLibraryOverride (juce::File (juce::String (argv[5])));
    const bool drums = juce::String (argv[3]) == "bateria";
    AudioToMidi::Conversion c;
    juce::String error;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    if (! AudioToMidi::convert (juce::File (juce::String (argv[2])), drums, argc > 6 ? juce::String (argv[6]).getDoubleValue() : 0.0, c, error))
    {
        std::cout << "error: " << error << std::endl;
        return 1;
    }
    if (juce::SystemStats::getEnvironmentVariable ("RHYTHMAI_DEBUG", {}).isNotEmpty())
    {
        std::vector<float> mono; double rate = 0; juce::String e;
        AudioToMidi::loadMono (juce::File (juce::String (argv[2])), mono, rate, e);
        for (auto& o : AudioToMidi::detectOnsets (mono, rate))
            std::cout << o.time << " s=" << o.strength << " low=" << o.low << " mid=" << o.mid << " high=" << o.high << " rise=" << o.lowRise << " early=" << o.earlyRise << std::endl;
    }
    std::cout << "segundos " << c.seconds << " bpm " << c.grid.bpm << " primer tiempo " << c.grid.firstBeat << " confianza " << c.grid.confidence
              << " tardó " << (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0 << " s" << std::endl;
    const auto beats = AudioToMidi::toBeats (c);
    const juce::File out { juce::String (argv[4]) };
    out.createDirectory();
    if (drums)
    {
        int counts[3] = {};
        for (auto& h : c.hits) ++counts[(int) h.piece];
        std::cout << "kick " << counts[0] << " snare " << counts[1] << " hat " << counts[2] << std::endl;
        AudioToMidi::writeMidi (beats, c.grid.bpm, out.getChildFile ("kit.mid"), "Kit");
        // Rejilla por compás (X kick, s snare, h hat)
        std::map<int, juce::String> rows;
        for (auto& b : beats)
        {
            const int bar = (int) (b.start / 4.0), st = (int) std::round (std::fmod (b.start, 4.0) * 4.0);
            auto& r = rows[bar];
            if (r.isEmpty()) r = juce::String::repeatedString (".", 16);
            if (st < 0 || st > 15) continue;
            const juce::juce_wchar ch = b.pitch == 36 ? 'X' : (b.pitch == 38 ? 's' : 'h');
            if (r[st] == '.' || ch == 'X') r = r.replaceSection (st, 1, juce::String::charToString (ch));
        }
        juce::String grid;
        for (auto& [bar, r] : rows) grid << juce::String (bar + 1).paddedLeft (' ', 3) << " " << r << "\n";
        out.getChildFile ("rejilla.txt").replaceWithText (grid);
    }
    else
    {
        std::cout << "notas " << c.notes.size() << std::endl;
        AudioToMidi::writeMidi (beats, c.grid.bpm, out.getChildFile ("melodia.mid"), "Melodia");
        juce::String txt;
        for (auto& n : c.notes) txt << juce::String (n.start, 4) << " " << juce::String (n.end, 4) << " " << n.pitch << " " << juce::String (n.amplitude, 4) << "\n";
        out.getChildFile ("notas.txt").replaceWithText (txt);
    }
    return 0;
}

// A9: escribe N casos aleatorios de compose (con su resultado de C++) para que tools/qa/compose_ref.py los recalcule.
static int composeDump (const juce::String& path, int count, juce::int64 seed)
{
    juce::Random r (seed);
    auto randomClip = [&r] (int ppq)
    {
        Engine::Clip c; c.track = "bajo"; c.ppq = ppq; c.bars = 1 + r.nextInt (4);
        const int n = r.nextInt (12);
        for (int i = 0; i < n; ++i)
        {
            Engine::ClipNote m;
            m.tick = r.nextInt (c.bars * ppq * 4);
            m.length = 1 + r.nextInt (ppq * 2);
            m.pitch = 24 + r.nextInt (60);
            m.velocity = 1 + r.nextInt (127);
            c.notes.push_back (m);
        }
        return c;
    };
    auto toVar = [] (const Engine::Clip& c)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("ppq", c.ppq); o->setProperty ("bars", c.bars);
        juce::Array<juce::var> notes;
        for (auto& n : c.notes) notes.add (juce::Array<juce::var> { n.tick, n.length, n.pitch, n.velocity });
        o->setProperty ("notes", notes);
        return juce::var (o);
    };
    juce::Array<juce::var> cases;
    const char* modes[] = { "replace", "after", "before", "at" };
    for (int i = 0; i < count; ++i)
    {
        const auto cur = randomClip (96), inc = randomClip (r.nextInt (6) == 0 ? 480 : 96);
        Compose::SendOp op;
        const int m = r.nextInt (4);
        op.mode = (Compose::Mode) m;
        op.bar = 1 + r.nextInt (6);
        op.toPhrase = r.nextBool();
        op.phraseBars = 2 + r.nextInt (3) * 2;
        op.replaceSpan = r.nextBool();
        const auto res = Compose::compose (cur, inc, op);
        auto* o = new juce::DynamicObject();
        o->setProperty ("current", toVar (cur)); o->setProperty ("incoming", toVar (inc));
        auto* po = new juce::DynamicObject();
        po->setProperty ("mode", modes[m]); po->setProperty ("bar", op.bar); po->setProperty ("toPhrase", op.toPhrase);
        po->setProperty ("phrase", op.phraseBars); po->setProperty ("replaceSpan", op.replaceSpan);
        o->setProperty ("op", juce::var (po));
        o->setProperty ("result", toVar (res));
        cases.add (juce::var (o));
    }
    return juce::File (path).replaceWithText (juce::JSON::toString (juce::var (cases), true)) ? 0 : 1;
}

// #34: cuántos ajustes (pista + nombre) valen lo mismo en todos los géneros (menos Libre). Se imprime para llevar la cuenta.
static int sameEverywhereCount (int* total = nullptr)
{
    std::map<juce::String, std::set<juce::String>> values;
    for (auto& g : Style::genres())
    {
        if (g.profile.name == "Libre") continue;
        for (auto& r : Engine::styleTable (g.profile.name)) values[r.track + "|" + r.setting].insert (r.value);
    }
    int same = 0;
    for (auto& kv : values) if (kv.second.size() == 1) ++same;
    if (total != nullptr) *total = (int) values.size();
    return same;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 1 && juce::String (argv[1]) == "--igual") { int t = 0; const int n = sameEverywhereCount (&t); std::cout << "iguales en todos los generos: " << n << " de " << t << std::endl; if (argc > 2) { std::map<juce::String, std::set<juce::String>> v; for (auto& g : Style::genres()) { if (g.profile.name == "Libre") continue; for (auto& r : Engine::styleTable (g.profile.name)) v[r.track + "|" + r.setting].insert (r.value); } for (auto& kv : v) if (kv.second.size() == 1) std::cout << kv.first << " = " << *kv.second.begin() << std::endl; } return 0; }
    if (argc > 1 && juce::String (argv[1]) == "--audio") return audioToMidiCli (argc, argv);
    if (argc > 4 && juce::String (argv[1]) == "--compose-dump") return composeDump (argv[2], juce::String (argv[3]).getIntValue(), juce::String (argv[4]).getLargeIntValue());
    if (argc > 2 && juce::String (argv[1]) == "--tabla")
    {
        // Tabla de valores de un género (y emoción) con su origen, en CSV: RhythmAITests --tabla "Gabber 90s" [Oscuro]
        const juce::String style (argv[2]), mood (argc > 3 ? argv[3] : "");
        std::cout << Engine::toCsv (Engine::styleTable (style, mood), { genreFor (style).family, genreFor (style).name, mood, "Groove", 0, 0 }).toStdString();
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "--golden")
        return goldenCli (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[2])),
                          argc > 3 && juce::String (argv[3]) == "actualizar");
    if (argc > 3 && juce::String (argv[1]) == "--alinear")
    {
        std::vector<float> a, b; double ra = 0, rb = 0; juce::String e;
        AudioToMidi::loadMono (juce::File (juce::String (argv[2])), a, ra, e);
        AudioToMidi::loadMono (juce::File (juce::String (argv[3])), b, rb, e);
        double q = 0;
        const double off = AudioToMidi::alignOffset (AudioToMidi::fingerprint (a, ra), AudioToMidi::fingerprint (b, rb), q);
        std::cout << "desplazamiento " << off << " s, calidad " << q << std::endl;
        return 0;
    }
    juce::Random rng (42);
    auto outDir = juce::File (argc > 1 ? argv[1] : "/tmp/rhythmai-test");
    outDir.createDirectory();

    // 0. Archivos de estilo (#22): se leen todos, 22 géneros y 20 emociones, y lo que nombran existe.
    {
        CHECK (Style::loadErrors().isEmpty(), "estilos con errores: " << Style::loadErrors().joinIntoString ("; "));
        CHECK (Style::genres().size() == 22, "estilos: " << (int) Style::genres().size() << " géneros");
        CHECK (Mood::all().size() == 20, "emociones: " << (int) Mood::all().size());
        juce::StringArray tracks { "kit", "melodicas", "*" };
        for (auto& p : DrumMap::all()) tracks.add (p.id);
        for (auto& info : allInstruments()) tracks.add (info.id);
        for (auto& g : Style::genres())
        {
            const auto ctx = "estilo " + g.file + ": ";
            CHECK (g.profile.name.isNotEmpty() && g.profile.bpm >= 50 && g.profile.bpm <= 300, ctx << "nombre o tempo");
            CHECK (&Style::find (g.profile.name) == &g, ctx << "no se encuentra por su nombre");
            for (auto& l : g.drums.lanes)
            {
                CHECK (DrumMap::noteFor (l.piece) >= 0, ctx << "pieza " << l.piece);
                // El cymbal y el riser tienen su propio código: una línea suya en la plantilla no sonaría (#24).
                CHECK (DrumMap::noteFor (l.piece) != DrumMap::noteFor ("cymbal") && DrumMap::noteFor (l.piece) != DrumMap::kRiserNote,
                       ctx << "línea de batería que no suena: " << l.piece);
            }
            for (auto& m : g.moods) CHECK (Mood::find (m) != nullptr, ctx << "emoción " << m);
            for (auto* rs : { &g.rhythm, &g.extras })
                for (auto& r : *rs) CHECK (tracks.contains (r.track), ctx << "pista " << r.track);
            for (auto& u : juce::StringArray::fromTokens (g.profile.uses, " ", {})) CHECK (tracks.contains (u), ctx << "pista usada " << u);
        }
    }

    // 0b. Motor como librería (#21) y traza/semilla (#23).
    {
        SongSettings s;
        s.style = "Gabber 90s";
        s.mood = Mood::randomName();
        applyGenreTracks (s);
        auto notesOf = [] (const std::vector<Variation>& vs)
        {
            juce::String t;
            for (auto& v : vs) for (auto& tr : v.tracks) for (auto& n : tr.notes) t << n.step << ":" << n.pitch << ":" << n.velocity << " ";
            return t;
        };
        const auto a = Engine::generate (s, 8, 48213), b = Engine::generate (s, 8, 48213), c = Engine::generate (s, 8, 48214);
        CHECK (a.size() == 8, "motor: 8 variaciones");
        CHECK (notesOf (a) == notesOf (b), "motor: misma semilla, mismas notas");
        CHECK (notesOf (a) != notesOf (c), "motor: otra semilla, otras notas");
        // 2.0.60: cada tanda trae 4 caracteres distintos (Recta, Llena, Sobria, Síncopas), nombres distintos y acordes
        // sin repetir dentro de la tanda; con la memoria, la tanda siguiente evita los acordes de la anterior si puede.
        {
            SongSettings hs;
            hs.style = "Hardstyle";
            hs.bpm = genreFor (hs.style).bpm;
            applyGenreTracks (hs);
            const auto t1 = Engine::generate (hs, 4, 777);
            juce::StringArray names, chordsSeen, prev;
            std::set<int> chars;
            for (auto& v : t1) { names.addIfNotAlreadyThere (v.name); chordsSeen.addIfNotAlreadyThere (v.chords); chars.insert (v.character); prev.add (v.chords); }
            CHECK (names.size() == 4, U ("tanda: 4 nombres distintos"));
            CHECK (chordsSeen.size() == 4, U ("tanda: 4 progresiones distintas"));
            CHECK (chars == std::set<int> ({ 0, 1, 2, 3 }), U ("tanda: Recta, Llena, Síncopas y Sobria"));
            // 2.0.64: siempre en el mismo orden (Recta, Llena, Sobria, Síncopas), con cualquier semilla.
            for (juce::int64 sd : { 1, 777, 4242, 99999 })
            {
                const auto t = Engine::generate (hs, 4, sd);
                CHECK (t[0].character == 0 && t[1].character == 1 && t[2].character == 3 && t[3].character == 2,
                       U ("tanda: orden fijo Recta, Llena, Sobria, Síncopas (semilla ") << (int) sd << ")");
            }
            CHECK (Style::known ("house") && Style::known ("hardstyle") && ! Style::known ("") && ! Style::known ("zzz"),
                   U ("género escrito a mano: se reconoce (house, hardstyle) y no inventa uno con texto vacío o raro"));
            const auto t2 = Engine::generate (hs, 4, 778, nullptr, &prev);
            int repeated = 0;
            for (auto& v : t2) repeated += prev.contains (v.chords) ? 1 : 0;
            CHECK (repeated <= 1, U ("tanda siguiente: como mucho 1 progresión repetida de la anterior (") << repeated << ")");
            // 2.0.61: memoria de 3 tandas; la tercera tampoco repite las de la primera.
            for (auto& v : t2) prev.addIfNotAlreadyThere (v.chords);
            int rep3 = 0;
            for (auto& v : Engine::generate (hs, 4, 779, nullptr, &prev)) rep3 += prev.contains (v.chords) ? 1 : 0;
            CHECK (rep3 <= 1, U ("tercera tanda: como mucho 1 progresión repetida de las dos anteriores (") << rep3 << ")");
            // El lead de cada carácter (Llena incluida) no sale más pobre que el de los demás, ni con muy pocas notas.
            {
                std::map<int, std::pair<int, int>> leadBy;   // carácter -> (notas, variaciones)
                int poor = 0, checked = 0;
                for (auto& st : { "Hardstyle", "Techno", "Gabber 90s", "House", "Hard techno" })
                    for (int sd = 1; sd <= 25; ++sd)
                    {
                        SongSettings x;
                        x.style = st;
                        x.bpm = genreFor (x.style).bpm;
                        x.bars = 4;
                        applyGenreTracks (x);
                        x.instruments[(size_t) Instrument::Lead].enabled = true;
                        for (auto& v : Engine::generate (x, 4, sd * 7919))
                            if (auto* l = v.find (Instrument::Lead))
                            {
                                leadBy[v.character].first += (int) l->notes.size();
                                ++leadBy[v.character].second;
                                ++checked;
                                int first = 1 << 30;
                                for (auto& n : l->notes) first = juce::jmin (first, n.step);
                                if ((int) l->notes.size() < x.bars * 2 || first >= kStepsPerBar)
                                {
                                    ++poor;
                                    std::cout << "    lead pobre: " << st << " semilla " << sd * 7919 << " " << v.name << " notas " << l->notes.size() << " primera " << first << std::endl;
                                }
                            }
                    }
                juce::String line;
                for (auto& kv : leadBy) line << kv.first << ":" << juce::String ((double) kv.second.first / juce::jmax (1, kv.second.second), 1) << " ";
                std::cout << "  notas del lead por caracter: " << line << " pobres: " << poor << " de " << checked << std::endl;
                const double recta = (double) leadBy[0].first / juce::jmax (1, leadBy[0].second);
                for (auto& kv : leadBy)   // la Sobria es menos densa a propósito, pero no la mitad
                    CHECK ((double) kv.second.first / juce::jmax (1, kv.second.second) >= (kv.first == 3 ? 0.6 : 0.8) * recta,
                           U ("el lead del carácter ") << kv.first << U (" no sale más pobre que el de la Recta"));
                CHECK (poor == 0, U ("ningún lead con muy pocas notas o que empiece pasado el primer compás: ") << poor);
            }
            // 2.0.63: con bombo a negras, el último compás de cada frase nunca es igual al anterior (siempre hay remate).
            {
                int same = 0, checked = 0;
                for (auto& st : { "Techno", "Hardstyle", "House", "Gabber 90s" })
                    for (int sd = 1; sd <= 30; ++sd)
                    {
                        SongSettings x;
                        x.style = st;
                        x.bpm = genreFor (x.style).bpm;
                        x.bars = 4;
                        applyGenreTracks (x);
                        for (auto& v : Engine::generate (x, 4, sd * 104729))
                            if (auto* d = v.find (Instrument::Drums))
                            {
                                std::set<int> b3, b4;
                                for (auto& n : d->notes)
                                    if (n.pitch == 36) { if (n.step / kStepsPerBar == 2) b3.insert (n.step % kStepsPerBar); if (n.step / kStepsPerBar == 3) b4.insert (n.step % kStepsPerBar); }
                                if (b3.size() == 4 && b3 == b4) { ++same; if (same <= 3) std::cout << "    sin remate: " << st << " " << sd * 104729 << " " << v.name << std::endl; }
                                ++checked;
                            }
                    }
                CHECK (same == 0, U ("el bombo a negras siempre remata la frase: ") << same << " de " << checked);
            }
            // Rehacer una pista con su carácter da lo mismo que al generarla.
            auto copy = t1[1];
            RuleGenerator::regenerateTrack (copy, hs, Instrument::Lead, -1);
            CHECK (copy.find (Instrument::Lead)->notes.size() == t1[1].find (Instrument::Lead)->notes.size(), U ("rehacer el lead con su carácter, igual"));
        }
        juce::Random seeds (7);
        for (int i = 0; i < 200; ++i) { const auto x = Engine::newSeed (seeds); CHECK (x >= 1 && x <= Engine::kMaxSeed, "semilla fuera de rango " << x); }

        // Misma semilla + otra emoción = otra idea de color (cambian las notas, no la tonalidad elegida).
        auto dark = s; dark.mood = "Oscuro";
        auto happy = s; happy.mood = "Festivo";
        CHECK (notesOf (Engine::generate (dark, 2, 5)) != notesOf (Engine::generate (happy, 2, 5)), "misma semilla, emociones distintas: iguales");

        // Traza: orígenes válidos y los casos conocidos.
        const juce::StringArray origins { "estilo", "emocion", "parte", "usuario", "descripcion", "azar", "fabrica" };
        auto user = s;
        user.mood = "Agresivo";
        user.instruments[(size_t) Instrument::Lead].enabled = true;
        user.instruments[(size_t) Instrument::Lead].optionB = 2;      // Rítmico, a mano
        const auto v = Engine::generate (user, 1, 99).front();
        const auto rows = Engine::explain (user, v);
        CHECK (rows.size() > 50, "explain: pocas filas " << (int) rows.size());
        auto find = [&rows] (const juce::String& track, const juce::String& setting) -> const Engine::TraceRow*
        {
            for (auto& r : rows) if (r.track == track && r.setting == setting) return &r;
            return nullptr;
        };
        for (auto& r : rows) CHECK (origins.contains (r.origin), "explain: origen raro " << r.origin);
        auto* leadStyle = find ("Lead", "Estilo");
        CHECK (leadStyle != nullptr && leadStyle->origin == "usuario" && leadStyle->value == U ("Rítmico"), "explain: lo elegido a mano no sale como usuario");
        auto* kickAccent = find ("Kick", "Acentos");
        CHECK (kickAccent != nullptr && kickAccent->origin == "estilo" && kickAccent->detail == "gabber-90s.json", "explain: acento del kick no viene del estilo");
        auto* kickDyn = find ("Kick", U ("Dinámica"));
        CHECK (kickDyn != nullptr && kickDyn->origin == "emocion", "explain: la dinámica de Agresivo no sale como emoción");
        auto* fill = find ("Kick", U ("Más/Redoble antes del cambio"));
        CHECK (fill != nullptr && fill->origin == "parte", "explain: Groove quita el redoble y no sale como parte");
        auto* seedRow = find ("General", "Semilla");
        CHECK (seedRow != nullptr && seedRow->value == juce::String (v.seed), "explain: semilla");
        CHECK (Engine::explain (user, Variation()).empty(), "explain: variación sin semilla debería dar vacío");
        auto randomMood = user; randomMood.mood = Mood::randomName();
        const auto vr = Engine::generate (randomMood, 1, 3).front();
        const juce::String moodRow = [&] { for (auto& r : Engine::explain (randomMood, vr)) if (r.setting == U ("Emoción")) return r.origin; return juce::String(); }();
        CHECK (moodRow == "azar", "explain: emoción Al azar no sale como azar");

        // Tabla de estilo para todos los géneros y CSV.
        for (auto& g : Style::genres())
        {
            const auto t = Engine::styleTable (g.profile.name);
            CHECK (t.size() > 20, "styleTable vacía en " << g.profile.name);
            const auto csv = Engine::toCsv (t, { g.profile.family, g.profile.name, {}, "Groove", 0, 0 });
            CHECK (csv.startsWith (juce::String::fromUTF8 ("\xef\xbb\xbf") + "familia,genero"), "CSV sin cabecera");
            CHECK (juce::StringArray::fromLines (csv.trim()).size() == (int) t.size() + 1, "CSV: filas");
        }

        // #24: lo que manda es lo que sale en la traza (sin valores pisados).
        auto rowOf = [] (const std::vector<Engine::TraceRow>& t, const juce::String& track, const juce::String& setting)
        {
            for (auto& r : t) if (r.track == track && r.setting == setting) return r.value;
            return juce::String();
        };
        const auto gabber = Engine::styleTable ("Gabber 90s"), techno = Engine::styleTable ("Techno");
        CHECK (rowOf (gabber, "Synth", "Rol") == "Hoover", "traza: el rol del synth de Gabber no es el Hoover que suena");
        CHECK (rowOf (gabber, "Synth", U ("Más/Rol extra")).isEmpty(), "traza: Rol extra repetido");
        CHECK (rowOf (techno, "Bajo", U ("Relación con el kick")) == U ("Evita el kick"), "traza: relación con el kick del techno");
        CHECK (rowOf (techno, "Bajo", "Seguir kick").isEmpty(), "traza: Seguir kick y Evitar el kick a la vez");

        // Lista de patrones por género (#29): Gabber 90s comparado con Hardstyle.
        {
            Engine::PatternQuery q;
            q.styleA = "Gabber 90s"; q.styleB = "Hardstyle";
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto rows = Engine::patternTable (q);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            auto find = [&rows] (const juce::String& track, const juce::String& setting) -> const Engine::PatternRow*
            {
                for (auto& r : rows) if (r.track == track && r.setting == setting) return &r;
                return nullptr;
            };
            const auto* fill = find ("Kick", U ("Más/Redoble antes del cambio"));
            CHECK (fill != nullptr && fill->level == 2 && fill->warning.contains ("pisado por la parte"), "patrones: Groove pisa el redoble del hardcore");
            const auto* role = find ("Synth", "Rol");
            CHECK (role != nullptr && role->a.value == "Hoover" && role->level >= 1, "patrones: rol del synth");
            int same = 0, warnings = 0;
            for (auto& r : rows) { same += r.level == 0; warnings += r.level == 2; }
            CHECK (rows.size() > 40 && same > 0 && warnings > 0, "patrones: filas " << (int) rows.size() << ", iguales " << same << ", avisos " << warnings);
            CHECK (Engine::patternText (rows, q).contains ("Gabber 90s") && Engine::originLetter ("emocion") == "E", "patrones: texto para Claude");
            CHECK (ms < 2000, "patrones: tarda " << (int) ms << " ms");
            // Drop: el redoble ya no lo pisa la parte; con Variar Mucho aparece algo al azar.
            q.part = Arrange::Drop;
            q.vary = 2;
            const auto drop = Engine::patternTable (q);
            int random = 0;
            for (auto& r : drop) random += r.a.origin == "azar";
            CHECK (random > 0, "patrones: Variar estilo Mucho no sale como azar");
        }

        // Clips a 96 ticks por negra: una nota en el paso 24 (un tiempo) cae en el tick 96.
        Variation one;
        one.bars = 1;
        one.seed = 5;
        one.tracks.push_back ({ Instrument::Bass, { { 24, 12, 45, 100 } }, false });
        const auto clips = Engine::toClips (one);
        CHECK (clips.size() == 1 && clips[0].notes.size() == 1 && clips[0].notes[0].tick == 96 && clips[0].notes[0].length == 48, "toClips: ticks");
        CHECK (clips.size() == 1 && clips[0].hash != 0 && clips[0].hash == Engine::toClips (one).front().hash, "toClips: huella estable");
    }

    // 1. Progresiones.
    CHECK (Theory::parse ("Am F C G", 2).size() == 4, "parse Am F C G");
    CHECK (Theory::parse ("Lam Fa Do Sol", 2).size() == 4, U ("parse en español"));
    CHECK (Theory::parse ("Cmaj7 Dm7 G7", 4).size() == 3, U ("parse séptimas"));
    CHECK (Theory::parse ("hola", 2).empty(), U ("parse inválido"));
    auto p = Theory::parse ("Am F C G", 2);
    CHECK (p[1].root == 5 && p[1].start == 8 && p[1].length == 8, "tiempos de acordes");

    // 2. Todos los estilos, escalas y opciones con todos los instrumentos.
    int count = 0;
    for (auto& style : availableStyles())
        for (int scale = 0; scale < (int) Theory::scales().size(); ++scale)
            for (int opt = 0; opt < 3; ++opt)
            {
                SongSettings s;
                s.style = style;
                s.key.scale = scale;
                s.key.root = rng.nextInt (12);
                s.bars = pick ({ 1, 2, 4, 8 }, rng.nextInt (4));
                for (auto& pc : s.pieces) { pc.enabled = rng.nextFloat() < 0.7f; pc.density = rng.nextFloat(); pc.pattern = rng.nextInt (3); }
                s.pieces[0].enabled = true;
                for (auto& c : s.instruments)
                {
                    c.enabled = true;
                    c.optionA = opt % 2 + (opt == 2 ? 1 : 0);
                    c.optionB = opt;
                    c.toggle = opt != 1;
                    c.density = rng.nextFloat();
                    c.octave = rng.nextInt (3) - 1;
                }
                // Recorta opciones al número que admite cada instrumento.
                for (auto& info : allInstruments())
                {
                    auto& c = s.instruments[(size_t) info.type];
                    c.optionA = juce::jmin (c.optionA, info.optionA.size() - 1);
                    c.optionB = juce::jmin (c.optionB, info.optionB.size() - 1);
                }
                auto v = RuleGenerator::generateVariation (s, count, rng, nullptr);
                checkVariation (v, s, style + "/" + Theory::scales()[(size_t) scale].name + "/" + juce::String (opt));

                // Ajustes en vivo: siguen en escala y rango; menos/más notas; "Original" no cambia nada.
                for (int shift = -2; shift <= 2; ++shift)
                {
                    Variation tv = v;
                    tv.liveDensity.fill (shift);
                    tv.liveSwing = (shift + 2) % 7 - 1;
                    auto applied = LiveTweaks::apply (tv);
                    checkVariation (applied, s, style + U (" densidad ") + juce::String (shift));
                    for (auto& t : v.tracks)
                    {
                        const auto before = t.notes.size();
                        const auto after = applied.find (t.type)->notes.size();
                        if (shift == 0) CHECK (after == before, "densidad 0 cambia notas");
                        if (shift < 0) CHECK (after <= before && (before == 0 || after >= 1), U ("densidad baja ") << infoFor (t.type).id);
                        if (shift > 0) CHECK (after >= before, U ("densidad alta ") << infoFor (t.type).id);
                    }
                    if (tv.liveSwing >= 0) CHECK (applied.swing == LiveTweaks::swingValues()[(size_t) tv.liveSwing], "swing en vivo");
                    CHECK (Variation::fromVar (tv.toVar()).liveDensity == tv.liveDensity, "guardar densidad en vivo");
                }
                ++count;
            }
    std::cout << "Variaciones por reglas comprobadas: " << count << std::endl;

    // 3. Exporta un ejemplo completo a .mid (uno por instrumento y batería por piezas).
    {
        SongSettings s;
        s.style = "Boom Bap";
        for (auto& c : s.instruments) c.enabled = true;
        for (auto id : { "clap", "open_hat", "cymbal", "riser" }) s.pieces[(size_t) DrumMap::indexForNote (DrumMap::noteFor (id))].enabled = true;
        {
            // En loops de 2 compases el riser sale de un compás (ninguna pieza elegida se queda sin generar, 13 dic).
            s.bars = 2;
            auto shortLoop = RuleGenerator::generateVariation (s, 0, rng, nullptr);
            bool riser = false;
            if (auto* d = shortLoop.find (Instrument::Drums)) for (auto& n : d->notes) riser |= n.pitch == DrumMap::kRiserNote;
            CHECK (riser, "riser en loop corto");
            // Con la duración elegida en Más sí sale (1 compás al final).
            const int ri = DrumMap::indexForNote (DrumMap::kRiserNote);
            s.pieces[(size_t) ri].extra[0] = 2;
            auto forced = RuleGenerator::generateVariation (s, 0, rng, nullptr);
            bool riserBar = false;
            if (auto* d = forced.find (Instrument::Drums))
                for (auto& n : d->notes) riserBar |= n.pitch == DrumMap::kRiserNote && n.length == kStepsPerBar && n.step + n.length == forced.totalSteps();
            CHECK (riserBar, "riser forzado en loop corto");
            s.pieces[(size_t) ri].extra[0] = 0;
        }
        s.bars = 4;
        auto v = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        v.name = "Ejemplo reglas";
        for (auto& t : v.tracks)
        {
            if (t.type == Instrument::Drums)
            {
                juce::String suffix, label;
                auto perc = s.percussionForExport (t, suffix, label);
                CHECK (suffix == "percusion", "varios elementos van juntos");
                std::set<int> notes;
                for (auto& n : perc.notes) notes.insert (n.pitch);
                std::set<int> source;
                for (auto& n : t.notes) source.insert (n.pitch);
                CHECK (notes.size() == source.size() && notes.size() >= 4, "cada elemento en una nota distinta: " << (int) notes.size());
                bool riserLong = false;
                for (auto& n : t.notes) if (n.pitch == DrumMap::kRiserNote && n.length >= 16) riserLong = true;
                CHECK (riserLong, "riser largo");
                MidiExport::write (v, perc, 90.0, outDir.getChildFile (MidiExport::fileNameFor (v, suffix)));
                std::cout << "  " << label << std::endl;
                continue;
            }
            CHECK (MidiExport::write (v, t, 90.0, outDir.getChildFile (MidiExport::fileNameFor (v, t))), "escribir mid");
        }

        // Un solo elemento: su propio .mid con todas las notas en C5.
        SongSettings solo;
        for (auto& pc : solo.pieces) pc.enabled = false;
        solo.pieces[0].enabled = true;
        auto vs = RuleGenerator::generateVariation (solo, 0, rng, nullptr);
        vs.name = "Ejemplo kick solo";
        juce::String suffix, label;
        auto perc = solo.percussionForExport (*vs.find (Instrument::Drums), suffix, label);
        CHECK (suffix == "kick", "kick solo va en su archivo");
        for (auto& n : perc.notes) CHECK (n.pitch == 60, "kick solo en C5");
        MidiExport::write (vs, perc, 90.0, outDir.getChildFile (MidiExport::fileNameFor (vs, suffix)));
        std::cout << "  " << label << std::endl;
    }

    // 3a. Opciones rítmicas: cada valor de cada opción en cada instrumento y elemento, y Gabber 90s.
    {
        int combos = 0;
        for (auto style : { "Boom Bap", "Gabber 90s", "Techno" })
            for (int opt = 0; opt < kNumRhythmOptions; ++opt)
                for (int val = 1; val < RhythmOptions::common()[(size_t) opt].values.size(); ++val)
                {
                    SongSettings s;
                    s.style = style;
                    s.bars = 4;
                    for (auto& pc : s.pieces) { pc.enabled = true; pc.rhythm[(size_t) opt] = val; }
                    for (auto& c : s.instruments) { c.enabled = true; c.rhythm[(size_t) opt] = val; }
                    auto v = RuleGenerator::generateVariation (s, combos, rng, nullptr);
                    checkVariation (v, s, juce::String (style) + " " + RhythmOptions::common()[(size_t) opt].name + "=" + juce::String (val));
                    ++combos;
                }
        for (int inst = 0; inst < kNumInstruments; ++inst)
            for (int opt = 0; opt < kNumExtras; ++opt)
                for (int val = 1; val < 8; ++val)
                {
                    SongSettings s;
                    s.bars = 4;
                    for (auto& pc : s.pieces) { pc.enabled = true; if ((int) RhythmOptions::extrasForPiece ((int) (&pc - &s.pieces[0])).size() > opt) pc.extra[(size_t) opt] = val; }
                    for (auto& c : s.instruments) c.enabled = true;
                    auto& extras = RhythmOptions::extrasForInstrument ((Instrument) inst);
                    if ((int) extras.size() > opt && val < extras[(size_t) opt].values.size()) s.instruments[(size_t) inst].extra[(size_t) opt] = val;
                    auto v = RuleGenerator::generateVariation (s, combos, rng, nullptr);
                    checkVariation (v, s, U ("extra ") + infoFor ((Instrument) inst).id + " " + juce::String (opt) + "=" + juce::String (val));
                    ++combos;
                }
        std::cout << "Combinaciones de opciones comprobadas: " << combos << std::endl;

        // Galope (corchea + 2 semicorcheas) en semicorcheas: 0, 12, 18 en cada tiempo.
        auto gal = RhythmShaper::buildOnsets (0, 0, 0, 8, 0, kSixteenth, kStepsPerBar, 1.0f, rng);
        CHECK (gal.size() == 12 && gal[0].step == 0 && gal[1].step == 12 && gal[2].step == 18 && gal[3].step == 24, "galope");
        auto tri = RhythmShaper::buildOnsets (0, 0, 4, 1, 0, kSixteenth, kStepsPerBar, 1.0f, rng);
        CHECK (tri.size() == 12 && std::all_of (tri.begin(), tri.end(), [] (const RhythmShaper::Onset& o) { return o.step % 8 == 0; }), "tresillo de corchea");
        auto fusas = RhythmShaper::buildOnsets (6, 0, 0, 1, 0, kSixteenth, kStepsPerBar, 1.0f, rng);
        CHECK (fusas.size() == 32, "fusas");
        auto clave = RhythmShaper::buildOnsets (0, 0, 0, 16, 0, kSixteenth, kStepsPerBar, 1.0f, rng);
        CHECK (clave.size() == 5 && clave[1].step == 18 && clave[3].step == 60, "clave 3-2");

        // Gabber 90s: kick en negras, afinado, a 180 BPM.
        SongSettings g;
        g.style = "Gabber 90s";
        g.bars = 4;
        auto& gp = genreFor (g.style);
        CHECK (gp.bpm >= 170 && gp.bpm <= 190, "gabber bpm");
        auto gv = RuleGenerator::generateVariation (g, 0, rng, nullptr);
        int kicks = 0, onBeat = 0;
        bool tuned = false;
        for (auto& n : gv.find (Instrument::Drums)->notes)
            if (n.pitch == 36) { ++kicks; onBeat += n.step % kStepsPerBeat == 0 ? 1 : 0; tuned |= n.tune != 0; }
        CHECK (kicks >= 16 && onBeat >= 15, "gabber: kick a negras " << onBeat << "/" << kicks);
        CHECK (tuned || gv.chords.startsWith ("Am Am"), "gabber: kick afinado");
        gv.name = "Ejemplo Gabber 90s";
        for (auto& t : gv.tracks)
        {
            if (t.type == Instrument::Drums)
            {
                juce::String suffix, label;
                auto perc = g.percussionForExport (t, suffix, label);
                MidiExport::write (gv, perc, 180.0, outDir.getChildFile (MidiExport::fileNameFor (gv, suffix)));
            }
            else MidiExport::write (gv, t, 180.0, outDir.getChildFile (MidiExport::fileNameFor (gv, t)));
        }
    }

    // 3a2. Familia hardcore: Hardstyle (reverse bass), Uptempo, Newstyle (pito), y pistas por género.
    {
        auto fams = styleFamilies();
        juce::StringArray hc;
        for (auto& f : fams) if (f.first == "Hardcore") hc = f.second;
        CHECK (hc.joinIntoString (",") == "Hardcore,Gabber 90s,Hardstyle,Uptempo hardcore,Newstyle", U ("familia Hardcore: ") << hc.joinIntoString (","));
        CHECK (genreFor ("Hardstyle").bpm == 150 && genreFor ("uptempo").name == "Uptempo hardcore" && genreFor ("Uptempo hardcore").bpm >= 190
               && genreFor ("hardcore").name == "Hardcore" && genreFor ("pitos de la masia").name == "Newstyle" && genreFor ("Gabber 90s").bpm == 180,
               "perfiles de hardcore");

        SongSettings s;
        s.style = "Hardstyle";
        s.bars = 4;
        applyGenreTracks (s);
        CHECK (s.instruments[(size_t) Instrument::Bass].enabled && ! s.instruments[(size_t) Instrument::Pluck].enabled
               && s.pieces[0].enabled && ! s.pieces[(size_t) DrumMap::indexForNote (70)].enabled, "hardstyle: sus pistas");
        auto v = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        int rev = 0, onBeat = 0;
        for (auto& n : v.find (Instrument::Bass)->notes)
        {
            const int pos = n.step % kStepsPerBeat;
            rev += (pos == 12 || pos == 18 || pos == 6) ? 1 : 0;
            onBeat += pos == 0 ? 1 : 0;
        }
        CHECK (rev >= 16 && onBeat == 0, "hardstyle: reverse bass entre kicks " << rev << " / en el tiempo " << onBeat);
        CHECK (RhythmOptions::effectiveExtra (s, Instrument::Drums, 0, 1) == 2, "hardstyle: kick afinado");

        s.style = "Gabber 90s";
        applyGenreTracks (s);
        CHECK (! s.instruments[(size_t) Instrument::Bass].enabled && ! s.instruments[(size_t) Instrument::Pad].enabled
               && s.instruments[(size_t) Instrument::Synth].enabled, "gabber: sin bajo ni pad (el kick hace de bajo)");
        s.style = "Libre";
        CHECK (applyGenreTracks (s) == DrumMap::kNumPieces + kNumInstruments - 1 && genreUses ("hardgroove", Instrument::Pluck), "libre: todas las pistas");

        // Newstyle: el pito va agudo, con notas fuera de la escala y el galope 1-3-4.
        s.style = "Newstyle";
        applyGenreTracks (s);
        CHECK (s.synthIsPito(), "newstyle: synth en pito");
        auto nv = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        int high = 0, chromatic = 0, gallop = 0, total = 0;
        for (auto& n : nv.find (Instrument::Synth)->notes)
        {
            ++total;
            high += n.pitch >= 72 ? 1 : 0;
            chromatic += nv.find (Instrument::Synth) != nullptr && ! s.key.contains (n.pitch) ? 1 : 0;
            const int pos = n.step % kStepsPerBeat;
            gallop += (pos == 0 || pos == 12 || pos == 18) ? 1 : 0;
            if (std::getenv ("RHYTHMAI_PITO") && n.step < kStepsPerBar * 2) std::cout << "  pito " << n.step / kSixteenth << " " << juce::MidiMessage::getMidiNoteName (n.pitch, true, true, 4) << " len " << n.length << std::endl;
        }
        CHECK (total >= 32 && high * 10 >= total * 9 && chromatic > 0 && gallop * 10 >= total * 9,
               "newstyle: pito " << total << " notas, agudas " << high << ", cromáticas " << chromatic << ", galope " << gallop);

        // Claude (MCP): elegir el género enciende sus pistas, como en el plugin.
        SongSettings m;
        juce::StringArray errs;
        McpFormat::applySettings (m, juce::JSON::parse (R"({"genero":"hardstyle"})"), errs);
        CHECK (m.style == "Hardstyle" && m.bpm == 150.0 && m.instruments[(size_t) Instrument::Bass].enabled, "MCP: hardstyle con sus pistas");
    }

    // 3b. El género guía a los instrumentos: house -> bajo a contratiempo; techno -> bajo rodante.
    {
        SongSettings s;
        s.style = "House";
        auto v = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        int offbeat = 0, total = 0;
        for (auto& n : v.find (Instrument::Bass)->notes) { ++total; offbeat += (n.step % kStepsPerBeat == kStepsPerBeat / 2) ? 1 : 0; }
        CHECK (total > 0 && offbeat * 2 >= total, "house: bajo a contratiempo " << offbeat << "/" << total);
        s.style = "Techno";
        auto vt = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        CHECK (vt.find (Instrument::Bass)->notes.size() > v.find (Instrument::Bass)->notes.size(), "techno: bajo rodante con más notas");
        CHECK (genreFor ("trap").bpm == 140 && genreFor ("boom bap").name == "Boom Bap", "perfiles de género");
        v.name = "Ejemplo house";
        MidiExport::write (v, *v.find (Instrument::Bass), 124.0, outDir.getChildFile (MidiExport::fileNameFor (v, *v.find (Instrument::Bass))));
        juce::FileInputStream in (outDir.getChildFile (MidiExport::fileNameFor (v, *v.find (Instrument::Bass))));
        juce::MidiFile mf;
        CHECK (mf.readFrom (in) && mf.getNumTracks() == 1, "leer mid del bajo");
        std::cout << "Ejemplo: " << v.key << " | " << v.chords << std::endl;
        for (auto& t : v.tracks) std::cout << "  " << infoFor (t.type).label << ": " << t.notes.size() << " notas" << std::endl;
    }

    // 3c. Subgéneros de techno: perfil propio, batería propia y bajo con su movimiento.
    {
        CHECK (genreFor ("Hard techno").name == "Hard techno" && genreFor ("hard techno 150").bpm == 150, "hard techno no cae en Techno");
        CHECK (genreFor ("Melodic techno").bassMove == 7 && genreFor ("Progressive techno").bassMove == 8, "perfiles de subgénero");
        CHECK (genreFor ("Techno").name == "Techno", "techno sigue siendo techno");
        CHECK (availableStyles().contains ("Acid techno"), "acid techno en la lista");

        SongSettings s;
        s.bars = 4;
        s.style = "Hard techno";
        auto v = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        auto& hb = v.find (Instrument::Bass)->notes;
        int onKick = 0; std::set<int> classes;
        for (auto& n : hb) { onKick += (n.step % kStepsPerBeat == 0) ? 1 : 0; classes.insert (n.pitch % 12); }
        CHECK (hb.size() >= 16 && onKick == 0 && classes.size() == 1 && *classes.begin() == s.key.root, "hard techno: rumble de la tónica tras el kick " << hb.size());

        s.style = "Melodic techno";
        auto vm = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        std::set<int> pitches;
        for (auto& n : vm.find (Instrument::Bass)->notes) pitches.insert (n.pitch);
        CHECK (pitches.size() >= 3, "melodic techno: bajo arpegiado " << pitches.size());

        s.style = "Progressive techno";
        auto vp = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        int off = 0, tot = 0;
        for (auto& n : vp.find (Instrument::Bass)->notes) { ++tot; off += (n.step % kStepsPerBeat == kStepsPerBeat / 2) ? 1 : 0; }
        CHECK (tot > 0 && off * 10 >= tot * 8, "progressive: contratiempo en pedal " << off << "/" << tot);

        s.style = "Acid techno";
        CHECK (RhythmOptions::effectiveExtra (s, Instrument::Bass, -1, 1) == 2, "acid techno: 303 por defecto");
    }

    // 3d. Variedad: con una sola pista activa, las 8 variaciones no salen iguales.
    {
        auto key = [] (const Track& t) { juce::String k; for (auto& n : t.notes) k << n.step << ":" << n.pitch << ":" << n.length << ","; return k; };
        int worst = 99; juce::String worstName;
        for (auto& style : availableStyles())
        {
            // cada pieza de percusión sola
            for (int p = 0; p < DrumMap::kNumPieces; ++p)
            {
                const juce::String pid (DrumMap::all()[(size_t) p].id);
                if (pid == "riser") continue;                                                         // FX: una nota larga a propósito
                if (genreFor (style).family == "Hardcore" && (pid == "open_hat" || pid == "cymbal")) continue;   // fijos en la familia hardcore por su opción "Según género"
                SongSettings s; s.style = style; s.bars = 8; s.variations = 8;
                for (auto& pc : s.pieces) pc.enabled = false;
                for (auto& in : s.instruments) in.enabled = false;
                s.instruments[(size_t) Instrument::Drums].enabled = true;
                s.pieces[(size_t) p].enabled = true;
                std::set<juce::String> distinct;
                for (int i = 0; i < 8; ++i) { auto v = RuleGenerator::generateVariation (s, i, rng, nullptr); if (auto* t = v.find (Instrument::Drums)) distinct.insert (key (*t)); }
                if (std::getenv ("RHYTHMAI_VARIEDAD")) std::cout << "  variedad " << style << " / " << DrumMap::all()[(size_t) p].id << ": " << distinct.size() << std::endl;
                if ((int) distinct.size() < worst) { worst = (int) distinct.size(); worstName = style + " / " + DrumMap::all()[(size_t) p].id; }
            }
            for (auto& info : allInstruments())
            {
                if (info.type == Instrument::Drums) continue;
                SongSettings s; s.style = style; s.bars = 8; s.variations = 8;
                for (auto& pc : s.pieces) pc.enabled = false;
                for (auto& in : s.instruments) in.enabled = false;
                s.instruments[(size_t) info.type].enabled = true;
                std::set<juce::String> distinct;
                for (int i = 0; i < 8; ++i) { auto v = RuleGenerator::generateVariation (s, i, rng, nullptr); if (auto* t = v.find (info.type)) distinct.insert (key (*t)); }
                if (std::getenv ("RHYTHMAI_VARIEDAD")) std::cout << "  variedad " << style << " / " << info.id << ": " << distinct.size() << std::endl;
                if ((int) distinct.size() < worst) { worst = (int) distinct.size(); worstName = style + " / " + info.id; }
            }
        }
        CHECK (worst >= 5, "variedad: el peor caso da " << worst << " de 8 distintas (" << worstName << ")");
    }

    // 4. Bloqueo: un instrumento fijado se conserva al regenerar.
    {
        SongSettings s;
        auto first = RuleGenerator::generateVariation (s, 0, rng, nullptr);
        s.instruments[(size_t) Instrument::Bass].locked = true;
        auto second = RuleGenerator::generateVariation (s, 1, rng, &first);
        CHECK (second.find (Instrument::Bass)->notes.size() == first.find (Instrument::Bass)->notes.size(), "bajo fijado");
    }

    // 5. Parser de Ollama con una respuesta con errores típicos de un modelo pequeño.
    {
        SongSettings s;     // La menor
        s.instruments[(size_t) Instrument::Lead].enabled = true;
        juce::Random r2;
        auto prog = Theory::parse ("Am F C G", 2);
        std::vector<Instrument> wanted { Instrument::Drums, Instrument::Bass, Instrument::Chords, Instrument::Lead };

        auto body = OllamaGenerator::buildRequestBody (s, prog, "qwen2.5:3b", wanted);
        auto parsed = juce::JSON::parse (body);
        CHECK (parsed["format"]["properties"]["pistas"]["required"].size() == 4, "esquema con 4 pistas");
        CHECK (parsed["messages"][1]["content"].toString().contains (genreFor (s.style).hint), "la IA recibe el género");
        outDir.getChildFile ("peticion_ollama.json").replaceWithText (body);

        juce::String content = R"({"nombre":"Noche 90","descripcion":"Boom bap oscuro",
            "pistas":{"bateria":{"kick":"X.....x...x.....|X.....x.x.......","snare":"....X.......X..g|....X..g....X...","hat":"x.x.x.x.x.x.x...x.x.x.x.x.x.x.x.","cowbell":"X..."},
            "bajo":[[0,3,33,100],[3,1,34,70],[6,2,45,85],[40,2,33,90],[8,3,10,100]],
            "acordes":[[0,8,57,80],[0,8,60,80],[0,8,64,80],[8,8,53,80],[8,8,57,80],[8,8,61,80]],
            "lead":[[0,2,76,95],[2,2,75,80],[4,4,72,200],[30,10,72,90]]}})";
        auto* msg = new juce::DynamicObject();
        msg->setProperty ("content", content);
        auto* resp = new juce::DynamicObject();
        resp->setProperty ("message", juce::var (msg));

        Variation v;
        v.bars = 2;
        juce::String err;
        CHECK (OllamaGenerator::parseVariation (juce::JSON::toString (juce::var (resp)), s, prog, wanted, v, err), "parse ollama: " << err);
        CHECK (v.name == "Noche 90", "nombre");
        CHECK (v.find (Instrument::Drums) && v.find (Instrument::Drums)->notes.size() == 27, U ("27 golpes de batería, hay ")
               << (v.find (Instrument::Drums) ? (int) v.find (Instrument::Drums)->notes.size() : -1));
        CHECK (v.find (Instrument::Bass) && v.find (Instrument::Bass)->notes.size() == 4, "bajo: descarta el paso 40");
        checkVariation (v, s, "ollama");
        for (auto& n : v.find (Instrument::Lead)->notes) CHECK (n.velocity <= 127 && n.step + n.length <= v.totalSteps(), "lead corregido");

        juce::String err2;
        Variation v2;
        CHECK (! OllamaGenerator::parseVariation (R"({"error":"model 'x' not found"})", s, prog, wanted, v2, err2) && err2.contains ("not found"), "error de Ollama");

        // Crítico: bombo y caja en los 16 golpes del primer compás y el segundo casi vacío → se descarta (se rehace con reglas).
        {
            auto* d = new juce::DynamicObject();
            d->setProperty ("kick", "XXXXXXXXXXXXXXXX|X...............");
            d->setProperty ("snare", "XXXXXXXXXXXXXXXX|................");
            auto* pistas = new juce::DynamicObject();
            pistas->setProperty ("bateria", juce::var (d));
            auto* c = new juce::DynamicObject();
            c->setProperty ("nombre", "pobre");
            c->setProperty ("pistas", juce::var (pistas));
            auto* m = new juce::DynamicObject();
            m->setProperty ("content", juce::JSON::toString (juce::var (c)));
            auto* r = new juce::DynamicObject();
            r->setProperty ("message", juce::var (m));
            Variation vp; juce::String errp;
            std::vector<Instrument> soloDrums { Instrument::Drums };
            const juce::var rvar (r);
            OllamaGenerator::parseVariation (juce::JSON::toString (rvar), s, prog, soloDrums, vp, errp);
            CHECK (vp.find (Instrument::Drums) == nullptr, U ("el crítico descarta la batería pobre de la IA"));
            // Reglas apagadas (2.0.54): sin críticos, se ve lo que escribió la IA.
            Variation vq; juce::String errq;
            OllamaGenerator::parseVariation (juce::JSON::toString (rvar), s, prog, soloDrums, vq, errq, nullptr, false);
            CHECK (vq.find (Instrument::Drums) != nullptr, U ("sin reglas no se descarta la batería pobre de la IA"));
        }

        // Un pluck que repite la misma nota en los 16 pasos se descarta.
        {
            juce::Array<juce::var> notes;
            for (int i = 0; i < 16; ++i) { juce::Array<juce::var> n; n.add (i); n.add (1); n.add (60); n.add (100); notes.add (juce::var (n)); }
            auto* pistas = new juce::DynamicObject();
            pistas->setProperty ("pluck", juce::var (notes));
            auto* c = new juce::DynamicObject();
            c->setProperty ("pistas", juce::var (pistas));
            auto* m = new juce::DynamicObject();
            m->setProperty ("content", juce::JSON::toString (juce::var (c)));
            auto* r = new juce::DynamicObject();
            r->setProperty ("message", juce::var (m));
            Variation vp; juce::String errp;
            std::vector<Instrument> soloPluck { Instrument::Pluck };
            OllamaGenerator::parseVariation (juce::JSON::toString (juce::var (r)), s, prog, soloPluck, vp, errp);
            CHECK (vp.find (Instrument::Pluck) == nullptr, U ("el crítico descarta el pluck de una sola nota"));
        }

        // Un lead de una sola nota (como salió en la prueba del 13 dic) también se descarta.
        {
            auto* pistas = new juce::DynamicObject();
            juce::Array<juce::var> n, notes; n.add (0); n.add (1); n.add (72); n.add (100); notes.add (juce::var (n));
            pistas->setProperty ("lead", juce::var (notes));
            auto* c = new juce::DynamicObject();
            c->setProperty ("pistas", juce::var (pistas));
            auto* m = new juce::DynamicObject();
            m->setProperty ("content", juce::JSON::toString (juce::var (c)));
            auto* r = new juce::DynamicObject();
            r->setProperty ("message", juce::var (m));
            Variation vp; juce::String errp;
            std::vector<Instrument> soloLead { Instrument::Lead };
            OllamaGenerator::parseVariation (juce::JSON::toString (juce::var (r)), s, prog, soloLead, vp, errp);
            CHECK (vp.find (Instrument::Lead) == nullptr, U ("el crítico descarta el lead de una sola nota"));
        }
    }

    // 6. Llamada real por HTTP a un Ollama (o a un servidor de pruebas) si se pasa la dirección.
    if (argc > 2)
    {
        SongSettings s;
        s.variations = 2;
        s.instruments[(size_t) Instrument::Pluck].enabled = true;
        OllamaGenerator gen;
        std::vector<Variation> got;
        juce::String finalStatus;
        bool done = false;
        gen.start (s, "qwen2.5:3b", argv[2], {}, [&] (Variation v, int) { got.push_back (v); },
                   [&] (juce::String st, bool finished) { std::cout << "  estado: " << st << std::endl; if (finished) { finalStatus = st; done = true; } });
        for (int i = 0; i < 600 && ! done; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        CHECK (done, U ("la generación terminó"));
        CHECK (got.size() == 2, "2 variaciones recibidas, hay " << (int) got.size());
        for (auto& v : got)
        {
            checkVariation (v, s, "http");
            int ai = 0;
            for (auto& t : v.tracks) ai += t.fromAI ? 1 : 0;
            std::cout << "  " << v.name << ": " << v.tracks.size() << " pistas, " << ai << " de la IA" << std::endl;
        }
    }

    // 6b. Ningún instrumento del género se queda sin generar (pedido de Pablo, 13 dic).
    {
        int empties = 0, piecesEmpty = 0, pairsTotal = 0, pairsCopy = 0;
        for (auto& g : Style::genres())
        {
            if (g.profile.name == "Libre") continue;
            for (int part : { (int) Arrange::Groove })
                for (int seed = 0; seed < 4; ++seed)
                {
                    SongSettings s;
                    s.style = g.profile.name;
                    s.bpm = g.profile.bpm;
                    s.variations = 1;
                    for (auto& info : allInstruments()) s.instruments[(size_t) info.type].enabled = true;
                    for (auto& pc : s.pieces) pc.enabled = true;
                    s.part = (Arrange::Part) part;
                    juce::Random r (1000 + seed);
                    auto v = RuleGenerator::generateVariation (s, seed, r, nullptr);
                    {
                        // Cuántos pares de melódicos (pad, lead, pluck, synth) salen casi copias (mismo ritmo).
                        std::vector<const Track*> mel;
                        for (auto it : { Instrument::Pad, Instrument::Lead, Instrument::Pluck, Instrument::Synth })
                            if (auto* t = v.find (it)) mel.push_back (t);
                        for (size_t a = 0; a < mel.size(); ++a)
                            for (size_t b = a + 1; b < mel.size(); ++b)
                            {
                                std::set<int> oa, ob, both;
                                for (auto& n : mel[a]->notes) oa.insert (n.step);
                                for (auto& n : mel[b]->notes) ob.insert (n.step);
                                for (int x : oa) if (ob.count (x)) both.insert (x);
                                const double jac = (double) both.size() / (double) juce::jmax<size_t> (1, oa.size() + ob.size() - both.size());
                                ++pairsTotal;
                                if (jac >= 0.7 && oa.size() >= 6) ++pairsCopy;
                            }
                    }
                    if (auto* d = v.find (Instrument::Drums))
                        for (auto& pc : DrumMap::all())
                        {
                            if (std::none_of (d->notes.begin(), d->notes.end(), [&] (const Note& n) { return n.pitch == pc.note; }) && piecesEmpty++ < 40)
                                std::cout << "  pieza vacía: " << g.profile.name << " " << pc.id << " compases " << s.bars << " semilla " << seed << std::endl;
                        }
                    for (auto& info : allInstruments())
                    {
                        auto* t = v.find (info.type);
                        const bool empty = t == nullptr || t->notes.empty();
                        if (empty && empties++ < 12) std::cout << "  vacío: " << g.profile.name << " " << info.id << " parte " << part << " semilla " << seed << std::endl;
                    }
                }
        }
        std::cout << "  pares de melódicos casi copia (mismo ritmo): " << pairsCopy << " de " << pairsTotal << std::endl;
        CHECK (empties == 0, U ("instrumentos vacíos: ") << empties);
    }

    if (argc > 1 && juce::String (argv[1]) == "--cuenta")
    {
        for (auto& g : Style::genres())
        {
            if (g.profile.name == "Libre") continue;
            SongSettings s; s.style = g.profile.name; s.bars = 2; applyGenreTracks (s);
            juce::Random r (5);
            auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
            std::cout << g.profile.name << ":";
            for (auto& t : v.tracks) if (t.type != Instrument::Drums) std::cout << " " << infoFor (t.type).id << "=" << t.notes.size();
            std::cout << std::endl;
        }
    }
    // 6c. Cada género tiene solo sus instrumentos: los que no usa quedan apagados y vacíos; los que usa, con notas.
    {
        int bad = 0;
        for (auto& g : Style::genres())
        {
            if (g.profile.name == "Libre") continue;
            SongSettings s;
            s.style = g.profile.name;
            applyGenreTracks (s);
            juce::Random r (77);
            auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
            for (auto& info : allInstruments())
            {
                if (info.type == Instrument::Drums) continue;
                auto* t = v.find (info.type);
                const bool uses = genreUses (s.style, info.type);
                if (uses && (t == nullptr || t->notes.empty())) { ++bad; std::cout << "  falta: " << g.profile.name << " " << info.id << std::endl; }
                if (! uses && t != nullptr) { ++bad; std::cout << "  sobra: " << g.profile.name << " " << info.id << std::endl; }
            }
            if (auto* d = v.find (Instrument::Drums))
                for (auto& pc : DrumMap::all())
                {
                    const bool has = std::any_of (d->notes.begin(), d->notes.end(), [&] (const Note& n) { return n.pitch == pc.note; });
                    const bool uses = genreUses (s.style, Instrument::Drums, (int) (&pc - &DrumMap::all()[0]));
                    if (uses != has) { ++bad; std::cout << "  pieza " << pc.id << (uses ? " falta en " : " sobra en ") << g.profile.name << std::endl; }
                }
        }
        CHECK (bad == 0, U ("instrumentos del género: ") << bad << U (" fallos"));
    }

    // 7. Variaciones de una melodía propia.
    {
        auto checkMelody = [&] (const std::vector<Variation>& vs, const juce::String& ctx)
        {
            CHECK (vs.size() >= 8, ctx << " pocas variaciones " << (int) vs.size());
            for (auto& v : vs)
            {
                CHECK (! v.tracks.empty(), ctx << " " << v.name << " sin pistas");
                for (auto& t : v.tracks)
                {
                    CHECK (! t.notes.empty(), ctx << " " << v.name << U (" pista vacía"));
                    for (auto& n : t.notes)
                    {
                        CHECK (n.step >= 0 && n.step + n.length <= v.totalSteps() && n.length > 0, ctx << " " << v.name << " nota fuera " << n.step << "+" << n.length << " / " << v.totalSteps());
                        CHECK (n.velocity >= 1 && n.velocity <= 127, ctx << " " << v.name << " velocity " << n.velocity);
                        CHECK (n.pitch >= 0 && n.pitch <= 127, ctx << " " << v.name << " nota " << n.pitch);
                    }
                }
                // Se puede guardar y recuperar, y exportar.
                auto back = Variation::fromVar (v.toVar());
                CHECK (back.bars == v.bars && back.tracks.size() == v.tracks.size(), ctx << " " << v.name << " no se guarda bien");
            }
        };

        // Melodía sintética en Do mayor con un Fa# que choca sobre C.
        Melody::Source src;
        src.bars = 4; src.bpm = 128; src.name = "prueba";
        const int pitches[] = { 60, 64, 67, 72, 62, 65, 69, 65, 64, 67, 71, 67, 60, 66, 64, 60 };
        for (int i = 0; i < 16; ++i) src.notes.push_back ({ i * kStepsPerBeat, kStepsPerBeat - 2, pitches[i], 100 });
        auto an = Melody::analyse (src);
        CHECK (an.key.root == 0 && an.key.scale == 0, U ("tonalidad Do mayor, sale ") << an.key.toString());
        CHECK (! an.corrections.empty(), U ("detecta el Fa#"));
        for (auto as : { Instrument::Lead, Instrument::Bass, Instrument::Pad, Instrument::Pluck })
            for (int build : { 8, 16 })
            {
                Melody::Options o; o.as = as; o.buildBars = build;
                checkMelody (Melody::variations (src, an, o, rng), U ("sintética ") + infoFor (as).id + " " + juce::String (build));
            }

        // Grabación: notas en tiempos de negra.
        std::vector<Melody::RecordedNote> rec { { 0.0, 0.9, 69, 100 }, { 1.02, 1.5, 72, 90 }, { 2.0, 3.9, 76, 110 }, { 4.0, 7.5, 69, 100 } };
        auto fromRec = Melody::fromRecording (rec, 140);
        CHECK (fromRec.bars == 2 && fromRec.notes.size() == 4, U ("grabación: ") << fromRec.bars << U (" compases, ") << (int) fromRec.notes.size() << " notas");
        CHECK (fromRec.notes[1].step == kStepsPerBeat, U ("grabación cuantizada"));

        // El lead de Pablo (si está disponible): La menor, Am C G E y el Sol que pide Sol#.
        juce::File lead (juce::SystemStats::getEnvironmentVariable ("RHYTHMAI_LEAD", ""));
        if (lead.existsAsFile())
        {
            Melody::Source ls; juce::String err;
            CHECK (Melody::loadMidiFile (lead, ls, err), "carga el lead: " << err);
            auto la = Melody::analyse (ls);
            std::cout << "  lead: " << ls.bars << U (" compases, ") << (int) ls.notes.size() << " notas, " << la.summary() << std::endl;
            CHECK (la.key.root == 9 && Theory::scales()[(size_t) la.key.scale].minorHarmony, "lead en La menor");
            CHECK (Theory::toText (la.chords).startsWith ("Am C G E"), "acordes del lead " << Theory::toText (la.chords));
            bool gSharp = false;
            for (auto& c : la.corrections) gSharp |= (c.from == 7 && c.to == 8);
            CHECK (gSharp, U ("corrige Sol → Sol#"));
            Melody::Options o;
            auto vs = Melody::variations (ls, la, o, rng);
            checkMelody (vs, "lead");
            for (auto& v : vs)
            {
                std::cout << "    " << v.name << " (" << v.bars << " c.): " << v.description << std::endl;
                for (auto& t : v.tracks) MidiExport::write (v, t, 165.0, outDir.getChildFile ("melodia-" + juce::File::createLegalFileName (v.name + " " + infoFor (t.type).id) + ".mid"));
            }
        }
    }

    // 8. Formato de Claude (MCP).
    {
        CHECK (McpFormat::parseNoteName ("C4") == 60 && McpFormat::parseNoteName ("A4") == 69 && McpFormat::parseNoteName ("F#1") == 30
               && McpFormat::parseNoteName ("Bb2") == 46 && McpFormat::parseNoteName ("64") == 64 && McpFormat::parseNoteName ("H7") == -1, "nombres de nota");
        SongSettings s;
        juce::StringArray errs;
        auto changed = McpFormat::applySettings (s, juce::JSON::parse (R"({"genero":"gabber 90s","tonica":"F#","escala":"minor","acordes":"F#m D E","instrumentos":{"lead":true},"percusion":{"clap":true,"nada":true}})"), errs);
        CHECK (s.style == "Gabber 90s" && s.bpm == 180.0 && s.key.root == 6 && s.key.scale == 1 && s.chordsText == "F#m D E", U ("ajustes de Claude: ") << changed.joinIntoString (", "));
        CHECK (s.instruments[(size_t) Instrument::Lead].enabled && s.pieces[2].enabled && errs.size() == 1, U ("instrumentos y error de pieza"));

        Variation v; juce::String err;
        auto json = juce::JSON::parse (R"({"nombre":"t","compases":2,"pasos_por_compas":16,"swing":0.1,
            "pistas":{"bateria":{"kick":"X...x...|X...x...|X...X...X...XXXX","clap":[[4,100],[12,1,110]]},
                      "bajo":[[0,2,"F#1",100],[30,8,31,90]],
                      "lead":[[0,4,"G4",100]]}})");
        CHECK (McpFormat::parseVariation (json, s, v, err), "variación de Claude: " << err);
        CHECK (v.bars == 2 && v.tracks.size() == 3, U ("pistas de Claude"));
        if (auto* d = v.find (Instrument::Drums))
        {
            int kicks = 0; for (auto& n : d->notes) kicks += n.pitch == 36 ? 1 : 0;
            CHECK (kicks == 11, "kicks " << kicks);
        }
        if (auto* b = v.find (Instrument::Bass)) CHECK (b->notes.back().step == 30 * kSixteenth && b->notes.back().step + b->notes.back().length <= v.totalSteps(), "bajo recortado al final");
        if (auto* l = v.find (Instrument::Lead)) CHECK (s.key.contains (l->notes[0].pitch), "lead ajustado a la escala");
        auto back = McpFormat::variationToVar (v, true);
        CHECK ((int) back["pasos_por_compas"] == 16, "estado en semicorcheas");
        Variation v2; juce::String err2;
        CHECK (McpFormat::parseVariation (back, s, v2, err2) && v2.tracks.size() == v.tracks.size(), U ("ida y vuelta: ") << err2);
        CHECK (! McpFormat::parseVariation (juce::JSON::parse (R"({"pistas":{"nada":[]}})"), s, v2, err2), U ("variación vacía rechazada"));
        CHECK (! McpFormat::parseVariation (juce::JSON::parse (R"({"pasos_por_compas":10,"pistas":{}})"), s, v2, err2), U ("rejilla inválida rechazada"));
    }

    // 9. Samples para escuchar.
    {
        // Un WAV de prueba: 0,5 s de seno a 440 Hz, 48 kHz, mono.
        auto wav = outDir.getChildFile ("sample-prueba.wav");
        wav.deleteFile();
        {
            juce::AudioBuffer<float> b (1, 24000);
            for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / 48000.0));
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::OutputStream> os (wav.createOutputStream());
            std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (os.get(), 48000.0, 1, 16, {}, 0));
            if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        }
        CHECK (Samples::isAudioFile ("C:/x/Kick 01.WAV") && ! Samples::isAudioFile ("a.mid"), "tipos de audio");
        juce::String err;
        auto slot = Samples::load (wav, err);
        CHECK (slot != nullptr && slot->audio.getNumSamples() == 24000 && slot->rate == 48000.0, "carga del wav: " << err);
        if (slot != nullptr)
        {
            std::shared_ptr<const SampleSlot> cs = slot;
            SamplePlayer player;
            player.prepare (48000.0);
            juce::AudioBuffer<float> out (2, 48000);
            out.clear();
            player.noteOn (cs, 0, 72, 1.0f, 12.0, true);   // una octava arriba: dura la mitad
            player.render (out, 0, 48000);
            int lastNonZero = 0;
            for (int i = 0; i < 48000; ++i) if (std::abs (out.getSample (0, i)) > 1.0e-4f) lastNonZero = i;
            CHECK (out.getMagnitude (0, 0, 12000) > 0.3f && lastNonZero > 11000 && lastNonZero < 12100, U ("una octava arriba dura la mitad: ") << lastNonZero);
            out.clear();
            player.noteOn (cs, 3, 60, 1.0f, 0.0, false);
            player.render (out, 0, 4800);
            player.noteOff (3, 60);
            player.render (out, 4800, 43200);
            int end = 0;
            for (int i = 0; i < 48000; ++i) if (std::abs (out.getSample (1, i)) > 1.0e-4f) end = i;
            CHECK (end > 4800 && end < 4800 + 2100, U ("nota melódica se corta al soltar: ") << end);
        }
        CHECK (Samples::load (outDir.getChildFile ("no-existe.wav"), err) == nullptr, "audio que no existe");
    }

    // 10. Percusión separada: notas que no se pisan y .mid con una pista por pieza.
    {
        Track t { Instrument::Drums, {}, false };
        for (int st = 0; st < kStepsPerBar; st += 4) t.notes.push_back ({ st, kSixteenth, 42, 90 });   // tresillos de semicorchea
        t.notes.push_back ({ 0, kSixteenth, 36, 120 });
        auto clean = t.withoutOverlaps();
        bool ok = true;
        for (auto& n : clean.notes) if (n.pitch == 42 && n.step < kStepsPerBar - 4) ok &= n.length == 4;
        CHECK (ok, "golpes en tresillo sin pisarse");
        Variation v; v.name = "kit"; v.bars = 1; v.tracks.push_back (t);
        auto f = outDir.getChildFile ("kit.mid");
        Track kick { Instrument::Drums, {}, false }, hat { Instrument::Drums, {}, false };
        for (auto& n : t.notes) (n.pitch == 36 ? kick : hat).notes.push_back (n);
        std::vector<std::pair<juce::String, Track>> parts { { "Kick", kick }, { "Hat", hat } };
        CHECK (MidiExport::writeKit (v, parts, 120.0, f), "escribe el kit");
        juce::FileInputStream in (f);
        juce::MidiFile mf;
        CHECK (mf.readFrom (in) && mf.getNumTracks() == 3, U ("kit con pista de tempo + una por pieza"));
    }

    // 12. Cambios al momento: rehacer una pista con la misma semilla no toca las demás.
    {
        SongSettings s;
        s.style = "Techno";
        s.bars = 2;
        s.instruments[(size_t) Instrument::Bass].enabled = true;
        s.instruments[(size_t) Instrument::Lead].enabled = true;
        for (auto* id : { "kick", "hat", "clap" }) s.pieces[(size_t) DrumMap::indexForNote (DrumMap::noteFor (id))].enabled = true;
        juce::Random rng (77);
        auto v = RuleGenerator::generateVariation (s, 2, rng, nullptr);
        auto notesOf = [] (const Variation& x, Instrument t, int pitch = -1)
        {
            std::vector<std::array<int, 4>> out;
            if (auto* tr = x.find (t)) for (auto& n : tr->notes) if (pitch < 0 || n.pitch == pitch) out.push_back ({ n.step, n.length, n.pitch, n.velocity });
            return out;
        };
        const auto bass0 = notesOf (v, Instrument::Bass), lead0 = notesOf (v, Instrument::Lead), drums0 = notesOf (v, Instrument::Drums);
        auto same = v;
        CHECK (RuleGenerator::regenerateTrack (same, s, Instrument::Bass) && notesOf (same, Instrument::Bass) == bass0, U ("misma semilla y ajustes = mismo bajo"));
        s.instruments[(size_t) Instrument::Bass].optionB = 6;   // Rumble
        CHECK (RuleGenerator::regenerateTrack (v, s, Instrument::Bass), "rehace el bajo");
        CHECK (notesOf (v, Instrument::Bass) != bass0, U ("el bajo cambia con su ajuste"));
        CHECK (notesOf (v, Instrument::Lead) == lead0 && notesOf (v, Instrument::Drums) == drums0, U ("lead y percusión no cambian"));
        const int kick = DrumMap::noteFor ("kick"), hat = DrumMap::noteFor ("hat");
        const auto hat0 = notesOf (v, Instrument::Drums, hat);
        s.pieces[(size_t) DrumMap::indexForNote (kick)].pattern = 2;
        s.pieces[(size_t) DrumMap::indexForNote (kick)].density = 0.95f;
        CHECK (RuleGenerator::regenerateTrack (v, s, Instrument::Drums, DrumMap::indexForNote (kick)), "rehace el kick");
        CHECK (notesOf (v, Instrument::Drums, hat) == hat0, U ("el hat no cambia al tocar el kick"));
        s.instruments[(size_t) Instrument::Lead].enabled = false;
        CHECK (RuleGenerator::regenerateTrack (v, s, Instrument::Lead) && v.find (Instrument::Lead) == nullptr, U ("apagar el lead lo quita"));
        s.instruments[(size_t) Instrument::Pad].enabled = true;
        CHECK (RuleGenerator::regenerateTrack (v, s, Instrument::Pad) && v.find (Instrument::Pad) != nullptr, U ("encender el pad lo añade"));
        auto copy = Variation::fromVar (v.toVar());
        CHECK (copy.seed == v.seed && copy.index == v.index, U ("la semilla se guarda con el proyecto"));
        Variation foreign;
        CHECK (! RuleGenerator::regenerateTrack (foreign, s, Instrument::Bass), U ("variación sin semilla (IA/Claude) no se toca"));
    }

    // 13. Proyecto de FL (.flp) sintético: tempo, canales y notas por pattern.
    {
        juce::MemoryOutputStream ev;
        auto varint = [&] (size_t n) { do { auto c = (juce::uint8) (n & 0x7f); n >>= 7; if (n) c |= 0x80; ev.writeByte ((char) c); } while (n); };
        auto textEv = [&] (int id, const juce::String& t, bool utf16)
        {
            juce::MemoryOutputStream d;
            if (utf16) { for (auto c : t) d.writeShort ((short) c); d.writeShort (0); }
            else { d.write (t.toRawUTF8(), t.getNumBytesAsUTF8()); d.writeByte (0); }
            ev.writeByte ((char) id); varint (d.getDataSize()); ev.write (d.getData(), d.getDataSize());
        };
        auto word = [&] (int id, int v) { ev.writeByte ((char) id); ev.writeShort ((short) v); };
        auto dword = [&] (int id, int v) { ev.writeByte ((char) id); ev.writeInt (v); };
        textEv (Flp::FlVersion, "21.0.3.3517", false);
        dword (Flp::Tempo, 140000);
        word (Flp::PatNew, 1);
        textEv (Flp::PatName, "Drop", true);
        {
            juce::MemoryOutputStream d;
            auto note = [&] (int pos, int ch, int len, int key, int vel)
            {
                d.writeInt (pos); d.writeShort (0x4000); d.writeShort ((short) ch); d.writeInt (len); d.writeShort ((short) key);
                d.writeShort (0); d.writeByte (120); d.writeByte (0); d.writeByte (64); d.writeByte (0); d.writeByte (64);
                d.writeByte ((char) vel); d.writeByte (-128); d.writeByte (-128);
            };
            note (0, 0, 48, 45, 100); note (96, 0, 48, 48, 90); note (192, 0, 96, 52, 110);
            note (0, 1, 384, 69, 80); note (384, 1, 384, 72, 80);
            ev.writeByte ((char) Flp::PatNotes); varint (d.getDataSize()); ev.write (d.getData(), d.getDataSize());
        }
        word (Flp::ChanNew, 0); textEv (Flp::ChanName, "Bass", true);
        word (Flp::ChanNew, 1); textEv (Flp::ChanInternalName, "Sytrus", true); textEv (Flp::ChanName, "Lead", true);
        textEv (Flp::ChanName, "Fruity Reverb 2", true);   // efecto del mezclador: no es el nombre del canal
        juce::MemoryOutputStream file;
        file.write ("FLhd", 4); file.writeInt (6); file.writeShort (0); file.writeShort (2); file.writeShort (96);
        file.write ("FLdt", 4); file.writeInt ((int) ev.getDataSize()); file.write (ev.getData(), ev.getDataSize());
        Flp::Project prj; juce::String err;
        CHECK (Flp::parse (file.getMemoryBlock(), prj, err), U ("lee el .flp: ") + err);
        CHECK (std::abs (prj.bpm - 140.0) < 0.01 && prj.ppq == 96 && prj.version.startsWith ("21"), "tempo, ppq y versión del .flp");
        CHECK (prj.channelName (0) == "Bass" && prj.channelName (1) == "Lead", U ("nombres de canal (sin el efecto): ") + prj.channelName (1));
        const auto parts = prj.parts();
        CHECK (parts.size() == 2 && parts[0].channel == 0 && parts[0].notes == 3 && parts[0].label.startsWith ("Drop"), U ("partes por pattern y canal"));
        auto mf = prj.toMidi (1, 1);
        int ons = 0;
        for (auto* e : *mf.getTrack (0)) ons += e->message.isNoteOn() ? 1 : 0;
        CHECK (ons == 2 && mf.getTimeFormat() == 96, U ("MIDI del canal Lead"));
        auto tmp = outDir.getChildFile ("prueba.flp");
        tmp.replaceWithData (file.getData(), file.getDataSize());
        Melody::Source src;
        auto mid = outDir.getChildFile ("prueba-flp.mid");
        { mid.deleteFile(); juce::FileOutputStream o (mid); prj.toMidi (1, 0).writeTo (o); }
        CHECK (Melody::loadMidiFile (mid, src, err) && src.notes.size() == 3, U ("el pattern del .flp entra como Tu melodía"));
    }

    // 14. Originalidad: lo que se genera (leads y el resto de melódicos, en todos los géneros y en 3 proyectos
    //     distintos) no copia ninguna frase de 8 notas de los MIDIs de referencia (RHYTHMAI_PRESETS = carpeta)
    //     ni de los otros proyectos. Frase = 7 saltos de altura + 7 distancias en semicorcheas (da igual el tono).
    {
        using Token = std::pair<int, int>;               // salto de altura, distancia entre notas (semicorcheas)
        using Line = std::vector<std::pair<int, int>>;   // (inicio en semicorcheas, altura) de la voz de arriba
        static constexpr int window = 7;                        // 7 saltos = 8 notas
        auto topLine = [] (std::vector<std::pair<int, int>> onsets)
        {
            std::sort (onsets.begin(), onsets.end());
            Line line;
            for (auto& o : onsets)
            {
                if (! line.empty() && line.back().first == o.first) { line.back().second = juce::jmax (line.back().second, o.second); continue; }
                line.push_back (o);
            }
            return line;
        };
        auto tokens = [] (const Line& l)
        {
            std::vector<Token> t;
            for (size_t i = 1; i < l.size(); ++i) t.push_back ({ l[i].second - l[i - 1].second, l[i].first - l[i - 1].first });
            return t;
        };
        // Una frase "trivial" (la misma nota repetida, o solo uno o dos gestos) no cuenta como copia: está en cualquier canción.
        auto trivial = [] (const std::vector<Token>& t, size_t from)
        {
            std::set<Token> distinct;
            std::set<int> jumps;
            int moves = 0;   // saltos que cambian de nota (una nota repetida no hace melodía)
            for (size_t i = from; i < from + window; ++i) { distinct.insert (t[i]); jumps.insert (t[i].first); moves += t[i].first != 0 ? 1 : 0; }
            if (moves < 3) return true;
            // También: solo octavas o la misma nota (bajo de octavas, pedal) y una nota por compás o más lenta
            // (eso es la armonía, la progresión que eliges, no una melodía).
            bool onlyOctaves = true, slow = true;
            for (size_t i = from; i < from + window; ++i)
            {
                onlyOctaves &= t[i].first % 12 == 0;
                slow &= t[i].second >= 12 || t[i].first == 0;   // cambios a ritmo de acorde o la misma nota repetida
            }
            return distinct.size() < 4 || jumps.size() < 3 || onlyOctaves || slow;
        };
        auto key = [] (const std::vector<Token>& t, size_t from)
        {
            juce::String k;
            for (size_t i = from; i < from + window; ++i) k << t[i].first << "," << t[i].second << ";";
            return k;
        };

        // Referencias: todos los .mid de la carpeta (una línea por pista MIDI).
        std::map<juce::String, juce::String> reference;   // frase → archivo
        int refFiles = 0, refPhrases = 0;
        const auto refDir = juce::SystemStats::getEnvironmentVariable ("RHYTHMAI_PRESETS", {});
        if (refDir.isNotEmpty())
            for (auto& f : juce::File (refDir).findChildFiles (juce::File::findFiles, true, "*.mid;*.midi;*.MID"))
            {
                juce::FileInputStream in (f);
                juce::MidiFile mf;
                if (! in.openedOk() || ! mf.readFrom (in)) continue;
                const int ppq = juce::jmax (1, (int) mf.getTimeFormat());
                ++refFiles;
                for (int tr = 0; tr < mf.getNumTracks(); ++tr)
                {
                    std::vector<std::pair<int, int>> onsets;
                    for (auto* e : *mf.getTrack (tr))
                        if (e->message.isNoteOn() && e->message.getChannel() != 10)
                            onsets.push_back ({ (int) std::lround (e->message.getTimeStamp() * 4.0 / ppq), e->message.getNoteNumber() });
                    auto t = tokens (topLine (onsets));
                    for (size_t i = 0; i + window <= t.size(); ++i)
                        if (! trivial (t, i)) { reference.emplace (key (t, i), f.getFileName()); ++refPhrases; }
                }
            }

        struct Project { juce::String name; int root, scale, bars; juce::int64 seed; };
        const Project projects[] = { { "Proyecto A", 9, 1, 4, 1111 }, { "Proyecto B", 6, 1, 8, 2222 }, { "Proyecto C", 0, 0, 2, 3333 } };
        std::map<juce::String, juce::String> generated;   // frase → proyecto/género/pista
        int tracksChecked = 0, phrases = 0, copiedFromRef = 0, sharedAcrossProjects = 0;
        juce::StringArray examples;
        std::map<juce::String, int> byInstrumentRef, byInstrumentShared, phrasesBy;
        for (auto& p : projects)
            for (auto& style : availableStyles())
            {
                SongSettings s;
                s.style = style;
                s.bpm = genreFor (style).bpm;
                s.key.root = p.root;
                s.key.scale = p.scale;
                s.bars = p.bars;
                for (auto& c : s.instruments) c.enabled = true;
                juce::Random rng (p.seed + style.hashCode());
                std::set<juce::String> inThisProject;
                for (int i = 0; i < 4; ++i)
                {
                    auto v = RuleGenerator::generateVariation (s, i, rng, nullptr);
                    for (auto& t : v.tracks)
                    {
                        if (t.type == Instrument::Drums) continue;
                        ++tracksChecked;
                        std::vector<std::pair<int, int>> onsets;
                        for (auto& n : t.notes) onsets.push_back ({ n.step / kSixteenth, n.pitch });
                        auto tk = tokens (topLine (onsets));
                        const juce::String where = p.name + " / " + style + " / " + infoFor (t.type).label;
                        for (size_t k = 0; k + window <= tk.size(); ++k)
                        {
                            if (trivial (tk, k)) continue;
                            const auto phrase = key (tk, k);
                            ++phrases;
                            ++phrasesBy[infoFor (t.type).label];
                            if (auto it = reference.find (phrase); it != reference.end())
                            {
                                ++copiedFromRef;
                                ++byInstrumentRef[infoFor (t.type).label];
                                if (examples.size() < 12) examples.add (where + " = " + it->second + "  [" + phrase + "]");
                            }
                            if (inThisProject.count (phrase) > 0) continue;
                            inThisProject.insert (phrase);
                            if (auto it = generated.find (phrase); it != generated.end() && ! it->second.startsWith (p.name))
                            {
                                ++sharedAcrossProjects;
                                ++byInstrumentShared[infoFor (t.type).label];
                                if (examples.size() < 6) examples.add (where + " = " + it->second + "  [" + phrase + "]");
                            }
                            else generated.emplace (phrase, where);
                        }
                    }
                }
            }
        std::cout << "  originalidad: " << tracksChecked << " pistas melodicas, " << phrases << " frases de 8 notas; referencias: "
                  << refFiles << " MIDIs, " << refPhrases << " frases; copias de referencias: " << copiedFromRef
                  << "; repetidas entre proyectos: " << sharedAcrossProjects << std::endl;
        for (auto& e : examples) std::cout << "    " << e << std::endl;
        for (auto& b : phrasesBy) std::cout << "    frases de " << b.first << ": " << b.second << std::endl;
        for (auto& b : byInstrumentRef) std::cout << "    copias de referencia en " << b.first << ": " << b.second << std::endl;
        for (auto& b : byInstrumentShared) std::cout << "    repetidas entre proyectos en " << b.first << ": " << b.second << std::endl;
        CHECK (phrases > 1000, U ("se comprueban frases suficientes"));
        CHECK (copiedFromRef == 0, U ("ninguna frase copiada de los MIDIs de referencia"));
        // Entre proyectos solo se tolera alguna coincidencia suelta de arpegio (como mucho 1 de cada 1000 frases),
        // y ninguna en el lead.
        CHECK (sharedAcrossProjects * 1000 <= phrases, U ("frases repetidas entre proyectos: ") << sharedAcrossProjects);
        CHECK (byInstrumentShared[infoFor (Instrument::Lead).label] == 0 && byInstrumentRef[infoFor (Instrument::Lead).label] == 0,
               U ("el lead no repite nada de otro proyecto ni de las referencias"));
    }

    // 15. Duración exacta: en lo que suena y se exporta, ninguna nota de una pista de una voz pisa a la siguiente
    //     ni pasa del final del loop; tampoco dos notas de la misma altura en ninguna pista.
    {
        int checkedTracks = 0, overlaps = 0;
        juce::Random rng (99);
        for (auto& style : availableStyles())
            for (int bars : { 1, 2, 4, 8 })
            {
                SongSettings s;
                s.style = style;
                s.bars = bars;
                for (auto& c : s.instruments) { c.enabled = true; c.density = rng.nextFloat(); }
                auto v = RuleGenerator::generateVariation (s, rng.nextInt (8), rng, nullptr);
                for (auto& raw : v.tracks)
                {
                    if (raw.type == Instrument::Drums) continue;
                    auto t = raw.playable (v.totalSteps());
                    ++checkedTracks;
                    for (size_t i = 0; i < t.notes.size(); ++i)
                    {
                        auto& a = t.notes[i];
                        if (a.step + a.length > v.totalSteps()) ++overlaps;
                        for (size_t j = i + 1; j < t.notes.size(); ++j)
                        {
                            auto& b = t.notes[j];
                            if (b.step >= a.step + a.length) break;
                            if (b.pitch == a.pitch && b.step > a.step) ++overlaps;
                            if (Track::isMonophonic (t.type) && b.step > a.step) ++overlaps;
                        }
                    }
                }
            }
        CHECK (checkedTracks > 100 && overlaps == 0, U ("notas que se pisan: ") << overlaps << U (" en ") << checkedTracks << U (" pistas"));
    }

    // 15b. Una voz o notas que se solapan (como Mono en FL), elegible por pista.
    {
        Track t;
        t.type = Instrument::Lead;
        t.notes = { Note { 0, 48, 60, 100 }, Note { 24, 24, 64, 100 } };
        const auto mono = t.playable (96);
        t.voices = 2;
        const auto poly = t.playable (96);
        Track pad;
        pad.type = Instrument::Pad;
        pad.notes = t.notes;
        pad.voices = 1;
        const auto padMono = pad.playable (96);
        CHECK (mono.notes[0].length == 24 && poly.notes[0].length == 48 && padMono.notes[0].length == 24,
               U ("Mono corta la nota anterior y sin Mono se solapan (") << mono.notes[0].length << "/" << poly.notes[0].length << "/" << padMono.notes[0].length << ")");
    }

    // 11. Herramientas de Claude: lista completa, JSON válido y "instancia" en todas menos "instancias".
    {
        const auto list = McpServer::toolList()["tools"];
        CHECK (list.isArray() && list.size() == 22, U ("22 herramientas MCP (18 + 4 de FL) (hay ") + juce::String (list.size()) + ")");
        std::set<juce::String> names;
        bool schemas = true;
        for (int i = 0; i < list.size(); ++i)
        {
            const auto t = list[i];
            names.insert (t["name"].toString());
            schemas &= t["inputSchema"]["type"].toString() == "object" && t["description"].toString().isNotEmpty();
            if (t["name"].toString() != "instancias") schemas &= t["inputSchema"]["properties"].hasProperty ("instancia");
        }
        CHECK (schemas, U ("cada herramienta con descripción, esquema e \"instancia\""));
        for (auto* n : { "describir_opciones", "ajustes_de_pista", "ajustes_en_vivo", "editar_notas", "deshacer_o_nuevo", "escuchar",
                         "sonido_de_pista", "presets", "instancias", "leer_flp" })
            CHECK (names.count (n) == 1, U ("falta la herramienta ") + n);
    }

    // 15. Descripción con palabras clave (sin IA).
    {
        const auto in = Description::parse (U ("Oscuro, bajo rodante y lead en galope a 150 bpm en Fa menor, sin pad, 8 compases, hats con tresillos"));
        auto has = [&in] (Description::Kind k) { for (auto& i : in) if (i.kind == k) return &i; return (const Description::Intent*) nullptr; };
        CHECK (has (Description::Kind::Mood) && has (Description::Kind::Mood)->text == U ("Oscuro"), U ("descripción: emoción Oscuro"));
        CHECK (has (Description::Kind::Tempo) && (int) has (Description::Kind::Tempo)->number == 150, U ("descripción: tempo 150"));
        CHECK (has (Description::Kind::Key) && has (Description::Kind::Key)->value == 5 && (int) has (Description::Kind::Key)->number == 1, U ("descripción: Fa menor"));
        CHECK (has (Description::Kind::Bars) && (int) has (Description::Kind::Bars)->number == 8, U ("descripción: 8 compases"));
        CHECK (has (Description::Kind::TrackOff) && has (Description::Kind::TrackOff)->targets.front().instrument == (int) Instrument::Pad, U ("descripción: sin pad"));
        bool bassRolling = false, leadGallop = false, hatTriplets = false;
        for (auto& i : in)
        {
            if (i.kind == Description::Kind::OptionB && i.value == 5 && i.targets.front().instrument == (int) Instrument::Bass) bassRolling = true;
            if (i.kind == Description::Kind::Rhythm && i.field == RGrouping && RhythmOptions::common()[RGrouping].values[i.value].startsWith ("Galope (")) leadGallop = true;
            if (i.kind == Description::Kind::Rhythm && i.field == RTriplet && i.targets.front().instrument == 0) hatTriplets = true;
        }
        CHECK (bassRolling, U ("descripción: bajo rodante"));
        CHECK (leadGallop, U ("descripción: galope"));
        CHECK (hatTriplets, U ("descripción: tresillos en los hats"));
        if (! hatTriplets) for (auto& i : in) std::cout << "  intent: " << i.label << " kind " << (int) i.kind << " field " << i.field << std::endl;

        SongSettings s;
        s.style = "Techno";
        applyGenreTracks (s);
        s.instruments[(size_t) Instrument::Pad].enabled = true;
        s.instruments[(size_t) Instrument::Lead].enabled = true;
        s.description = U ("oscuro, bajo rodante, lead en galope a 150 bpm en fa menor, sin pad, 8 compases");
        const auto changed = Description::applyGlobals (s);
        CHECK (juce::roundToInt (s.bpm) == 150 && s.key.root == 5 && s.key.scale == 1 && s.bars == 8 && ! s.instruments[(size_t) Instrument::Pad].enabled,
               U ("applyGlobals: tempo, tonalidad, compases y pistas (") + changed.joinIntoString (", ") + ")");
        CHECK (Description::applyGlobals (s).isEmpty(), U ("applyGlobals no repite cambios"));

        s.instruments[(size_t) Instrument::Bass].optionB = 2;   // elegido a mano: manda
        auto copy = s;
        Description::applyToCopy (copy);
        CHECK (copy.instruments[(size_t) Instrument::Bass].optionB == 2, U ("la descripción no pisa lo elegido a mano"));
        CHECK (copy.mood == U ("Oscuro"), U ("la descripción pone la emoción"));
        CHECK (copy.instruments[(size_t) Instrument::Lead].rhythm[RGrouping] > 0, U ("la descripción pone el galope al lead"));
        s.instruments[(size_t) Instrument::Bass].optionB = 0;
        copy = s;
        Description::applyToCopy (copy);
        CHECK (copy.instruments[(size_t) Instrument::Bass].optionB == 5, U ("bajo rodante con el bajo en Según género"));
        s.descriptionOff.add (U ("Bajo: rodante"));
        copy = s;
        Description::applyToCopy (copy);
        CHECK (copy.instruments[(size_t) Instrument::Bass].optionB == 0, U ("quitar una etiqueta la desactiva"));
        CHECK (Description::summary (s).contains ("Oscuro") && ! Description::summary (s).contains ("rodante"), U ("resumen sin lo quitado"));
        CHECK (Description::parse ("").empty() && Description::parse (U ("la la la")).empty(), U ("texto sin palabras clave"));

        // Variaciones válidas con descripciones variadas en varios géneros.
        juce::Random rr (77);
        int k = 0;
        for (auto& d : Description::examples())
            for (auto* g : { "Techno", "Gabber 90s", "Trap", "House" })
            {
                SongSettings t;
                t.style = g;
                applyGenreTracks (t);
                for (auto in2 : { Instrument::Bass, Instrument::Chords, Instrument::Pad, Instrument::Lead, Instrument::Pluck, Instrument::Synth })
                    t.instruments[(size_t) in2].enabled = true;
                t.description = d;
                Description::applyGlobals (t);
                auto v = RuleGenerator::generateVariation (t, k++ % 8, rr, nullptr);
                checkVariation (v, Mood::resolve (t, v.seed, v.mood).settings, U ("descripción \"") + d + "\" en " + g);
            }
    }

    // 16. Emociones por género, "Al azar", energía y "Variar estilo".
    {
        juce::Random rr (2026);
        int count = 0;
        for (auto& style : availableStyles())
        {
            const auto names = Mood::namesFor (style);
            CHECK (names.size() >= 4, style + U (": al menos 4 emociones"));
            for (auto& m : names)
            {
                CHECK (Mood::find (m) != nullptr, U ("emoción sin perfil: ") + m);
                SongSettings s;
                s.style = style;
                applyGenreTracks (s);
                for (auto in2 : { Instrument::Bass, Instrument::Chords, Instrument::Pad, Instrument::Lead, Instrument::Pluck, Instrument::Synth })
                    s.instruments[(size_t) in2].enabled = true;
                s.key.scale = genreFor (style).minor ? 1 : 0;
                s.mood = m;
                s.vary = count % 3;
                s.energy = count % 5;
                auto v = RuleGenerator::generateVariation (s, count % 8, rr, nullptr);
                CHECK (v.mood == m && v.name.contains (m), style + U (": la variación lleva la emoción ") + m);
                checkVariation (v, Mood::resolve (s, v.seed, v.mood).settings, style + " / " + m);
                ++count;
            }
        }
        CHECK (count > 80, U ("emociones probadas: ") + juce::String (count));

        // "Al azar": una distinta en cada variación.
        SongSettings s;
        s.style = "Gabber 90s";
        applyGenreTracks (s);
        s.mood = Mood::randomName();
        const auto plan = Mood::plan (s, 4, rr);
        std::set<juce::String> distinct;
        for (auto& p : plan) distinct.insert (p);
        CHECK (distinct.size() == 4, U ("Al azar: 4 emociones distintas en 4 variaciones"));
        for (auto& p : plan) CHECK (Mood::namesFor (s.style).contains (p), U ("Al azar elige emociones del género: ") + p);

        // La emoción cambia la progresión: Hipnótico en menor apenas cambia de acorde.
        SongSettings h;
        h.style = "Techno";
        h.bars = 4;
        h.mood = U ("Hipnótico");
        for (int i = 0; i < 10; ++i)
        {
            juce::Random pr (i);
            std::set<int> roots;
            for (auto& c : Mood::progression (h, h.mood, pr)) roots.insert (c.root);
            CHECK (roots.size() <= 2, U ("Hipnótico: 1 o 2 acordes"));
        }

        // Variar estilo: sortea entre lo del género, nunca toca lo elegido a mano y rehacer una pista da lo mismo.
        SongSettings t;
        t.style = "Techno";
        applyGenreTracks (t);
        t.instruments[(size_t) Instrument::Lead].enabled = true;
        t.instruments[(size_t) Instrument::Lead].optionB = 3;   // a mano: espaciado
        t.vary = 2;
        std::set<int> moves;
        for (int i = 0; i < 24; ++i)
        {
            const auto res = Mood::resolve (t, 1000 + i * 7919);
            moves.insert (res.settings.instruments[(size_t) Instrument::Bass].optionB);
            CHECK (res.settings.instruments[(size_t) Instrument::Lead].optionB == 3, U ("Variar estilo respeta lo elegido a mano"));
            const int mv = res.settings.instruments[(size_t) Instrument::Bass].optionB - 1;
            CHECK (mv == 4 || mv == 3 || mv == 6 || mv == 8, U ("Variar estilo en techno: movimiento del género (") + juce::String (mv) + ")");
        }
        CHECK (moves.size() >= 3, U ("Variar estilo sortea varios movimientos del bajo (") + juce::String ((int) moves.size()) + ")");
        t.vary = 0;
        const auto fixedRes = Mood::resolve (t, 5);
        CHECK (fixedRes.settings.instruments[(size_t) Instrument::Bass].optionB == 0 && fixedRes.picks.isEmpty(), U ("sin Variar ni emoción todo queda según género"));
        t.vary = 2;
        t.mood = Mood::randomName();
        auto v = RuleGenerator::generateVariation (t, 2, rr, nullptr);
        auto again = v;
        CHECK (RuleGenerator::regenerateTrack (again, t, Instrument::Bass), U ("rehacer el bajo"));
        const auto* b1 = v.find (Instrument::Bass);
        const auto* b2 = again.find (Instrument::Bass);
        bool same = b1 != nullptr && b2 != nullptr && b1->notes.size() == b2->notes.size();
        if (same) for (size_t i = 0; i < b1->notes.size(); ++i) same &= b1->notes[i].step == b2->notes[i].step && b1->notes[i].pitch == b2->notes[i].pitch;
        CHECK (same, U ("rehacer una pista con Variar y Al azar da lo mismo"));
    }

    // 17. Una pista fijada manda en la armonía y las demás no chocan con ella.
    {
        SongSettings s;
        s.style = "Hardstyle";
        applyGenreTracks (s);
        for (auto in2 : { Instrument::Bass, Instrument::Chords, Instrument::Pad, Instrument::Lead, Instrument::Synth })
            s.instruments[(size_t) in2].enabled = true;
        s.key.root = 0; s.key.scale = 0;     // Do mayor elegido; el lead está en La menor con Sol#
        s.bars = 4;
        Variation locked;
        locked.bars = 4;
        Track lead { Instrument::Lead, {}, false };
        // Am C G E (con Sol# en el compás 4), como su "Medievalbueno".
        const int bar[4][4] = { { 57, 72, 76, 72 }, { 60, 76, 79, 76 }, { 55, 71, 74, 71 }, { 56, 71, 76, 69 } };
        for (int b = 0; b < 4; ++b)
            for (int i = 0; i < 4; ++i) lead.notes.push_back ({ b * kStepsPerBar + i * kStepsPerBeat, kStepsPerBeat, bar[b][i], 100 });
        locked.tracks.push_back (lead);
        s.instruments[(size_t) Instrument::Lead].locked = true;

        const auto h = RuleGenerator::harmonyFromLocked (s, locked);
        CHECK (h.found && h.key.root == 9 && h.key.scale == 1, U ("armonía de la pista fijada: La menor (") + h.key.toString() + ")");
        CHECK (h.chords.startsWith ("Am") && h.chords.contains ("E"), U ("acordes de la pista fijada: ") + h.chords);
        s.key = h.key;
        s.chordsText = h.chords;
        juce::Random rr (5);
        int clashes = 0, checked = 0;
        for (int i = 0; i < 8; ++i)
        {
            auto v = RuleGenerator::generateVariation (s, i, rr, &locked);
            const auto* l = v.find (Instrument::Lead);
            CHECK (l != nullptr && l->notes.size() == lead.notes.size(), U ("el lead fijado no cambia"));
            for (auto& t : v.tracks)
            {
                if (t.type == Instrument::Drums || t.type == Instrument::Lead) continue;
                for (auto& n : t.notes)
                    for (auto& f : lead.notes)
                        if (f.step < n.step + n.length && n.step < f.step + f.length)
                        {
                            ++checked;
                            const int d = ((n.pitch - f.pitch) % 12 + 12) % 12;
                            if (d == 1 || d == 11) ++clashes;
                        }
            }
        }
        CHECK (checked > 50 && clashes == 0, U ("ninguna nota a semitono del lead fijado (") + juce::String (clashes) + " de " + juce::String (checked) + ")");

        // Si la tonalidad elegida ya le encaja (Frigia, p. ej.), se respeta.
        SongSettings f = s;
        f.key.root = 9; f.key.scale = 1;
        Variation lk2;
        lk2.bars = 2;
        Track l2 { Instrument::Lead, {}, false };
        for (int i = 0; i < 8; ++i) l2.notes.push_back ({ i * kStepsPerBeat, kStepsPerBeat, pick ({ 69, 72, 76, 74, 71, 69, 67, 69 }, i), 100 });
        lk2.tracks.push_back (l2);
        const auto h2 = RuleGenerator::harmonyFromLocked (f, lk2);
        CHECK (h2.found && h2.keptKey && h2.key.root == 9 && h2.key.scale == 1, U ("respeta la tonalidad elegida si encaja"));
    }

    // 18. Pasos por compás: el patrón base cae en la rejilla elegida; 32 añade golpes dobles; se guarda.
    {
        for (int grid : { 4, 8, 12, 16, 24, 32 })
        {
            SongSettings s;
            s.style = "Techno";
            applyGenreTracks (s);
            for (auto in2 : { Instrument::Bass, Instrument::Lead, Instrument::Chords }) s.instruments[(size_t) in2].enabled = true;
            s.stepsPerBar = grid;
            const int cell = kStepsPerBar / grid;
            juce::Random rr (11);
            int on = 0, all = 0, half = 0;
            for (int i = 0; i < 8; ++i)
            {
                auto v = RuleGenerator::generateVariation (s, i, rr, nullptr);
                for (auto& t : v.tracks)
                    for (auto& n : t.notes)
                    {
                        ++all;
                        if (n.step % cell == 0) ++on;
                        if (n.step % kSixteenth != 0) ++half;
                    }
            }
            CHECK (all > 100 && on * 100 >= all * 90, juce::String (grid) + U (" pasos: ") + juce::String (on) + " de " + juce::String (all) + U (" notas en la rejilla"));
            if (grid == 32) CHECK (half > 0, U ("32 pasos: hay golpes entre semicorcheas (") + juce::String (half) + ")");
        }
        SongSettings a;
        a.stepsPerBar = 24;
        SongSettings b;
        b.fromVar (a.toVar());
        CHECK (b.stepsPerBar == 24 && b.gridCell() == 4, U ("los pasos por compás se guardan con la sesión"));
        b.fromVar (juce::JSON::parse ("{\"pasosPorCompas\": 7}"));
        CHECK (b.stepsPerBar == 16, U ("un valor raro vuelve a 16"));
    }

    // Audio a MIDI: tempo, primer tiempo y batería con audio sintético (150 BPM, empieza a 0,1 s).
    {
        const auto y = syntheticDrums (150.0, 8, 44100.0, 0.1);
        const auto onsets = AudioToMidi::detectOnsets (y, 44100.0);
        const auto g = AudioToMidi::detectGrid (onsets, 140.0);
        CHECK (std::abs (g.bpm - 150.0) < 0.3, U ("tempo detectado ") << g.bpm);
        CHECK (std::abs (g.firstBeat - 0.1) < 0.01, U ("primer tiempo ") << g.firstBeat);
        const auto hits = AudioToMidi::classifyDrums (onsets);
        int kicks = 0, hats = 0;
        for (auto& h : hits) { kicks += h.piece == AudioToMidi::Piece::Kick; hats += h.piece == AudioToMidi::Piece::Hat; }
        CHECK (kicks == 32, U ("kicks detectados ") << kicks);
        CHECK (hats == 32, U ("hats detectados ") << hats);
        AudioToMidi::Conversion c;
        c.drums = true; c.grid = g; c.hits = hits;
        const auto beats = AudioToMidi::toBeats (c);
        bool onGrid = ! beats.empty();
        for (auto& b : beats) onGrid = onGrid && std::abs (b.start * 2.0 - std::round (b.start * 2.0)) < 1.0e-6;
        CHECK (onGrid, U ("los golpes caen en negras y corcheas"));
        CHECK (! beats.empty() && beats.front().pitch == 36 && std::abs (beats.front().start) < 1.0e-6, U ("el primer kick cae en el tiempo 1"));
        const auto y2 = AudioToMidi::resample (y, 44100.0, 22050.0);
        CHECK (std::abs ((double) y2.size() - y.size() / 2.0) < 2.0, U ("remuestreo a 22050"));
        // Kick a negras: aunque el tempo del proyecto sea 80, no se queda en la mitad (75).
        const auto half = AudioToMidi::detectGrid (onsets, 80.0);
        CHECK (std::abs (half.bpm - 150.0) < 0.3, U ("kick a negras con tempo preferido 80: ") << half.bpm);
    }
    // Alinear dos audios que no duran lo mismo: un trozo (desde 7,3 s) encuentra su sitio en el original.
    {
        juce::Random r (42);
        std::vector<float> full ((size_t) (30.0 * 44100.0), 0.0f);
        for (double t = 0.2; t < 29.5; t += 0.12 + 0.5 * r.nextDouble())
        {
            const double f = 200.0 + 3000.0 * r.nextDouble();
            for (int i = 0; i < 4410; ++i)
                full[(size_t) (t * 44100.0) + (size_t) i] += (float) (0.5 * std::exp (-i / 900.0) * std::sin (2.0 * 3.14159265 * f * i / 44100.0));
        }
        std::vector<float> part (full.begin() + (long) (7.3 * 44100.0), full.begin() + (long) (22.0 * 44100.0));
        for (auto& v : part) v = v * 0.8f + 0.01f * (r.nextFloat() - 0.5f);
        double quality = 0.0;
        const double off = AudioToMidi::alignOffset (AudioToMidi::fingerprint (full, 44100.0), AudioToMidi::fingerprint (part, 44100.0), quality);
        CHECK (std::abs (off - 7.3) < 0.03, U ("alinear: el trozo empieza en ") << off << " s");
        CHECK (quality > 1.5, U ("alinear: calidad ") << quality);
        AudioToMidi::Conversion c;
        c.grid.bpm = 120.0; c.grid.firstBeat = 0.4;
        AudioToMidi::Grid ref; ref.bpm = 150.0; ref.firstBeat = 0.1;
        AudioToMidi::alignTo (c, ref, off);
        CHECK (std::abs (c.grid.bpm - 150.0) < 1.0e-9 && std::abs (c.grid.firstBeat - (0.1 - off)) < 1.0e-9, U ("alinear usa el tempo y el tiempo 1 de la referencia"));
        // Mover: una semicorchea más tarde, después de ajustar a la rejilla.
        c.drums = false;
        c.notes.push_back ({ 7.5, 7.7, 69, 0.8f });
        const auto before = AudioToMidi::toBeats (c);
        c.nudgeBeats = 0.25;
        const auto after = AudioToMidi::toBeats (c);
        CHECK (before.size() == 1 && after.size() == 1 && std::abs (after[0].start - before[0].start - 0.25) < 1.0e-9, U ("Mover +1/16"));
    }
    // Basic Pitch (solo si se indica dónde está ONNX Runtime con RHYTHMAI_ORT).
    if (auto ort = juce::SystemStats::getEnvironmentVariable ("RHYTHMAI_ORT", {}); ort.isNotEmpty())
    {
        AudioToMidi::setRuntimeLibraryOverride (juce::File (ort));
        juce::String error;
        CHECK (AudioToMidi::basicPitchAvailable (error), U ("ONNX Runtime: ") << error);
        std::vector<std::pair<double, int>> melody;
        const int pitches[] = { 69, 72, 76, 74, 71, 67, 69, 81 };
        for (int i = 0; i < 8; ++i) melody.push_back ({ 0.5 + i * 0.4, pitches[i] });
        const auto audio = syntheticMelody (melody, 0.35, AudioToMidi::kModelRate);
        AudioToMidi::Posteriorgram pg;
        CHECK (AudioToMidi::runBasicPitch (audio, pg, error), U ("Basic Pitch: ") << error);
        const auto notes = AudioToMidi::notesFromPosteriorgram (pg, {});
        int found = 0;
        for (int i = 0; i < 8; ++i)
            for (auto& n : notes)
                if (n.pitch == pitches[i] && std::abs (n.start - melody[(size_t) i].first) < 0.05) { ++found; break; }
        CHECK (found == 8, U ("Basic Pitch encuentra las 8 notas (") << found << U (" de ") << (int) notes.size() << ")");
    }

    // 18b. Notas largas troceadas: si la nota sigue sonando por encima del umbral, los ataques de más
    //      (un golpe de batería que se cuela) no la cortan; si se apaga un momento, son dos notas de verdad.
    {
        auto make = [] (bool dip)
        {
            AudioToMidi::Posteriorgram pg;
            pg.frames = 120;
            pg.note.assign ((size_t) pg.frames * 88, 0.0f);
            pg.onset.assign ((size_t) pg.frames * 88, 0.0f);
            const int f = 83 - 21;   // B5
            for (int t = 10; t < 90; ++t) pg.note[(size_t) t * 88 + f] = (dip && t >= 44 && t < 50) ? 0.12f : 0.6f;
            for (int t : { 10, 50, 70 }) pg.onset[(size_t) t * 88 + f] = 0.9f;
            return pg;
        };
        AudioToMidi::PitchOptions opt;
        opt.inferOnsets = false;
        const auto held = make (false);
        const auto rawHeld = AudioToMidi::notesFromPosteriorgram (held, opt);
        const auto joined = AudioToMidi::joinHeldNotes (rawHeld, held, opt.frameThreshold);
        CHECK (rawHeld.size() == 3 && joined.size() == 1 && joined[0].start < 0.13 && joined[0].end > 1.0,
               U ("nota mantenida: ") << (int) rawHeld.size() << U (" trozos -> ") << (int) joined.size() << U (" nota"));
        const auto repeated = make (true);
        const auto joined2 = AudioToMidi::joinHeldNotes (AudioToMidi::notesFromPosteriorgram (repeated, opt), repeated, opt.frameThreshold);
        CHECK (joined2.size() == 2, U ("nota repetida con hueco: ") << (int) joined2.size() << U (" notas (deben ser 2)"));
    }

    // 19. Cada ajuste de cada pista hace algo: se cambia valor a valor y la pista generada tiene que cambiar
    //     en algún género. Los valores 1 de las opciones de "Más" son los neutros ("No", "Como se genera") y no cuentan.
    //     Las excepciones están apuntadas con su motivo.
    {
        const juce::StringArray styles { "Techno", "Gabber 90s", "Boom Bap", "House", "Trap", "Hardstyle", "Lo-fi" };
        auto sig = [] (const Variation& v, Instrument t, int piece)
        {
            juce::String out;
            if (auto* tr = v.find (t))
                for (auto& n : tr->notes)
                    if (piece < 0 || n.pitch == DrumMap::all()[(size_t) piece].note)
                        out << n.step << "," << n.length << "," << n.pitch << "," << n.velocity << "," << n.tune << ";";
            return out << "|" << v.swing;
        };
        auto base = [] (const juce::String& style, Instrument t, int piece)
        {
            SongSettings s;
            s.style = style;
            s.bars = 8;
            for (auto& c : s.instruments) c.enabled = false;
            for (auto& pc : s.pieces) pc.enabled = false;
            s.pieces[0].enabled = true;   // kick (el bajo lo sigue o lo evita)
            s.instruments[0].enabled = true;
            if (t == Instrument::Drums) s.pieces[(size_t) piece].enabled = true; else s.instruments[(size_t) t].enabled = true;
            return s;
        };
        auto changes = [&] (Instrument t, int piece, const std::function<void (SongSettings&)>& set)
        {
            for (auto& st : styles)
                for (int seed = 0; seed < 3; ++seed)
                {
                    auto a = base (st, t, piece), b = a;
                    set (b);
                    juce::Random ra (500 + seed), rb (500 + seed);
                    if (sig (RuleGenerator::generateVariation (a, 0, ra, nullptr), t, piece) != sig (RuleGenerator::generateVariation (b, 0, rb, nullptr), t, piece))
                        return true;
                }
            return false;
        };
        // Lo que a propósito no cambia nada (con el motivo).
        const std::set<juce::String> known {
            U ("Pad|R|Notas fantasma|2"), U ("Pad|R|Notas fantasma|3"),   // el pad suena sin huecos: no caben fantasmas
            U ("Pad|R|Frase|3"),                                          // "cambiar el último compás" sube a la tónica en el último tiempo: el pad no toca ahí
            U ("Acordes|X|Tipo de acorde|2"), U ("Pad|X|Voces|2"), U ("Lead|X|Registro|2"),   // iguales al valor por defecto del menú de arriba
            U ("Pad|A|Duración|1"),                                       // "1 compás" = "por acorde" cuando hay un acorde por compás (lo automático)
            U ("Cymbal|R|Notas fantasma|2"), U ("Cymbal|R|Notas fantasma|3"),   // el crash no lleva fantasmas
            U ("Cymbal|R|Dinámica|7"),                                    // decreciente con un golpe por frase = igual
            U ("Cymbal|R|Frase|3"),
            U ("Cymbal|densidad|0.05"),                                   // por defecto ya es un solo crash al empezar: no hay menos
            U ("Cymbal|patron|1"),                                        // "simple" = solo al empezar, que con densidad media ya es lo que sale
        };
        int checked = 0;
        juce::StringArray dead;
        auto report = [&] (const juce::String& key, bool changed)
        {
            ++checked;
            if (! changed && known.count (key) == 0) dead.add (key);
        };
        const auto& com = RhythmOptions::common();
        for (auto& info : allInstruments())
        {
            if (info.type == Instrument::Drums) continue;
            const auto t = info.type; const auto i = (size_t) t;
            const SongSettings defaults;
            const auto& d = defaults.instruments[i];
            for (int v = 0; v < info.optionA.size(); ++v)
                if (v != d.optionA) report (info.label + "|A|" + info.optionAName + "|" + juce::String (v), changes (t, -1, [=] (SongSettings& s) { s.instruments[i].optionA = v; }));
            for (int v = 0; v < info.optionB.size(); ++v)
                if (v != d.optionB) report (info.label + "|B|" + info.optionBName + "|" + juce::String (v), changes (t, -1, [=] (SongSettings& s) { s.instruments[i].optionB = v; }));
            report (info.label + "|T|" + info.toggleName, changes (t, -1, [=] (SongSettings& s) { s.instruments[i].toggle = ! s.instruments[i].toggle; }));
            report (info.label + "|octava", changes (t, -1, [=] (SongSettings& s) { s.instruments[i].octave = 1; }));
            for (float dens : { 0.05f, 0.95f })
                report (info.label + "|densidad|" + juce::String (dens), changes (t, -1, [=] (SongSettings& s) { s.instruments[i].density = dens; }));
            for (int o = 0; o < kNumRhythmOptions; ++o)
                for (int v = 2; v < com[(size_t) o].values.size(); ++v)
                    report (info.label + "|R|" + com[(size_t) o].name + "|" + juce::String (v), changes (t, -1, [=] (SongSettings& s)
                    {
                        s.instruments[i].rhythm[(size_t) o] = v;
                        if (o == RRatchetRate) s.instruments[i].rhythm[RRatchet] = 2;   // la velocidad necesita redobles
                    }));
            const auto& ex = RhythmOptions::extrasForInstrument (t);
            for (size_t o = 0; o < ex.size(); ++o)
                for (int v = 2; v < ex[o].values.size(); ++v)
                    report (info.label + "|X|" + ex[o].name + "|" + juce::String (v), changes (t, -1, [=] (SongSettings& s) { s.instruments[i].extra[o] = v; }));
        }
        for (int p = 0; p < DrumMap::kNumPieces; ++p)
        {
            const juce::String id (DrumMap::all()[(size_t) p].id);
            const auto label = DrumMap::all()[(size_t) p].label;
            const auto pp = (size_t) p;
            if (id == "riser")   // el riser solo tiene Duración y Termina (lo demás no se enseña)
            {
                report ("Riser|X|Duracion|2", changes (Instrument::Drums, p, [=] (SongSettings& s) { s.pieces[pp].extra[0] = 2; }));
                report ("Riser|X|Termina|2", changes (Instrument::Drums, p, [=] (SongSettings& s) { s.pieces[pp].extra[0] = 4; s.pieces[pp].extra[1] = 2; }));
                continue;
            }
            for (int v = 1; v <= 2; ++v)
                report (label + "|patron|" + juce::String (v), changes (Instrument::Drums, p, [=] (SongSettings& s) { s.pieces[pp].pattern = v; }));
            for (float dens : { 0.05f, 0.95f })
                report (label + "|densidad|" + juce::String (dens), changes (Instrument::Drums, p, [=] (SongSettings& s) { s.pieces[pp].density = dens; }));
            for (int o = 0; o < kNumRhythmOptions; ++o)
                for (int v = 2; v < com[(size_t) o].values.size(); ++v)
                    report (label + "|R|" + com[(size_t) o].name + "|" + juce::String (v), changes (Instrument::Drums, p, [=] (SongSettings& s)
                    {
                        s.pieces[pp].rhythm[(size_t) o] = v;
                        if (o == RRatchetRate) s.pieces[pp].rhythm[RRatchet] = 2;
                    }));
            const auto& ex = RhythmOptions::extrasForPiece (p);
            for (size_t o = 0; o < ex.size(); ++o)
                for (int v = 2; v < ex[o].values.size(); ++v)
                    report (label + "|X|" + ex[o].name + "|" + juce::String (v), changes (Instrument::Drums, p, [=] (SongSettings& s) { s.pieces[pp].extra[o] = v; }));
        }
        for (int v = 0; v < swingChoices(); ++v)
            report ("Swing|" + juce::String (v), changes (Instrument::Drums, 0, [=] (SongSettings& s) { s.swing = v; }));
        report ("Kit|Redobles al final", changes (Instrument::Drums, 1, [] (SongSettings& s) { s.instruments[0].toggle = true; }));
        std::cout << "  ajustes comprobados: " << checked << ", sin efecto: " << dead.size() << std::endl;
        for (auto& d : dead) std::cout << "    sin efecto: " << d << std::endl;
        CHECK (dead.isEmpty(), juce::String (dead.size()) + U (" ajustes no cambian nada"));
    }

    // 20. La densidad siempre se nota: más densidad = más notas (o igual), y de 5 % a 95 % cambia, en todas las pistas.
    {
        for (auto style : { "Techno", "Gabber 90s", "Boom Bap", "House", "Trap", "Hardstyle" })
            for (int k = -kNumInstruments + 1; k < DrumMap::kNumPieces; ++k)
            {
                const bool piece = k >= 0;
                const Instrument t = piece ? Instrument::Drums : (Instrument) (-k);
                if (piece && juce::String (DrumMap::all()[(size_t) k].id) == "riser") continue;
                double counts[3] {};
                const float dens[3] { 0.05f, 0.5f, 0.95f };
                for (int d = 0; d < 3; ++d)
                    for (int seed = 0; seed < 6; ++seed)
                    {
                        SongSettings s;
                        s.style = style; s.bars = 4;
                        for (auto& c : s.instruments) c.enabled = false;
                        for (auto& pc : s.pieces) pc.enabled = false;
                        s.pieces[0].enabled = true; s.instruments[0].enabled = true;
                        if (piece) { s.pieces[(size_t) k].enabled = true; s.pieces[(size_t) k].density = dens[d]; }
                        else { s.instruments[(size_t) t].enabled = true; s.instruments[(size_t) t].density = dens[d]; }
                        juce::Random r (90 + seed);
                        auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
                        if (auto* tr = v.find (t))
                            for (auto& n : tr->notes) if (! piece || n.pitch == DrumMap::all()[(size_t) k].note) counts[d] += 1;
                    }
                const juce::String name = piece ? DrumMap::all()[(size_t) k].label : infoFor (t).label;
                CHECK (counts[2] > counts[0], juce::String (style) + " " + name + U (": la densidad no cambia nada (")
                       + juce::String (counts[0] / 6, 1) + " / " + juce::String (counts[2] / 6, 1) + ")");
                CHECK (counts[2] >= counts[1] * 0.9 && counts[1] >= counts[0] * 0.9, juce::String (style) + " " + name + U (": más densidad da menos notas (")
                       + juce::String (counts[0] / 6, 1) + " / " + juce::String (counts[1] / 6, 1) + " / " + juce::String (counts[2] / 6, 1) + ")");
            }
    }

    // 21. Swing: "según género" por defecto (0 en techno y hardcore) y los ajustes de antes se migran.
    {
        SongSettings s;
        CHECK (s.swing == -1, U ("el swing empieza en Según género"));
        for (auto style : { "Techno", "House", "Gabber 90s", "Hardstyle" })
        {
            s.style = style;
            CHECK (std::abs (RuleGenerator::swingFor (s) - genreSwing (style)) < 1.0e-4f, juce::String (style) + U (": swing del género"));
        }
        s.style = "Techno";
        CHECK (RuleGenerator::swingFor (s) == 0.0f, U ("techno sin swing por defecto"));
        auto old = juce::JSON::parse ("{\"estilo\": \"Boom Bap\", \"instrumentos\": [{\"b\": 1}]}");
        SongSettings m; m.fromVar (old);
        CHECK (m.swing == -1, U ("Ligero de antes = según género"));
        m.fromVar (juce::JSON::parse ("{\"estilo\": \"Techno\", \"instrumentos\": [{\"b\": 0}]}"));
        CHECK (m.swing == 0, U ("Recto de antes = recto"));
        m.fromVar (juce::JSON::parse ("{\"estilo\": \"Boom Bap\", \"instrumentos\": [{\"b\": 2}]}"));
        CHECK (m.swing > 1, U ("Marcado de antes = swing alto"));
        SongSettings w; w.swing = 3;
        SongSettings r; r.fromVar (w.toVar());
        CHECK (r.swing == 3, U ("el swing se guarda"));
        // La descripción también lo cambia.
        SongSettings dsc; dsc.style = "Techno"; dsc.description = "con mucho swing";
        Description::applyToCopy (dsc);
        CHECK (dsc.swing > 1, U ("\"mucho swing\" sube el swing"));
    }

    // 22. La nota pedal del pad suena: tónica larga por debajo de los acordes.
    {
        for (auto style : { "Techno", "Lo-fi", "Hardstyle" })
        {
            SongSettings s; s.style = style; s.bars = 4;
            for (auto& c : s.instruments) c.enabled = false;
            for (auto& pc : s.pieces) pc.enabled = false;
            s.instruments[(size_t) Instrument::Pad].enabled = true;
            s.instruments[(size_t) Instrument::Pad].extra[1] = 2;
            for (int layer : { 0, 3 })
            {
                s.instruments[(size_t) Instrument::Pad].extra[2] = layer;
                juce::Random r (3);
                auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
                bool found = false;
                int lowestChord = 127;
                for (auto& n : v.find (Instrument::Pad)->notes)
                {
                    if (n.step == 0 && n.length == v.totalSteps() && (n.pitch - s.key.root) % 12 == 0) found = true;
                    else lowestChord = juce::jmin (lowestChord, n.pitch);
                }
                CHECK (found, juce::String (style) + U (": la nota pedal del pad no suena") + (layer ? U (" (con capa abajo)") : juce::String()));
                checkVariation (v, s, U ("pad con pedal"));
            }
        }
    }


    // 23. Partes de la canción, tema entero y 16/32 compases.
    {
        auto full = [] (const char* style, int bars)
        {
            SongSettings s; s.style = style; s.bars = bars;
            for (auto& c : s.instruments) c.enabled = true;
            for (auto& pc : s.pieces) pc.enabled = true;
            return s;
        };
        auto hasPitch = [] (const Track* t, int pitch) { if (t == nullptr) return false; for (auto& n : t->notes) if (n.pitch == pitch) return true; return false; };
        const int riser = DrumMap::noteFor ("riser"), cymbal = DrumMap::noteFor ("cymbal");
        for (auto style : { "Techno", "Gabber 90s", "Trap", "House" })
            for (int part = 0; part < Arrange::Song; ++part)
            {
                auto s = full (style, 4);
                s.part = part;
                juce::Random r (11);
                auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
                const auto ctx = juce::String (style) + " " + Arrange::name (part);
                const auto ps = Arrange::partSettings (s, part);
                checkVariation (v, ps, ctx);
                CHECK (v.part == part, ctx << U (": la variación no guarda su parte"));
                if (part == Arrange::Intro)
                    for (auto t : { Instrument::Lead, Instrument::Pluck, Instrument::Synth })
                        CHECK (v.find (t) == nullptr, ctx << U (": suena ") << infoFor (t).id);
                if (part == Arrange::Intro)
                    if (auto* b = v.find (Instrument::Bass))
                        for (auto& n : b->notes) CHECK (n.step >= v.totalSteps() / 2, ctx << U (": el bajo entra antes de la mitad"));
                if (part == Arrange::Break)
                {
                    CHECK (v.find (Instrument::Bass) == nullptr, ctx << U (": suena el bajo"));
                    if (auto* d = v.find (Instrument::Drums)) for (auto& n : d->notes) CHECK (n.pitch == cymbal, ctx << U (": suena batería ") << n.pitch);
                }
                if (part == Arrange::Drop)
                {
                    CHECK (! hasPitch (v.find (Instrument::Drums), riser), ctx << U (": riser en el drop"));
                    CHECK (v.find (Instrument::Pad) == nullptr, ctx << U (": pad en el drop"));
                }
                if (part == Arrange::Build)
                {
                    CHECK (hasPitch (v.find (Instrument::Drums), riser), ctx << U (": build-up sin riser"));
                    if (auto* d = v.find (Instrument::Drums))
                        for (auto& n : d->notes)
                            if (n.step >= v.totalSteps() - kStepsPerBeat)
                                CHECK (n.pitch == DrumMap::noteFor ("snare") || n.pitch == DrumMap::noteFor ("clap") || n.pitch == riser || n.pitch == DrumMap::noteFor ("tom"),
                                       ctx << U (": en el último tiempo suena ") << n.pitch);
                    // El redoble de la caja está en "Según género": el build-up lo pone en los 2 últimos compases.
                    CHECK (RhythmOptions::effectiveExtra (ps, Instrument::Drums, DrumMap::indexForNote (DrumMap::noteFor ("snare")), 2) == 3, ctx << U (": sin redoble de caja"));
                }
                if (part == Arrange::Groove || part == Arrange::Drop)
                    CHECK (RhythmOptions::effectiveExtra (ps, Instrument::Drums, DrumMap::indexForNote (DrumMap::noteFor ("snare")), 2) == 1, ctx << U (": redoble de caja en un loop"));
                // Rehacer una pista con los mismos ajustes da lo mismo (cambios al momento).
                auto copy = v;
                for (auto t : { Instrument::Drums, Instrument::Bass, Instrument::Chords })
                    if (copy.find (t) != nullptr)
                    {
                        CHECK (RuleGenerator::regenerateTrack (copy, s, t), ctx << U (": no se puede rehacer ") << infoFor (t).id);
                        CHECK (copy.find (t)->notes.size() == v.find (t)->notes.size(), ctx << U (": rehacer cambia ") << infoFor (t).id);
                    }
            }

        // Lo elegido a mano manda: energía, redoble y pistas fijadas.
        {
            auto s = full ("Techno", 4);
            s.energy = 2; s.instruments[(size_t) Instrument::Lead].locked = true;
            s.pieces[(size_t) DrumMap::indexForNote (DrumMap::noteFor ("snare"))].extra[2] = 3;
            const auto ps = Arrange::partSettings (s, Arrange::Intro);
            CHECK (ps.energy == 2, U ("la parte pisa la energía elegida"));
            CHECK (ps.instruments[(size_t) Instrument::Lead].enabled, U ("la intro apaga el lead fijado"));
            CHECK (ps.pieces[(size_t) DrumMap::indexForNote (DrumMap::noteFor ("snare"))].extra[2] == 3, U ("la parte pisa el redoble elegido"));
            // Break con solo batería: no se queda en silencio.
            SongSettings k; k.bars = 2;
            for (auto& c : k.instruments) c.enabled = false;
            for (auto& pc : k.pieces) pc.enabled = false;
            k.pieces[0].enabled = true; k.part = Arrange::Break;
            juce::Random r (5);
            CHECK (! RuleGenerator::generateVariation (k, 0, r, nullptr).tracks.empty(), U ("break con solo kick sale vacío"));
        }

        // Tema entero: 6 secciones de la unidad, misma progresión, intro sin lead, rehacer una pista igual.
        for (int bars : { 2, 8, 16 })
          for (auto style : { "Techno", "Boom Bap" })
        {
            auto s = full (style, bars);
            if (juce::String (style) == "Boom Bap") applyGenreTracks (s);
            s.part = Arrange::Song;
            juce::Random r (21);
            auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
            const int unit = Arrange::songUnit (bars);
            CHECK (v.bars == unit * 6 && v.bars == Arrange::songBars (bars), U ("tema entero: ") << v.bars << U (" compases con ") << bars);
            CHECK (v.part == Arrange::Song && v.seed != 0, U ("tema entero sin semilla"));
            SongSettings check = s; check.bars = v.bars;
            for (auto& t : v.tracks)
                for (auto& n : t.notes)
                {
                    CHECK (n.step >= 0 && n.step + n.length <= v.totalSteps(), U ("tema entero: nota fuera"));
                    if (t.type == Instrument::Lead) CHECK (n.step >= unit * kStepsPerBar, U ("tema entero: lead en la intro"));
                }
            auto* lead = v.find (Instrument::Lead);
            CHECK (lead != nullptr && ! lead->notes.empty(), U ("tema entero sin lead"));
            // Kick en el drop (sección 3), nada de batería en el break salvo el crash.
            const int breakFrom = (unit + unit / 2 + unit) * kStepsPerBar, breakTo = breakFrom + unit * kStepsPerBar;
            bool kickDrop = false;
            for (auto& n : v.find (Instrument::Drums)->notes)
            {
                if (n.step >= breakFrom && n.step < breakTo) CHECK (n.pitch == cymbal, U ("tema entero: batería en el break ") << n.pitch);
                if (n.pitch == DrumMap::noteFor ("kick") && n.step >= (unit + unit / 2) * kStepsPerBar && n.step < breakFrom) kickDrop = true;
            }
            CHECK (kickDrop, U ("tema entero: sin kick en el drop"));
            auto copy = v;
            CHECK (RuleGenerator::regenerateTrack (copy, s, Instrument::Bass), U ("tema entero: no se rehace el bajo"));
            CHECK (copy.find (Instrument::Bass)->notes.size() == v.find (Instrument::Bass)->notes.size(), U ("tema entero: rehacer el bajo lo cambia"));
            s.instruments[(size_t) Instrument::Bass].density = 0.95f;
            CHECK (RuleGenerator::regenerateTrack (copy, s, Instrument::Bass), U ("tema entero: densidad"));
            const auto json = Variation::fromVar (v.toVar());
            CHECK (json.part == Arrange::Song && json.bars == v.bars, U ("tema entero: no se guarda"));
        }
        // Tema entero con una pista fijada: sigue igual a lo largo del tema.
        {
            auto s = full ("House", 4);
            juce::Random r (8);
            auto loop = RuleGenerator::generateVariation (s, 0, r, nullptr);
            s.instruments[(size_t) Instrument::Chords].locked = true;
            s.part = Arrange::Song;
            auto song = RuleGenerator::generateVariation (s, 0, r, &loop);
            const auto& src = loop.find (Instrument::Chords)->notes;
            const auto& got = song.find (Instrument::Chords)->notes;
            CHECK (got.size() == src.size() * (size_t) (song.bars / loop.bars), U ("tema entero: la pista fijada no se repite entera (") << (int) got.size() << ")");
        }

        // 16 y 32 compases: notas hasta el final y acordes con el mismo ritmo que en 8.
        for (int bars : { 16, 32 })
        {
            auto s = full ("Techno", bars);
            juce::Random r (4);
            auto v = RuleGenerator::generateVariation (s, 0, r, nullptr);
            checkVariation (v, s, juce::String (bars) + U (" compases"));
            int last = 0;
            for (auto& n : v.find (Instrument::Bass)->notes) last = juce::jmax (last, n.step);
            CHECK (last >= (bars - 1) * kStepsPerBar, juce::String (bars) + U (" compases: el bajo acaba antes"));
            juce::Random pr (1);
            const auto p8 = Theory::fromDegrees (s.key, { 0, 5, 2, 6 }, 8), pb = Theory::fromDegrees (s.key, { 0, 5, 2, 6 }, bars);
            CHECK (pb.size() == p8.size() * (size_t) (bars / 8) && pb.front().length == p8.front().length, juce::String (bars) + U (" compases: acordes con otro ritmo"));
            const auto t8 = Theory::parse ("Am F C G", 8), tb = Theory::parse ("Am F C G", bars);
            CHECK (tb.front().length == t8.front().length, juce::String (bars) + U (" compases: acordes escritos con otro ritmo"));
        }
        CHECK (Theory::fromDegrees (Theory::Key(), { 0, 5, 2, 6 }, 8).size() == 8, U ("8 compases: cambian los acordes de siempre"));

        // MCP y descripción.
        {
            SongSettings s;
            juce::StringArray errs;
            McpFormat::applySettings (s, juce::JSON::parse (R"({"parte":"Build-up","compases":16})"), errs);
            CHECK (errs.isEmpty() && s.part == Arrange::Build && s.bars == 16, U ("MCP: parte o compases 16 ") + errs.joinIntoString ("; "));
            McpFormat::applySettings (s, juce::JSON::parse (R"({"parte":"tema entero","compases":32})"), errs);
            CHECK (s.part == Arrange::Song && s.bars == 32, U ("MCP: tema entero"));
            McpFormat::applySettings (s, juce::JSON::parse (R"({"parte":"estribillo"})"), errs);
            CHECK (errs.size() == 1, U ("MCP: parte desconocida sin error"));
            CHECK (McpFormat::settingsToVar (s)["parte"].toString() == "Tema entero", U ("MCP: estado sin parte"));
            SongSettings d; d.description = U ("intro oscura, 16 compases");
            Description::applyGlobals (d);
            CHECK (d.part == Arrange::Intro && d.bars == 16, U ("descripción: intro y 16 compases"));
            SongSettings j; j.part = Arrange::Outro;
            SongSettings k; k.fromVar (j.toVar());
            CHECK (k.part == Arrange::Outro, U ("la parte no se guarda en el proyecto"));
        }
    }

    // ---- Fase 2 #32: Enviar a FL (mapa por nombre, pasos, deshacer y script del piano roll)
    {
        using Engine::Clip;
        const std::vector<FlSend::Channel> chans { { 0, "Kick 909" }, { 1, "Clap" }, { 2, "Open HH" }, { 3, "Closed hat" }, { 4, "Serum Bass" }, { 5, "Lead screech" } };
        CHECK (FlSend::propose ("kick", chans, {}) == 0 && FlSend::propose ("clap", chans, {}) == 1, U ("enviar: kick y clap por nombre"));
        CHECK (FlSend::propose ("hat", chans, {}) == 3, U ("enviar: el hat cerrado no va al open"));
        CHECK (FlSend::propose ("bajo", chans, {}) == 4 && FlSend::propose ("lead", chans, {}) == 5, U ("enviar: bajo y lead por nombre"));
        CHECK (FlSend::propose ("kick", chans, { 0 }) == -1 && FlSend::propose ("tom", chans, {}) == -1, U ("enviar: sin canal libre o sin nombre parecido, no se propone"));
        CHECK (FlSend::labelFor ("kick+clap") == "Kick + Clap" && FlSend::isDrumPiece ("kick+clap") && ! FlSend::isDrumPiece ("bajo"), U ("enviar: piezas juntas"));

        Clip kick; kick.track = "kick"; kick.ppq = 96; kick.bars = 2;
        kick.notes = { { 0, 24, 36, 110 }, { 96, 24, 36, 100 }, { 384, 24, 36, 90 } };
        std::map<int, int> steps; int total = 0;
        CHECK (FlSend::toSteps (kick, steps, total) && total == 32 && steps.size() == 3 && steps[4] == 100 && steps[16] == 90, U ("enviar: kick a pasos de 1/16"));
        Clip roll = kick; roll.notes.push_back ({ 8, 8, 36, 80 });
        CHECK (! FlSend::toSteps (roll, steps, total), U ("enviar: un redoble fuera de 1/16 va al piano roll"));
        Clip riser = kick; riser.track = "riser";
        CHECK (! FlSend::toSteps (riser, steps, total), U ("enviar: el riser va al piano roll"));

        FlSend::toSteps (kick, steps, total);
        std::vector<int> before ((size_t) total, 0);
        before[0] = 1; before[8] = 1;   // había pasos en 1 y 9
        const auto calls = FlSend::stepCalls (7, 2, before, steps, total);
        // apaga el 8, enciende 4 y 16 (el 0 ya estaba), y luego 3 velocities en el pattern 2
        CHECK (calls.size() == 6 && calls[0] == "call channels.setGridBit 7 8 0" && calls[1] == "call channels.setGridBit 7 4 1"
               && calls[3].startsWith ("call channels.setStepParameterByIndex 7 2 0 1 110"), U ("enviar: solo cambia lo necesario y la velocity va después"));
        const auto undo = FlSend::undoStepCalls (7, before, steps);
        CHECK (undo.size() == 3 && undo.contains ("call channels.setGridBit 7 8 1") && undo.contains ("call channels.setGridBit 7 16 0")
               && ! undo.contains ("call channels.setGridBit 7 0 0"), U ("enviar: deshacer vuelve a lo de antes"));
        const auto all = FlSend::stepCalls (7, 2, {}, steps, 4);
        CHECK (all.contains ("call channels.setGridBit 7 1 0") && all.contains ("call channels.setGridBit 7 0 1"), U ("enviar: sin lectura previa se apaga todo antes"));
        const auto b = FlSend::batch (calls, 4);
        CHECK (b.size() == 2 && b[0].startsWith ("multi call ") && b[0].contains (" | "), U ("enviar: órdenes en grupos pequeños"));
        CHECK (FlSend::parseBits ("1\n0\n!TypeError: x\n1") == std::vector<int> ({ 1, 0, 0, 1 }), U ("enviar: leer los pasos de FL"));

        Clip bass; bass.track = "bajo"; bass.ppq = 96; bass.bars = 1; bass.notes = { { 0, 48, 40, 127 } };
        const auto py = FlSend::sendScript (bass, false, juce::File ("/tmp/rai_antes.json"), juce::File ("/tmp/rai_hecho.txt"), 0);
        CHECK (py.contains ("(0, 48, 40, 1") && py.contains ("ENVIO = 0\n") && py.contains ("clearNotes(True)") && py.contains ("json.dump"), U ("enviar: script del piano roll"));
        const auto pyDrum = FlSend::sendScript (kick, true, juce::File ("/tmp/a.json"), juce::File ("/tmp/b.txt"), 3);
        CHECK (pyDrum.contains ("(96, 24, 60,") && ! pyDrum.contains (", 36,"), U ("enviar: las piezas van en C5 en su canal"));
        CHECK (FlSend::restoreScript (juce::File ("/tmp/a.json"), juce::File ("/tmp/b.txt"), 1).contains ("json.load"), U ("enviar: script de deshacer"));
        if (auto pyexe = juce::File ("/usr/bin/python3"); pyexe.existsAsFile())
        {
            // Que los dos scripts sean Python válido (se compilan, sin ejecutarlos: flpianoroll solo existe en FL).
            auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("rai_envio_test.py");
            for (auto& code : { py, FlSend::restoreScript (juce::File ("/tmp/a.json"), juce::File ("/tmp/b.txt"), 1) })
            {
                tmp.replaceWithText (code);
                juce::ChildProcess cp;
                cp.start (juce::StringArray { pyexe.getFullPathName(), "-c", "import sys; compile(open(sys.argv[1]).read(), 'x', 'exec')", tmp.getFullPathName() });
                const auto out = cp.readAllProcessOutput();
                CHECK (cp.getExitCode() == 0, U ("enviar: el script es Python válido ") + out);
            }
            tmp.deleteFile();
        }
    }

    // ---- Fase 2 #31: compose, slice, isStepGrid y diff
    {
        using Engine::Clip; using Engine::ClipNote;
        auto mk = [] (int bars, std::initializer_list<ClipNote> notes) { Clip c; c.track = "bajo"; c.bars = bars; c.notes = notes; return c; };
        const Clip cur = mk (2, { { 0, 96, 36, 100 }, { 600, 100, 40, 90 } });            // termina en 700 -> compás 2 (384..767)
        const Clip inc = mk (1, { { 0, 48, 50, 80 }, { 192, 48, 52, 80 } });
        Compose::SendOp op;
        CHECK (Compose::compose (cur, inc, op).notes == inc.notes, "compose sustituir");
        op.mode = Compose::Mode::After;
        auto a = Compose::compose (cur, inc, op);
        CHECK (a.notes.size() == 4 && a.notes[2].tick == 768 && a.bars == 3, "compose detrás: al siguiente compás");
        op.toPhrase = true;
        a = Compose::compose (cur, inc, op);
        CHECK (a.notes[2].tick == 1536 && a.bars == 5, "compose detrás: a la frase de 4 compases");
        op.mode = Compose::Mode::Before; op.toPhrase = false;
        a = Compose::compose (cur, inc, op);
        CHECK (a.notes.size() == 4 && a.notes[0].tick == 0 && a.notes[2].tick == 384 && a.notes[3].tick == 984 && a.bars == 3, "compose delante");
        op.mode = Compose::Mode::At; op.bar = 2; op.replaceSpan = true;
        Clip wide = mk (2, { { 300, 200, 36, 100 }, { 400, 10, 38, 100 } });                // la primera entra sonando al compás 2; la segunda empieza dentro
        a = Compose::compose (wide, inc, op);
        CHECK (a.notes.size() == 3 && a.notes[0].length == 84 && a.notes[1].tick == 384, "compose en el compás 2 sustituyendo el tramo");
        CHECK (Compose::compose (Clip(), inc, Compose::SendOp { Compose::Mode::After }).notes == inc.notes, "compose detrás en canal vacío = sustituir");

        Compose::SliceOp so; so.size = "1/4"; so.kind = Compose::SliceKind::Reorder; so.pattern = "2-1";
        const Clip two = mk (1, { { 0, 24, 36, 100 }, { 96, 24, 38, 100 }, { 192, 24, 40, 100 }, { 288, 24, 42, 100 } });
        auto sl = Compose::slice (two, so);
        CHECK (sl.notes.size() == 4 && sl.notes[0].pitch == 38 && sl.notes[1].pitch == 36 && sl.notes[2].pitch == 42, "slice reordenar 2-1");
        so.pattern = "inverso"; sl = Compose::slice (two, so);
        CHECK (sl.notes[0].pitch == 42 && sl.notes[3].pitch == 36, "slice inverso");
        so.pattern = "azar"; so.seed = 7;
        const auto r1 = Compose::slice (two, so), r2 = Compose::slice (two, so);
        CHECK (r1.notes == r2.notes && r1.notes.size() == 4, "slice azar con la misma semilla");
        so.kind = Compose::SliceKind::Gaps; so.pattern = "1-0";
        sl = Compose::slice (two, so);
        CHECK (sl.notes.size() == 2 && sl.notes[1].pitch == 40, "slice huecos");
        so.kind = Compose::SliceKind::Stutter; so.repeats = 4;
        sl = Compose::slice (mk (1, { { 0, 24, 36, 100 } }), so);
        CHECK (sl.notes.size() == 4 && sl.notes[1].tick == 24 && sl.notes[3].velocity < sl.notes[0].velocity, "slice stutter x4");
        so.kind = Compose::SliceKind::Gate; so.size = "1/1";
        sl = Compose::slice (mk (1, { { 0, 96, 36, 100 } }), so);
        CHECK (sl.notes.size() == 4 && sl.notes[3].velocity < sl.notes[0].velocity, "slice gate en semicorcheas");
        so.kind = Compose::SliceKind::Reverse; so.size = "1/4";
        sl = Compose::slice (mk (1, { { 0, 24, 36, 100 }, { 48, 24, 38, 100 } }), so);
        CHECK (sl.notes.size() == 2 && sl.notes[0].tick == 24 && sl.notes[1].tick == 72, "slice reverse");
        so.kind = Compose::SliceKind::Double;
        sl = Compose::slice (mk (1, { { 0, 24, 36, 100 } }), so);
        CHECK (sl.notes.size() == 2 && sl.notes[1].tick == 48 && sl.notes[0].length == 12, "slice doble tiempo");
        so.kind = Compose::SliceKind::Half;
        sl = Compose::slice (mk (1, { { 0, 24, 36, 100 }, { 60, 24, 38, 100 } }), so);
        CHECK (sl.notes.size() == 1 && sl.notes[0].length == 48, "slice medio tiempo");
        so.kind = Compose::SliceKind::Reorder; so.pattern = "1-2"; so.size = "1/2";
        const Clip held = mk (1, { { 0, 384, 36, 100 } });                                   // una nota larga atraviesa los cortes
        CHECK (Compose::slice (held, so).notes.size() == 1, "slice sin re-atacar: la nota queda en su trozo");
        so.reattack = true;
        CHECK (Compose::slice (held, so).notes.size() == 2, "slice con re-atacar: la nota vuelve a sonar");
        CHECK (Compose::pieces (held, so).size() == 2, "slice: trozos por separado");
        Compose::SliceOp bad; bad.size = "1/3";
        CHECK (Compose::slice (two, bad).notes == two.notes, "slice con tamaño inválido devuelve el original");
        CHECK (Compose::sliceLabel (so).contains ("1/2"), "slice: etiqueta con el tamaño");

        CHECK (Compose::isStepGrid (mk (1, { { 0, 24, 36, 100 }, { 24, 24, 38, 100 } })), "isStepGrid: en rejilla");
        CHECK (! Compose::isStepGrid (mk (1, { { 5, 24, 36, 100 } })), "isStepGrid: microtiempo");
        CHECK (! Compose::isStepGrid (mk (1, { { 0, 24, 36, 100 }, { 0, 10, 36, 90 } })), "isStepGrid: dos notas iguales en un paso");
        const auto df = Compose::diff (two, mk (1, { { 0, 24, 36, 100 }, { 96, 12, 38, 100 }, { 192, 24, 41, 100 } }));
        CHECK (df.added.size() == 1 && df.removed.size() == 2 && df.changed.size() == 1 && ! df.same(), "diff: añadida, quitadas y cambiada");
        CHECK (Compose::diff (two, two).same(), "diff de un clip consigo mismo");

        // Reproducible: con toClips de una variación real, trocear todas las pistas con la misma semilla mantiene su número de compases.
        SongSettings ss; ss.bars = 4;
        const auto clips = Engine::toClips (Engine::generate (ss, 1, 42).front());
        Compose::SliceOp ao; ao.size = "1/4"; ao.pattern = "azar"; ao.seed = 11;
        const auto cut = Compose::sliceAll (clips, ao);
        CHECK (cut.size() == clips.size(), "sliceAll: una pista por pista");
        for (size_t i = 0; i < cut.size(); ++i)
            CHECK (cut[i].bars == clips[i].bars && cut[i].track == clips[i].track, "sliceAll conserva compases y nombre");
    }

    // ---- Fase 2 #34: la progresión automática depende del género
    {
        std::set<juce::String> distinct;
        for (auto& g : Style::genres())
        {
            if (g.profile.name == "Libre") continue;
            SongSettings s; s.style = g.profile.name; s.bars = 8;
            juce::Random rng (31337);
            const auto p = RuleGenerator::progressionFor (s, rng);
            CHECK (! p.empty(), "progresión vacía en " << g.profile.name);
            distinct.insert (Theory::toText (p));
            CHECK (! g.minorProgs.empty() && ! g.majorProgs.empty(), "género sin progresiones propias: " << g.profile.name);
        }
        CHECK (distinct.size() >= 8, "progresión: con la misma semilla solo " << (int) distinct.size() << " distintas entre géneros");
    }

    // ---- Fase 2 #34: densidad y octava propias del género
    {
        SongSettings s; s.style = "Boom Bap"; s.bars = 4;
        auto rowOf = [] (const std::vector<Engine::TraceRow>& rows, const juce::String& track, const juce::String& setting) -> const Engine::TraceRow*
        {
            for (auto& r : rows) if (r.track == track && r.setting == setting) return &r;
            return nullptr;
        };
        const auto v = Engine::generate (s, 1, 77).front();
        const auto rows = Engine::explain (s, v);
        const auto* dens = rowOf (rows, "Bajo", "Densidad");
        CHECK (dens != nullptr && dens->value == "40 %" && dens->origin == Engine::Origin::style, "Boom Bap: densidad del bajo propia del género");
        SongSettings own = s; own.instruments[(size_t) Instrument::Bass].density = 0.8f;
        const auto rows2 = Engine::explain (own, Engine::generate (own, 1, 77).front());
        const auto* d2 = rowOf (rows2, "Bajo", "Densidad");
        CHECK (d2 != nullptr && d2->value == "80 %" && d2->origin == Engine::Origin::user, "lo que el usuario puso no se pisa");
        SongSettings locked = s; locked.instruments[(size_t) Instrument::Bass].locked = true;
        Style::applyLevels (locked);
        CHECK (locked.instruments[(size_t) Instrument::Bass].density == 0.5f, "una pista fijada no cambia de densidad");
    }

    // ---- Fase 2 #34: la emoción toca el swing y el open hat
    {
        SongSettings s; s.style = "Techno"; s.bars = 4;
        s.mood = "Groovy";
        const auto groovy = Engine::generate (s, 1, 5).front();
        s.mood = "Agresivo";
        const auto hard = Engine::generate (s, 1, 5).front();
        CHECK (groovy.swing > hard.swing + 0.05f, "emoción Groovy da más swing que Agresivo (" << groovy.swing << " / " << hard.swing << ")");
        s.mood = U ("Eufórico");
        s.instruments[(size_t) Instrument::Drums].enabled = true;
        s.pieces[(size_t) DrumMap::indexForNote (46)].enabled = true;
        const auto rowsE = Engine::explain (s, Engine::generate (s, 1, 5).front());
        bool found = false;
        for (auto& r : rowsE) if (r.track == "Open hat" && r.setting == U ("Más/Posición")) { found = true; CHECK (r.value == "A contratiempo", "Eufórico: open hat a contratiempo (" << r.value << ")"); }
        CHECK (found, "traza: fila de posición del open hat");
    }

    // ---- Fase 2 #34: tabla aprobada (tipo de acorde, voces del pad, registro del lead)
    {
        auto valueOf = [] (const juce::String& style, const juce::String& track, const juce::String& setting)
        {
            for (auto& r : Engine::styleTable (style)) if (r.track == track && r.setting == setting) return r.value;
            return juce::String ("(sin fila)");
        };
        CHECK (valueOf ("Boom Bap", "Acordes", U ("Más/Tipo de acorde")) == U ("Séptima"), "Boom Bap: acordes con séptima");
        CHECK (valueOf ("Lo-fi", "Acordes", U ("Más/Tipo de acorde")) == "Novena", "Lo-fi: acordes con novena");
        CHECK (valueOf ("Gabber 90s", "Acordes", "Voicing") == "Quinta (power chord)", "Gabber 90s: acordes en quintas");
        CHECK (valueOf ("Melodic techno", "Pad", U ("Más/Voces")) == "5", "Melodic techno: pad a 5 voces");
        CHECK (valueOf ("Hardstyle", "Lead", U ("Más/Registro")) == "Agudo", "Hardstyle: lead agudo");
        CHECK (valueOf ("Boom Bap", "Lead", U ("Más/Registro")) == "Como se elige arriba", "Boom Bap: el registro del lead sigue el menú (" << valueOf ("Boom Bap", "Lead", U ("Más/Registro")) << ")");
        SongSettings hs; hs.style = "Hardstyle";
        SongSettings mid; mid.style = "Hardstyle"; mid.instruments[(size_t) Instrument::Lead].extra[4] = 2;   // Medio puesto a mano
        CHECK (hs.rangeFor (Instrument::Lead).first > mid.rangeFor (Instrument::Lead).first, "registro agudo sube el rango del lead; lo puesto a mano manda");
        SongSettings g16; g16.style = "Reggaeton";
        CHECK (RhythmOptions::effectiveRhythm (g16, Instrument::Lead, -1, RGrouping) == 15, "Reggaeton: lead con dembow");
        g16.stepsPerBar = 8;
        CHECK (RhythmOptions::effectiveRhythm (g16, Instrument::Lead, -1, RGrouping) == 0, "con otra rejilla las figuras del género no se aplican");
    }

    std::cout << (failures == 0 ? "TODO OK" : juce::String (failures) + " fallos") << std::endl;
    return failures == 0 ? 0 : 1;
}
