#include "Description.h"
#include "Rhythm.h"
#include "Mood.h"
#include "Arrange.h"

namespace Description
{
namespace
{
    // Lista de textos en UTF-8 (con tildes).
    juce::StringArray utf8List (std::initializer_list<const char*> items)
    {
        juce::StringArray a;
        for (auto* i : items) a.add (juce::String::fromUTF8 (i));
        return a;
    }

    // Marcadores de destino que se resuelven al aplicar.
    constexpr int kAll = -2;        // todas las pistas (melódicas y percusión)
    constexpr int kMain = -3;       // la pista melódica principal encendida (lead, synth, pluck, bajo, acordes, pad)
    constexpr int kAllPieces = -2;  // con instrument 0: todas las piezas de percusión

    // Máscaras de lo que acepta cada palabra clave.
    constexpr int bit (Instrument t) { return 1 << (int) t; }
    constexpr int kPieces = 1 << 8;
    constexpr int kMelodic = bit (Instrument::Bass) | bit (Instrument::Chords) | bit (Instrument::Pad) | bit (Instrument::Lead)
                           | bit (Instrument::Pluck) | bit (Instrument::Synth);
    constexpr int kAny = kMelodic | kPieces;

    juce::String norm (const juce::String& in)
    {
        auto s = in.toLowerCase();
        static const char* const from[] = { "á", "é", "í", "ó", "ú", "ü", "ñ", "à", "è", "ì", "ò", "ù", "º", "ª" };
        static const char* const to[]   = { "a", "e", "i", "o", "u", "u", "n", "a", "e", "i", "o", "u", "", "" };
        for (size_t i = 0; i < sizeof (from) / sizeof (from[0]); ++i) s = s.replace (juce::String::fromUTF8 (from[i]), to[i]);
        // Signos que separan palabras (se conservan # + / : para notas, agrupaciones y polirritmos).
        juce::String out;
        for (auto c : s)
            out << ((juce::CharacterFunctions::isLetterOrDigit (c) || c == '#' || c == '+' || c == '/' || c == ':' || c == '-') ? c : (juce::juce_wchar) ' ');
        // Frases de varias palabras que se tratan como una.
        static const char* const joins[][2] = {
            { "hi hat", "hihat" }, { "hi-hat", "hihat" }, { "open hat", "openhat" }, { "hat abierto", "openhat" },
            { "charles abierto", "openhat" }, { "pregunta y respuesta", "preguntarespuesta" }, { "pregunta-respuesta", "preguntarespuesta" },
            { "call and response", "preguntarespuesta" }, { "cuatro al suelo", "cuatroalsuelo" }, { "four on the floor", "cuatroalsuelo" },
            { "old school", "oldschool" }, { "drum and bass", "dnb" }, { "drum & bass", "dnb" }, { "build up", "buildup" },
            { "build-up", "buildup" }, { "half time", "mediotiempo" }, { "medio tiempo", "mediotiempo" }, { "double time", "dobletiempo" },
            { "doble tiempo", "dobletiempo" }, { "power chord", "powerchord" }, { "power chords", "powerchord" },
            { "deja hueco al kick", "evitakick" }, { "evita el kick", "evitakick" }, { "evitar el kick", "evitakick" },
            { "entre kicks", "evitakick" }, { "entre los kicks", "evitakick" },
        };
        out = " " + out + " ";
        for (auto& j : joins) out = out.replace (juce::String (" ") + j[0] + " ", juce::String (" ") + j[1] + " ");
        while (out.contains ("  ")) out = out.replace ("  ", " ");
        return out;
    }

    struct Word { const char* text; int instrument; const char* piece; };
    const std::vector<Word>& instrumentWords()
    {
        static const std::vector<Word> w {
            { "bajo", 1, nullptr }, { "bass", 1, nullptr }, { "sub", 1, nullptr }, { "bajos", 1, nullptr },
            { "lead", 4, nullptr }, { "leads", 4, nullptr }, { "melodia", 4, nullptr }, { "melodias", 4, nullptr },
            { "pad", 3, nullptr }, { "pads", 3, nullptr }, { "colchon", 3, nullptr },
            { "acordes", 2, nullptr }, { "acorde", 2, nullptr }, { "chords", 2, nullptr }, { "piano", 2, nullptr },
            { "pluck", 5, nullptr }, { "plucks", 5, nullptr }, { "placa", 5, nullptr },
            { "synth", 6, nullptr }, { "sinte", 6, nullptr }, { "sintetizador", 6, nullptr }, { "hoover", 6, nullptr },
            { "hoovers", 6, nullptr }, { "pito", 6, nullptr }, { "pitos", 6, nullptr }, { "screech", 6, nullptr }, { "screeches", 6, nullptr },
            { "bateria", 0, "" }, { "percusion", 0, "" }, { "drums", 0, "" },
            { "kick", 0, "kick" }, { "kicks", 0, "kick" }, { "bombo", 0, "kick" }, { "bombos", 0, "kick" },
            { "snare", 0, "snare" }, { "caja", 0, "snare" }, { "cajas", 0, "snare" }, { "redoblante", 0, "snare" },
            { "clap", 0, "clap" }, { "claps", 0, "clap" }, { "palmas", 0, "clap" }, { "palmada", 0, "clap" },
            { "openhat", 0, "open_hat" },
            { "hat", 0, "hat" }, { "hats", 0, "hat" }, { "hihat", 0, "hat" }, { "hihats", 0, "hat" }, { "charles", 0, "hat" },
            { "shaker", 0, "shaker" }, { "shakers", 0, "shaker" }, { "tom", 0, "tom" }, { "toms", 0, "tom" },
            { "crash", 0, "cymbal" }, { "platillo", 0, "cymbal" }, { "platillos", 0, "cymbal" }, { "cymbal", 0, "cymbal" },
            { "riser", 0, "riser" }, { "risers", 0, "riser" }, { "hit", 0, "hit" }, { "hits", 0, "hit" }, { "perc", 0, "hit" },
        };
        return w;
    }

    int pieceIndex (const char* id)
    {
        for (size_t i = 0; i < DrumMap::all().size(); ++i)
            if (juce::String (DrumMap::all()[i].id) == id) return (int) i;
        return -1;
    }

    Target targetOf (const Word& w)
    {
        if (w.piece == nullptr) return { w.instrument, -1 };
        if (juce::String (w.piece).isEmpty()) return { 0, kAllPieces };
        return { 0, pieceIndex (w.piece) };
    }

    bool accepts (const Target& t, int mask)
    {
        if (t.instrument == 0) return (mask & kPieces) != 0;
        return (mask & (1 << t.instrument)) != 0;
    }

    juce::String targetName (const Target& t)
    {
        if (t.instrument == kAll) return "Todo";
        if (t.instrument == kMain) return U ("Melodía principal");
        if (t.instrument == 0)
            return t.piece >= 0 ? DrumMap::all()[(size_t) t.piece].label : U ("Percusión");
        return infoFor ((Instrument) t.instrument).label;
    }

    int groupingValue (const char* prefix)
    {
        const auto& values = RhythmOptions::common()[(size_t) RGrouping].values;
        for (int i = 1; i < values.size(); ++i)
            if (values[i].startsWithIgnoreCase (juce::String::fromUTF8 (prefix))) return i;
        return 0;
    }

    struct Clause
    {
        juce::String text;               // " palabras normalizadas "
        std::vector<Target> mentions;
        std::vector<Intent>* out = nullptr;

        // Busca la primera frase que aparezca y la borra del texto (para no contarla dos veces).
        bool take (std::initializer_list<const char*> phrases, juce::String& matched)
        {
            for (auto* p : phrases)
            {
                const juce::String needle = juce::String (" ") + p + " ";
                if (text.contains (needle))
                {
                    matched = p;
                    text = text.replace (needle, " ");
                    return true;
                }
            }
            return false;
        }
        bool take (std::initializer_list<const char*> phrases) { juce::String m; return take (phrases, m); }

        std::vector<Target> targets (int mask, std::vector<Target> defaults) const
        {
            std::vector<Target> r;
            for (auto& m : mentions) if (accepts (m, mask)) r.push_back (m);
            return r.empty() ? defaults : r;
        }

        void add (Intent i)
        {
            if (i.label.isEmpty())
            {
                juce::StringArray names;
                for (auto& t : i.targets) names.addIfNotAlreadyThere (targetName (t));
                i.label = names.joinIntoString (", ") + ": " + i.words;
            }
            if (i.key.isEmpty()) i.key = i.label;
            for (auto& o : *out) if (o.key == i.key) return;
            out->push_back (std::move (i));
        }

        void option (Kind kind, int field, int value, int mask, std::vector<Target> defaults, const juce::String& words)
        {
            Intent i;
            i.kind = kind;
            i.field = field;
            i.value = value;
            i.targets = targets (mask, std::move (defaults));
            i.words = words;
            add (std::move (i));
        }
    };

    std::vector<Target> one (Instrument t) { return { Target { (int) t, -1 } }; }
    std::vector<Target> piece (const char* id) { return { Target { 0, pieceIndex (id) } }; }
    std::vector<Target> mainTrack() { return { Target { kMain, -1 } }; }
    std::vector<Target> everything() { return { Target { kAll, -1 } }; }

    // Tonalidad: "en fa# menor", "la menor", "Am", "F#m", "do mayor".
    bool findKey (const juce::String& text, int& root, int& scale, juce::String& words)
    {
        static const std::pair<const char*, int> names[] = { { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "sol", 7 }, { "la", 9 }, { "si", 11 } };
        auto tokens = juce::StringArray::fromTokens (text, " ", "");
        tokens.removeEmptyStrings();
        for (int i = 0; i < tokens.size(); ++i)
        {
            auto t = tokens[i];
            int pc = -1;
            juce::String acc;
            for (auto& n : names)
                if (t == n.first || t == juce::String (n.first) + "#" || t == juce::String (n.first) + "b") { pc = n.second; acc = t.substring ((int) strlen (n.first)); }
            if (pc >= 0)
            {
                int next = i + 1;
                if (tokens[next] == "sostenido") { acc = "#"; ++next; }
                else if (tokens[next] == "bemol") { acc = "b"; ++next; }
                const auto q = tokens[next];
                if (q == "menor" || q == "mayor" || q == "minor" || q == "major")
                {
                    root = (pc + (acc == "#" ? 1 : acc == "b" ? 11 : 0)) % 12;
                    scale = (q == "menor" || q == "minor") ? 1 : 0;
                    words = t + (acc.isNotEmpty() && ! t.endsWith (acc) ? acc : juce::String()) + " " + q;
                    return true;
                }
                continue;
            }
            // Notación inglesa: Am, F#m, Bbm, C (mayor solo con "major").
            if (t.length() >= 2 && t.length() <= 3 && juce::String ("abcdefg").containsChar (t[0]) && t.endsWithChar ('m'))
            {
                const juce::String mid = t.substring (1, t.length() - 1);
                if (mid.isNotEmpty() && mid != "#" && mid != "b") continue;
                static const int pcs[] = { 9, 11, 0, 2, 4, 5, 7 };
                root = (pcs[t[0] - 'a'] + (mid == "#" ? 1 : mid == "b" ? 11 : 0)) % 12;
                scale = 1;
                words = t;
                return true;
            }
        }
        return false;
    }

    int wordNumber (const juce::String& w)
    {
        if (w.containsOnly ("0123456789")) return w.getIntValue();
        static const std::pair<const char*, int> n[] = { { "un", 1 }, { "uno", 1 }, { "dos", 2 }, { "cuatro", 4 }, { "ocho", 8 } };
        for (auto& p : n) if (w == p.first) return p.second;
        return 0;
    }

    void parseClause (Clause& c)
    {
        juce::String m;
        auto& out = *c.out;
        const std::vector<Target> drumsAll { Target { 0, kAllPieces } };

        // --- Pistas que se encienden o apagan: "sin bajo", "con pad", "añade hoovers".
        {
            auto tokens = juce::StringArray::fromTokens (c.text, " ", "");
            tokens.removeEmptyStrings();
            for (int i = 0; i + 1 < tokens.size(); ++i)
            {
                const auto w = tokens[i];
                const bool off = w == "sin" || w == "without" || w == "quita" || w == "quitar";
                const bool on = w == "con" || w == "anade" || w == "anadir" || w == "mete" || w == "pon" || w == "with" || w == "+";
                if (! off && ! on) continue;
                for (auto& iw : instrumentWords())
                    if (tokens[i + 1] == iw.text)
                    {
                        Intent in;
                        in.kind = off ? Kind::TrackOff : Kind::TrackOn;
                        in.targets = { targetOf (iw) };
                        in.words = w + " " + tokens[i + 1];
                        in.label = (off ? U ("Sin ") : U ("Con ")) + targetName (in.targets.front()).toLowerCase();
                        c.add (in);
                        if (off) c.text = c.text.replace (" " + w + " " + tokens[i + 1] + " ", " ");   // "sin bajo" no es destino de nada
                        break;
                    }
            }
        }

        // --- Pistas nombradas en la frase (destino de lo demás).
        {
            auto tokens = juce::StringArray::fromTokens (c.text, " ", "");
            for (auto& t : tokens)
                for (auto& iw : instrumentWords())
                    if (t == iw.text)
                    {
                        const auto tg = targetOf (iw);
                        bool dup = false;
                        for (auto& x : c.mentions) dup |= x.instrument == tg.instrument && x.piece == tg.piece;
                        if (! dup) c.mentions.push_back (tg);
                    }
        }

        // --- Emoción.
        {
            struct Syn { const char* mood; std::initializer_list<const char*> words; };
            static const Syn syn[] = {
                { "Oscuro", { "oscuro", "oscura", "dark", "tenebroso", "siniestro", "sombrio", "sombria" } },
                { "Agresivo", { "agresivo", "agresiva", "brutal", "canero", "canera", "salvaje", "aggressive", "violento" } },
                { "Eufórico", { "euforico", "euforica", "euphoric", "subidon", "euphoria" } },
                { "Épico", { "epico", "epica", "epic", "cinematografico", "heroico", "himno" } },
                { "Melancólico", { "melancolico", "melancolica", "triste", "sad", "emotivo", "emotiva" } },
                { "Alegre", { "alegre", "feliz", "happy", "animado", "animada", "divertido" } },
                { "Hipnótico", { "hipnotico", "hipnotica", "hypnotic", "trance" } },
                { "Industrial", { "industrial", "metalico", "frio", "fria" } },
                { "Nostálgico", { "nostalgico", "nostalgica", "remember", "retro", "oldschool" } },
                { "Chill", { "chill", "relajado", "relajada", "tranquilo", "tranquila", "calmado", "relax" } },
                { "Sensual", { "sensual", "sexy", "seductor" } },
                { "Festivo", { "festivo", "festiva", "fiesta", "party", "fiestero" } },
                { "Tenso", { "tenso", "tensa", "tension", "suspense", "inquietante" } },
                { "Soñador", { "sonador", "sonadora", "dreamy", "etereo", "eterea", "atmosferico", "atmosferica", "ambiental" } },
                { "Groovy", { "groovy", "funky", "bailable", "groove" } },
                { "Profundo", { "profundo", "profunda", "deep" } },
                { "Romántico", { "romantico", "romantica", "amor" } },
                { "Psicodélico", { "psicodelico", "psicodelica", "psy", "lisergico" } },
                { "Crudo", { "crudo", "cruda", "raw", "rawstyle" } },
                { "Rave 90s", { "rave", "ravero", "90s", "noventero", "makina" } },
            };
            for (auto& s : syn)
                if (c.take (s.words, m))
                {
                    bool already = false;
                    for (auto& o : out) already |= o.kind == Kind::Mood;
                    if (already) continue;   // solo manda la primera emoción
                    Intent i;
                    i.kind = Kind::Mood;
                    i.text = U (s.mood);
                    i.words = m;
                    i.key = "emocion";
                    i.label = U ("Emoción: ") + i.text;
                    c.add (i);
                }
        }
        // --- Parte de la canción ("intro", "drop", "tema entero"...). "build-up" y "break" ya son de la caja y del ritmo.
        {
            struct PartWords { std::initializer_list<const char*> words; int part; };
            static const PartWords partWords[] = {
                { { "tema entero", "tema completo", "cancion entera", "cancion completa" }, Arrange::Song },
                { { "intro" }, Arrange::Intro }, { { "outro" }, Arrange::Outro }, { { "drop" }, Arrange::Drop },
                { { "breakdown" }, Arrange::Break },
            };
            for (auto& pw : partWords)
                if (c.take (pw.words, m))
                {
                    bool already = false;
                    for (auto& o : out) already |= o.kind == Kind::Part;
                    if (already) continue;   // solo manda la primera parte
                    Intent i; i.kind = Kind::Part; i.value = pw.part; i.words = m; i.key = "parte";
                    i.label = U ("Parte: ") + Arrange::name (pw.part); c.add (i);
                }
        }
        if (c.take ({ "energico", "energica", "potencia maxima", "a tope" }, m))
        {
            Intent i; i.kind = Kind::Energy; i.value = 4; i.words = m; i.key = "energia"; i.label = U ("Energía máxima"); c.add (i);
        }

        // --- Tempo, compases, tonalidad y escala.
        {
            auto tokens = juce::StringArray::fromTokens (c.text, " ", "");
            tokens.removeEmptyStrings();
            for (int i = 0; i < tokens.size(); ++i)
            {
                const auto t = tokens[i];
                int bpm = 0;
                if (t.endsWith ("bpm") && t.length() > 3) bpm = t.dropLastCharacters (3).getIntValue();
                else if (tokens[i + 1] == "bpm") bpm = t.getIntValue();
                else if ((t == "tempo" || t == "a") && tokens[i + 1].containsOnly ("0123456789") && tokens[i + 2] == "bpm") bpm = tokens[i + 1].getIntValue();
                else if (t == "tempo" && tokens[i + 1].containsOnly ("0123456789")) bpm = tokens[i + 1].getIntValue();
                if (bpm >= 50 && bpm <= 300)
                {
                    Intent in; in.kind = Kind::Tempo; in.number = bpm; in.words = juce::String (bpm) + " bpm"; in.key = "tempo";
                    in.label = "Tempo " + juce::String (bpm); c.add (in);
                }
                if ((tokens[i + 1] == "compases" || tokens[i + 1] == "compas" || tokens[i + 1] == "bars") && wordNumber (t) > 0)
                {
                    const int want = wordNumber (t);
                    int bars = 1;
                    for (int b : { 1, 2, 4, 8, 16, 32 }) if (b <= want) bars = b;
                    Intent in; in.kind = Kind::Bars; in.number = bars; in.words = t + " " + tokens[i + 1]; in.key = "compases";
                    in.label = juce::String (bars) + (bars == 1 ? U (" compás") : U (" compases")); c.add (in);
                }
            }
            int root = 0, scale = 0;
            juce::String w;
            if (findKey (c.text, root, scale, w))
            {
                Intent in; in.kind = Kind::Key; in.value = root; in.number = scale; in.words = w; in.key = "tonalidad";
                Theory::Key k; k.root = root; k.scale = scale;
                in.label = k.toString(); in.label = in.label.substring (0, 1).toUpperCase() + in.label.substring (1);
                c.add (in);
                c.text = c.text.replace (" " + w + " ", " ");
            }
            struct Sc { std::initializer_list<const char*> words; const char* name; };
            static const Sc scales[] = {
                { { "frigia", "frigio", "phrygian" }, "Frigia" }, { { "dorica", "dorico", "dorian" }, "Dórica" },
                { { "menor armonica", "armonica", "harmonic minor" }, "Menor armónica" }, { { "lidia", "lidio", "lydian" }, "Lidia" },
                { { "mixolidia", "mixolidio", "mixolydian" }, "Mixolidia" },
                { { "pentatonica menor", "pentatonica" }, "Pentatónica menor" }, { { "pentatonica mayor" }, "Pentatónica mayor" },
            };
            for (auto& s : scales)
                if (c.take (s.words, m))
                {
                    const int idx = Theory::scaleNames().indexOf (U (s.name));
                    if (idx < 0) continue;
                    Intent in; in.kind = Kind::Scale; in.value = idx; in.words = m; in.key = "escala";
                    in.label = "Escala " + U (s.name).toLowerCase(); c.add (in);
                }
        }

        const int bass = bit (Instrument::Bass);
        const int lead = bit (Instrument::Lead);

        // --- Bajo.
        struct Move { std::initializer_list<const char*> words; int value; };
        static const Move moves[] = {
            { { "rodante", "rolling", "rodando" }, 5 }, { { "rumble" }, 7 }, { { "caminante", "walking" }, 3 },
            { { "raices", "raiz", "roots" }, 1 }, { { "reverse" }, 10 },
        };
        for (auto& mv : moves)
            if (c.take (mv.words, m)) c.option (Kind::OptionB, 0, mv.value, bass, one (Instrument::Bass), m);
        if (c.take ({ "808" }, m)) c.option (Kind::OptionB, 0, 6, bass, one (Instrument::Bass), m);
        if (c.take ({ "octavas", "octava" }, m))
        {
            if (c.targets (lead, {}).empty()) c.option (Kind::OptionB, 0, 2, bass, one (Instrument::Bass), m);
            else c.option (Kind::Extra, 1, 4, lead, one (Instrument::Lead), m);
        }
        if (c.take ({ "arpegiado", "arpegiada", "arpegios", "arpegio", "arpegiados" }, m))
        {
            for (auto& t : c.targets (bass | bit (Instrument::Chords) | bit (Instrument::Pluck), { Target { 5, -1 }, Target { 2, -1 } }))
            {
                if (t.instrument == 1) c.option (Kind::OptionB, 0, 8, bass, one (Instrument::Bass), m);
                if (t.instrument == 2) c.option (Kind::OptionB, 0, 3, bit (Instrument::Chords), one (Instrument::Chords), m);
                if (t.instrument == 5) c.option (Kind::OptionA, 0, 1, bit (Instrument::Pluck), one (Instrument::Pluck), m);
            }
        }
        if (c.take ({ "pedal" }, m))
        {
            if (! c.targets (bit (Instrument::Pad), {}).empty()) c.option (Kind::Extra, 1, 2, bit (Instrument::Pad), one (Instrument::Pad), m);
            else c.option (Kind::Extra, 4, 2, bass, one (Instrument::Bass), m);
        }
        if (c.take ({ "acid", "303", "acido", "acida" }, m))
        {
            if (! c.targets (bit (Instrument::Synth), {}).empty()) c.option (Kind::Extra, 0, 4, bit (Instrument::Synth), one (Instrument::Synth), m);
            else c.option (Kind::Extra, 1, 2, bass, one (Instrument::Bass), m);
        }
        if (c.take ({ "glide", "glides", "slide", "slides", "portamento", "deslizado", "deslizando" }, m)) c.option (Kind::Extra, 0, 3, bass, one (Instrument::Bass), m);
        if (c.take ({ "evitakick" }, m)) c.option (Kind::Extra, 2, 2, bass, one (Instrument::Bass), "deja hueco al kick");
        if (c.take ({ "contratiempo", "offbeat", "off-beat" }, m))
        {
            for (auto& t : c.targets (kAny, one (Instrument::Bass)))
            {
                if (t.instrument == 1) c.option (Kind::OptionB, 0, 4, bass, one (Instrument::Bass), m);
                else
                {
                    Intent in; in.kind = Kind::Rhythm; in.field = RPosition; in.value = 2; in.targets = { t }; in.words = m; c.add (in);
                }
            }
        }

        // --- Duración de las notas.
        if (c.take ({ "notas largas", "largas", "largos", "largo", "sostenido", "sostenidos", "sostenidas", "legato" }, m))
            for (auto& t : c.targets (bass | bit (Instrument::Chords) | bit (Instrument::Pluck), one (Instrument::Bass)))
            {
                if (t.instrument == 1) c.option (Kind::OptionA, 0, 2, bass, one (Instrument::Bass), m);
                if (t.instrument == 2) c.option (Kind::OptionB, 0, 1, bit (Instrument::Chords), one (Instrument::Chords), m);
                if (t.instrument == 5) c.option (Kind::Extra, 1, 5, bit (Instrument::Pluck), one (Instrument::Pluck), m);
            }
        if (c.take ({ "notas cortas", "cortas", "cortos", "corto", "staccato", "picado", "picadas" }, m))
            for (auto& t : c.targets (bass | bit (Instrument::Chords) | bit (Instrument::Pluck), { Target { 1, -1 }, Target { 2, -1 }, Target { 5, -1 } }))
            {
                if (t.instrument == 1) c.option (Kind::OptionA, 0, 1, bass, one (Instrument::Bass), m);
                if (t.instrument == 2) c.option (Kind::OptionB, 0, 2, bit (Instrument::Chords), one (Instrument::Chords), m);
                if (t.instrument == 5) c.option (Kind::Extra, 1, 3, bit (Instrument::Pluck), one (Instrument::Pluck), m);
            }

        // --- Lead: estilo, contorno, forma, registro.
        if (c.take ({ "melodico", "melodica", "cantable", "pegadizo", "pegadiza" }, m)) c.option (Kind::OptionB, 0, 1, lead, one (Instrument::Lead), m);
        if (c.take ({ "ritmico", "ritmica" }, m))
        {
            if (! c.targets (bit (Instrument::Pluck), {}).empty()) c.option (Kind::OptionA, 0, 2, bit (Instrument::Pluck), one (Instrument::Pluck), m);
            else c.option (Kind::OptionB, 0, 2, lead, one (Instrument::Lead), m);
        }
        if (c.take ({ "espaciado", "espaciada", "con aire", "pocas notas" }, m)) c.option (Kind::OptionB, 0, 3, lead, one (Instrument::Lead), m);
        if (c.take ({ "ascendente", "sube", "subiendo", "hacia arriba" }, m)) c.option (Kind::Extra, 0, 2, lead, one (Instrument::Lead), m);
        if (c.take ({ "descendente", "bajando", "cae", "cayendo", "hacia abajo" }, m)) c.option (Kind::Extra, 0, 3, lead, one (Instrument::Lead), m);
        if (c.take ({ "en ola", "ondulante", "ola" }, m)) c.option (Kind::Extra, 0, 4, lead, one (Instrument::Lead), m);
        if (c.take ({ "saltos", "saltarin", "saltarina" }, m)) c.option (Kind::Extra, 0, 5, lead, one (Instrument::Lead), m);
        if (c.take ({ "por grados", "por pasos" }, m)) c.option (Kind::Extra, 1, 2, lead, one (Instrument::Lead), m);
        if (c.take ({ "preguntarespuesta" }, m)) c.option (Kind::Extra, 2, 4, lead, one (Instrument::Lead), "pregunta y respuesta");
        if (c.take ({ "aaab" }, m)) c.option (Kind::Extra, 2, 2, lead, one (Instrument::Lead), m);
        if (c.take ({ "abab" }, m)) c.option (Kind::Extra, 2, 3, lead, one (Instrument::Lead), m);
        if (c.take ({ "agudo", "aguda", "agudos" }, m))
        {
            Intent in; in.kind = Kind::Octave; in.number = 1; in.targets = c.targets (kMelodic, one (Instrument::Lead)); in.words = m; c.add (in);
        }
        if (c.take ({ "grave", "graves" }, m))
        {
            Intent in; in.kind = Kind::Octave; in.number = -1; in.targets = c.targets (kMelodic, one (Instrument::Bass)); in.words = m; c.add (in);
        }

        // --- Synth y acordes.
        if (c.take ({ "hoover", "hoovers" }, m)) c.option (Kind::Extra, 0, 2, bit (Instrument::Synth), one (Instrument::Synth), m);
        if (c.take ({ "pito", "pitos" }, m)) c.option (Kind::OptionA, 0, 4, bit (Instrument::Synth), one (Instrument::Synth), m);
        if (c.take ({ "riff", "riffs" }, m)) c.option (Kind::OptionA, 0, 1, bit (Instrument::Synth), one (Instrument::Synth), m);
        if (c.take ({ "stab", "stabs" }, m))
        {
            if (! c.targets (bit (Instrument::Synth), {}).empty()) c.option (Kind::OptionA, 0, 2, bit (Instrument::Synth), one (Instrument::Synth), m);
            else c.option (Kind::OptionB, 0, 2, bit (Instrument::Chords), one (Instrument::Chords), m);
        }
        if (c.take ({ "septimas", "septima", "jazzy", "jazz" }, m)) c.option (Kind::OptionA, 0, 1, bit (Instrument::Chords), one (Instrument::Chords), m);
        if (c.take ({ "novenas", "novena" }, m)) c.option (Kind::OptionA, 0, 2, bit (Instrument::Chords), one (Instrument::Chords), m);
        if (c.take ({ "powerchord", "quintas" }, m)) c.option (Kind::Extra, 0, 2, bit (Instrument::Chords), one (Instrument::Chords), m);
        if (c.take ({ "sus2" }, m)) c.option (Kind::Extra, 0, 3, bit (Instrument::Chords), one (Instrument::Chords), m);
        if (c.take ({ "sus4", "sus" }, m)) c.option (Kind::Extra, 0, 4, bit (Instrument::Chords), one (Instrument::Chords), m);

        // --- Percusión.
        if (c.take ({ "cuatroalsuelo", "4x4" }, m)) c.option (Kind::Extra, 0, 2, 0, piece ("kick"), "cuatro al suelo");
        if (c.take ({ "buildup", "subida", "redoble de caja" }, m))
            c.option (Kind::Extra, 2, 2, 0, { Target { 0, pieceIndex ("snare") }, Target { 0, pieceIndex ("clap") } }, "build-up");
        if (c.take ({ "rolls de hat", "rolls", "roll" }, m)) c.option (Kind::Extra, 0, 3, 0, piece ("hat"), m);
        if (c.take ({ "redobles", "redoble", "ratchets", "ratchet" }, m)) c.option (Kind::Rhythm, RRatchet, 4, kAny, piece ("snare"), m);
        if (c.take ({ "muchas fantasmas", "muchos fantasmas" }, m)) c.option (Kind::Rhythm, RGhosts, 3, kAny, { Target { 0, pieceIndex ("snare") }, Target { 0, pieceIndex ("hat") } }, m);
        if (c.take ({ "fantasmas", "fantasma", "ghost", "ghosts", "notas fantasma" }, m)) c.option (Kind::Rhythm, RGhosts, 2, kAny, { Target { 0, pieceIndex ("snare") }, Target { 0, pieceIndex ("hat") } }, m);
        if (c.take ({ "flam", "flams" }, m))
        {
            bool clap = false;
            for (auto& t : c.mentions) clap |= t.instrument == 0 && t.piece == pieceIndex ("clap");
            c.option (Kind::Extra, 1, 2, 0, piece (clap ? "clap" : "snare"), m);
        }

        // --- Ritmo: agrupaciones, figuras, tresillos.
        struct Grp { std::initializer_list<const char*> words; const char* name; };
        static const Grp groups[] = {
            { { "galope inverso" }, "Galope inverso" }, { { "galope", "galopante", "gallop" }, "Galope (" },
            { { "3+3+3+3+2+2" }, "3+3+3+3+2+2" }, { { "3+3+3+3+4" }, "3+3+3+3+4" }, { { "3+3+2", "tresillo cubano" }, "3+3+2" },
            { { "2+3+3" }, "2+3+3" }, { { "3+2+3" }, "3+2+3" }, { { "dembow", "habanera" }, "Dembow" },
            { { "clave 2-3" }, "Clave son 2-3" }, { { "clave rumba", "rumba" }, "Clave rumba" }, { { "clave" }, "Clave son 3-2" },
            { { "bossa", "bossa nova" }, "Bossa" }, { { "cinquillo" }, "Cinquillo" }, { { "charleston" }, "Charleston" },
            { { "breakbeat", "break", "roto" }, "Breakbeat" }, { { "mediotiempo" }, "Medio tiempo" }, { { "dobletiempo" }, "Doble tiempo" },
            { { "shuffle" }, "Shuffle" }, { { "hemiola" }, "Hemiola" }, { { "polirritmo", "3:2" }, "Polirritmo" },
            { { "sincopado", "sincopada", "sincopa", "sincopas", "syncopated" }, "Síncopa" },
            { { "anticipado", "anticipada", "anticipacion" }, "Anticipación" },
        };
        for (auto& g : groups)
            if (c.take (g.words, m))
            {
                const int v = groupingValue (g.name);
                if (v > 0) c.option (Kind::Rhythm, RGrouping, v, kAny, mainTrack(), m);
            }
        {
            const bool hatsMentioned = ! c.targets (kPieces, {}).empty();
            if (c.take ({ "tresillos de negra", "tresillo de negra" }, m)) c.option (Kind::Rhythm, RTriplet, 3, kAny, mainTrack(), m);
            else if (c.take ({ "tresillos de semicorchea", "tresillo de semicorchea" }, m)) c.option (Kind::Rhythm, RTriplet, 5, kAny, mainTrack(), m);
            else if (c.take ({ "tresillos de corchea", "tresillo de corchea", "tresillos", "tresillo", "triplets", "triplet" }, m))
                c.option (Kind::Rhythm, RTriplet, hatsMentioned ? 5 : 4, kAny, mainTrack(), m);
        }
        struct Fig { std::initializer_list<const char*> words; int value; };
        static const Fig figs[] = { { { "semicorcheas", "semicorchea" }, 5 }, { { "corcheas", "corchea" }, 4 }, { { "negras", "negra" }, 3 },
                                    { { "fusas", "fusa" }, 6 }, { { "blancas", "blanca" }, 2 } };
        for (auto& f : figs)
            if (c.take (f.words, m)) c.option (Kind::Rhythm, RFigure, f.value, kAny, mainTrack(), m);
        if (c.take ({ "puntillo", "dotted" }, m)) c.option (Kind::Rhythm, RDotted, 4, kAny, mainTrack(), m);

        // --- Todas las pistas: dinámica, humanizar, frase, densidad, swing.
        if (c.take ({ "fuerte", "fuertes", "potente", "duro", "dura", "contundente" }, m)) c.option (Kind::Rhythm, RDynamics, 5, kAny, everything(), m);
        if (c.take ({ "suave", "suaves", "flojo", "delicado", "delicada" }, m)) c.option (Kind::Rhythm, RDynamics, 3, kAny, everything(), m);
        if (c.take ({ "creciente", "crescendo" }, m)) c.option (Kind::Rhythm, RDynamics, 6, kAny, everything(), m);
        if (c.take ({ "decreciente", "diminuendo" }, m)) c.option (Kind::Rhythm, RDynamics, 7, kAny, everything(), m);
        if (c.take ({ "acentos", "acentuado", "acentuada" }, m)) c.option (Kind::Rhythm, RAccent, 2, kAny, everything(), m);
        if (c.take ({ "muy humano", "muy humanizado" }, m)) c.option (Kind::Rhythm, RHumanize, 3, kAny, everything(), m);
        if (c.take ({ "humano", "humanizado", "humanizada", "suelto", "organico", "natural" }, m)) c.option (Kind::Rhythm, RHumanize, 2, kAny, everything(), m);
        if (c.take ({ "robotico", "cuantizado", "exacto", "maquina", "mecanico" }, m)) c.option (Kind::Rhythm, RHumanize, 1, kAny, everything(), m);
        if (c.take ({ "repetitivo", "repetitiva", "repite" }, m)) c.option (Kind::Rhythm, RPhrase, 2, kAny, mainTrack(), m);
        if (c.take ({ "variado", "variada", "cambiante" }, m)) c.option (Kind::Rhythm, RPhrase, 7, kAny, mainTrack(), m);

        struct Dens { std::initializer_list<const char*> words; double amount; };
        static const Dens dens[] = {
            { { "muy denso", "muy densa", "muy lleno", "a saco" }, 0.3 },
            { { "denso", "densa", "lleno", "llena", "cargado", "cargada", "muchas notas", "intenso", "intensa", "busy" }, 0.2 },
            { { "minimalista", "minimal", "sencillo", "sencilla", "simple", "vacio", "vacia", "ligero", "ligera", "sparse" }, -0.2 },
        };
        for (auto& d : dens)
            if (c.take (d.words, m))
            {
                Intent in; in.kind = Kind::Density; in.number = d.amount; in.targets = c.targets (kAny, everything()); in.words = m;
                juce::StringArray names;
                for (auto& t : in.targets) names.addIfNotAlreadyThere (targetName (t).toLowerCase());
                in.label = (d.amount > 0 ? U ("Más denso") : U ("Menos denso")) + (names.contains ("todo") ? juce::String() : " (" + names.joinIntoString (", ") + ")");
                c.add (in);
            }
        if (c.take ({ "sin swing", "recto", "cuadrado" }, m)) { Intent in; in.kind = Kind::Swing; in.value = 0; in.words = m; in.key = "swing"; in.label = "Sin swing"; c.add (in); }
        if (c.take ({ "mucho swing", "swingueado" }, m)) { Intent in; in.kind = Kind::Swing; in.value = 2; in.words = m; in.key = "swing"; in.label = "Swing marcado"; c.add (in); }
        if (c.take ({ "swing" }, m)) { Intent in; in.kind = Kind::Swing; in.value = 1; in.words = m; in.key = "swing"; in.label = "Swing ligero"; c.add (in); }
    }

    // Destinos concretos (resuelve "todo", "principal" y "toda la percusión").
    std::vector<Target> concrete (const std::vector<Target>& in, const SongSettings& s)
    {
        std::vector<Target> r;
        auto push = [&r] (Target t) { for (auto& x : r) if (x.instrument == t.instrument && x.piece == t.piece) return; r.push_back (t); };
        for (auto& t : in)
        {
            if (t.instrument == kAll)
            {
                for (int i = 1; i < kNumInstruments; ++i) push ({ i, -1 });
                for (int p = 0; p < DrumMap::kNumPieces; ++p) push ({ 0, p });
            }
            else if (t.instrument == kMain)
            {
                static const Instrument order[] = { Instrument::Lead, Instrument::Synth, Instrument::Pluck, Instrument::Bass, Instrument::Chords, Instrument::Pad };
                bool found = false;
                for (auto o : order)
                    if (s.instruments[(size_t) o].enabled) { push ({ (int) o, -1 }); found = true; break; }
                if (! found) push ({ (int) Instrument::Lead, -1 });
            }
            else if (t.instrument == 0 && t.piece == kAllPieces)
            {
                for (int p = 0; p < DrumMap::kNumPieces; ++p) push ({ 0, p });
            }
            else if (t.instrument >= 0 && (t.instrument > 0 || t.piece >= 0)) push (t);
        }
        return r;
    }

    bool listHasGenre (const juce::StringArray& list) { return list.size() > 0 && list[0] == U ("Según género"); }

    // Aplica (o comprueba, si dry) una opción a un destino. Devuelve true si cambia algo.
    bool applyOption (const Intent& in, const Target& t, SongSettings& s, bool dry)
    {
        const bool isPiece = t.instrument == 0;
        if (isPiece && ! juce::isPositiveAndBelow (t.piece, DrumMap::kNumPieces)) return false;
        auto& rhythm = isPiece ? s.pieces[(size_t) t.piece].rhythm : s.instruments[(size_t) t.instrument].rhythm;
        auto& extra = isPiece ? s.pieces[(size_t) t.piece].extra : s.instruments[(size_t) t.instrument].extra;
        switch (in.kind)
        {
            case Kind::Rhythm:
            {
                if (! juce::isPositiveAndBelow (in.field, kNumRhythmOptions)) return false;
                if (rhythm[(size_t) in.field] != 0) return false;
                if (! dry) rhythm[(size_t) in.field] = in.value;
                return true;
            }
            case Kind::Extra:
            {
                const auto& list = isPiece ? RhythmOptions::extrasForPiece (t.piece) : RhythmOptions::extrasForInstrument ((Instrument) t.instrument);
                if (! juce::isPositiveAndBelow (in.field, (int) list.size()) || ! juce::isPositiveAndBelow (in.value, list[(size_t) in.field].values.size())) return false;
                if (extra[(size_t) in.field] != 0) return false;
                if (! dry) extra[(size_t) in.field] = in.value;
                return true;
            }
            case Kind::OptionA: case Kind::OptionB:
            {
                if (isPiece) return false;
                auto& cfg = s.instruments[(size_t) t.instrument];
                const auto& info = infoFor ((Instrument) t.instrument);
                const auto& list = in.kind == Kind::OptionA ? info.optionA : info.optionB;
                int& v = in.kind == Kind::OptionA ? cfg.optionA : cfg.optionB;
                if (! juce::isPositiveAndBelow (in.value, list.size())) return false;
                if (listHasGenre (list) && v != 0) return false;   // elegido a mano: manda
                if (v == in.value) return false;
                if (! dry) v = in.value;
                return true;
            }
            case Kind::Density:
            {
                float& d = isPiece ? s.pieces[(size_t) t.piece].density : s.instruments[(size_t) t.instrument].density;
                if (! dry) d = juce::jlimit (0.05f, 1.0f, d + (float) in.number);
                return true;
            }
            case Kind::Octave:
            {
                if (isPiece) return false;
                int& o = s.instruments[(size_t) t.instrument].octave;
                const int nv = juce::jlimit (-2, 2, o + (int) in.number);
                if (nv == o) return false;
                if (! dry) o = nv;
                return true;
            }
            default: return false;
        }
    }

    bool applyIntent (const Intent& in, SongSettings& s, bool dry)
    {
        switch (in.kind)
        {
            case Kind::Mood:
                // La emoción elegida arriba manda; "Al azar" no es una elección: la descripción gana.
                if (s.mood.isNotEmpty() && s.mood != Mood::randomName() && s.mood != in.text) return false;
                if (! dry) s.mood = in.text;
                return true;
            case Kind::Energy:
                if (s.energy != 0) return false;
                if (! dry) s.energy = in.value;
                return true;
            case Kind::Swing:
            {
                // 0 sin swing, 1 ligero (el del género + 8 %), 2 marcado (el del género + 18 %).
                const float g = genreSwing (s.style);
                const int want = in.value == 0 ? 0 : nearestSwing (in.value == 1 ? juce::jmax (0.08f, g + 0.08f) : juce::jmax (0.16f, g + 0.18f));
                if (s.swing == want) return false;
                if (! dry) s.swing = want;
                return true;
            }
            case Kind::Tempo:
                if (std::abs (s.bpm - in.number) < 0.5) return false;
                if (! dry) s.bpm = in.number;
                return true;
            case Kind::Part:
                if (s.part == in.value) return false;
                if (! dry) s.part = in.value;
                return true;
            case Kind::Bars:
                if (s.bars == (int) in.number) return false;
                if (! dry) s.bars = (int) in.number;
                return true;
            case Kind::Key:
                if (s.key.root == in.value && s.key.scale == (int) in.number) return false;
                if (! dry) { s.key.root = in.value; s.key.scale = (int) in.number; }
                return true;
            case Kind::Scale:
                if (s.key.scale == in.value) return false;
                if (! dry) s.key.scale = in.value;
                return true;
            case Kind::TrackOn: case Kind::TrackOff:
            {
                const bool on = in.kind == Kind::TrackOn;
                bool changed = false;
                for (auto& t : concrete (in.targets, s))
                {
                    bool& e = t.instrument == 0 ? s.pieces[(size_t) t.piece].enabled : s.instruments[(size_t) t.instrument].enabled;
                    // "con percusión" no enciende todas las piezas: solo las del género.
                    if (on && t.instrument == 0 && in.targets.front().piece == kAllPieces && ! genreUses (s.style, Instrument::Drums, t.piece)) continue;
                    if (e != on) { changed = true; if (! dry) e = on; }
                }
                return changed;
            }
            default:
            {
                bool any = false;
                for (auto& t : concrete (in.targets, s)) any |= applyOption (in, t, s, dry);
                return any;
            }
        }
    }
}

std::vector<Intent> parse (const juce::String& text)
{
    std::vector<Intent> out;
    if (text.trim().isEmpty()) return out;
    // Frases: comas, puntos, "y", "pero"... (los signos se separan antes de normalizar, que los quita).
    juce::StringArray pieces;
    pieces.addTokens (text, ",;.!?\n", "");
    for (auto& piece : pieces)
    {
        auto n = norm (piece);
        for (auto* sep : { " y ", " pero ", " and ", " ademas ", " tambien " }) n = n.replace (sep, " | ");
        juce::StringArray clauses;
        clauses.addTokens (n, "|", "");
        for (auto& cl : clauses)
        {
            if (cl.trim().isEmpty()) continue;
            Clause c;
            c.text = " " + cl.trim() + " ";
            c.out = &out;
            parseClause (c);
        }
    }
    return out;
}

std::vector<Intent> active (const SongSettings& s)
{
    auto all = parse (s.description);
    std::vector<Intent> r;
    for (auto& i : all) if (! s.descriptionOff.contains (i.key)) r.push_back (i);
    return r;
}

juce::StringArray applyGlobals (SongSettings& s)
{
    juce::StringArray changed;
    for (auto& i : active (s))
        if (i.global() && applyIntent (i, s, false)) changed.add (i.label);
    return changed;
}

void applyToCopy (SongSettings& s)
{
    for (auto& i : active (s))
        if (! i.global()) applyIntent (i, s, false);
}

bool isEffective (const Intent& i, const SongSettings& s)
{
    SongSettings copy = s;
    return applyIntent (i, copy, true);
}

juce::String summary (const SongSettings& s)
{
    juce::StringArray parts;
    for (auto& i : active (s)) parts.add (i.label);
    if (parts.isEmpty()) return {};
    return U ("Entendido: ") + parts.joinIntoString (", ");
}

juce::StringArray examples()
{
    return { U ("oscuro, bajo rodante, lead descendente"),
             U ("eufórico a 150 bpm en fa menor, pregunta y respuesta"),
             U ("hipnótico y minimal, sin pad, hats con tresillos"),
             U ("agresivo, kick con redobles, hoovers, 3+3+2"),
             U ("nostálgico, acordes con séptimas, muy humano, swing"),
             U ("épico, 8 compases, lead agudo en galope, build-up") };
}

juce::StringArray vocabulary()
{
    juce::StringArray v;
    for (auto& m : Mood::all()) v.add (m.name.toLowerCase());
    v.addArray (utf8List ({ "bajo rodante", "rumble", "caminante", "808", "reverse bass", "glide", "acid", "nota pedal", "deja hueco al kick",
                  "contratiempo", "notas largas", "notas cortas", "staccato", "melódico", "rítmico", "espaciado", "ascendente",
                  "descendente", "en ola", "saltos", "pregunta y respuesta", "AAAB", "ABAB", "agudo", "grave", "hoovers", "pito",
                  "riff", "stabs", "séptimas", "novenas", "power chord", "sus2", "sus4", "cuatro al suelo", "build-up", "rolls de hat",
                  "redobles", "fantasmas", "flam", "galope", "galope inverso", "3+3+2", "3+3+3+3+2+2", "dembow", "clave", "bossa",
                  "cinquillo", "breakbeat", "medio tiempo", "doble tiempo", "shuffle", "hemiola", "polirritmo", "síncopa",
                  "anticipado", "tresillos", "semicorcheas", "corcheas", "negras", "fusas", "puntillo", "fuerte", "suave",
                  "creciente", "decreciente", "acentos", "humano", "muy humano", "robótico", "repetitivo", "variado", "denso",
                  "muy denso", "minimal", "swing", "mucho swing", "sin swing", "intro", "drop", "breakdown", "outro", "tema entero", "enérgico", "frigia", "dórica", "menor armónica",
                  "sin bajo", "con pad", "con hoovers", "150 bpm", "8 compases", "en la menor" }));
    return v;
}

juce::String plain (const juce::String& s) { return norm (s).trim(); }

juce::StringArray suggestions (const juce::String& text, int count)
{
    juce::StringArray out;
    // La palabra (o palabras tras la última coma) que se está escribiendo.
    auto tail = text.fromLastOccurrenceOf (",", false, false).trimStart();
    if (text.endsWithChar (' ') || text.endsWithChar (',')) return out;
    const auto lastWord = tail.fromLastOccurrenceOf (" ", false, false);
    if (lastWord.length() < 2) return out;
    const auto plainTail = norm (tail).trim();
    const auto plainWord = norm (lastWord).trim();
    for (auto& v : vocabulary())
    {
        const auto pv = norm (v).trim();
        // Completa la frase entera (p. ej. "bajo ro" -> "bajo rodante") o la última palabra.
        if ((pv.startsWith (plainTail) && pv != plainTail) || (pv.startsWith (plainWord) && pv != plainWord && ! pv.contains (" ")))
            out.addIfNotAlreadyThere (v);
        if (out.size() >= count) break;
    }
    return out;
}

std::vector<std::pair<juce::String, juce::StringArray>> vocabularyGroups()
{
    juce::StringArray moods;
    for (auto& m : Mood::all()) moods.add (m.name.toLowerCase());
    return {
        { U ("Emoción"), moods },
        { "Bajo", utf8List ({ "bajo rodante", "rumble", "bajo caminante", "808", "reverse bass", "bajo con glide", "acid 303", "nota pedal",
                    "deja hueco al kick", "bajo a contratiempo", "bajo en octavas", "notas largas", "notas cortas" }) },
        { "Lead y synth", utf8List ({ "lead melódico", "lead rítmico", "lead espaciado", "ascendente", "descendente", "en ola", "saltos",
                            "pregunta y respuesta", "AAAB", "ABAB", "lead agudo", "hoovers", "pito", "riff", "stabs" }) },
        { "Acordes y pad", utf8List ({ "acordes con séptimas", "novenas", "power chord", "sus2", "sus4", "acordes arpegiados", "pad con nota pedal" }) },
        { "Ritmo", utf8List ({ "galope", "galope inverso", "3+3+2", "3+3+3+3+2+2", "dembow", "clave", "bossa", "cinquillo", "breakbeat",
                     "medio tiempo", "doble tiempo", "shuffle", "hemiola", "polirritmo", "síncopa", "anticipado", "tresillos",
                     "semicorcheas", "corcheas", "puntillo" }) },
        { U ("Percusión"), utf8List ({ "cuatro al suelo", "kick con redobles", "build-up", "rolls de hat", "fantasmas", "flam", "swing",
                             "mucho swing", "sin swing" }) },
        { "Todo", utf8List ({ "denso", "muy denso", "minimal", "fuerte", "suave", "creciente", "decreciente", "acentos", "humano", "muy humano",
                    "robótico", "repetitivo", "variado", "enérgico" }) },
        { "Parte", utf8List ({ "intro", "drop", "breakdown", "outro", "tema entero" }) },
        { "Ajustes", utf8List ({ "150 bpm", "8 compases", "16 compases", "en la menor", "en fa# menor", "frigia", "dórica", "menor armónica", "sin pad",
                       "con hoovers", "sin bajo" }) },
    };
}
}
