#include "Rhythm.h"
#include <algorithm>
#include <cmath>
#include <map>

// ============================================================================= Listas de opciones

namespace
{
    const char* const kGenre = "Según género";

    juce::StringArray list (std::initializer_list<const char*> items)
    {
        juce::StringArray a;
        a.add (U (kGenre));
        for (auto* i : items) a.add (U (i));
        return a;
    }

    // Agrupaciones: ciclo (en unidades) y golpes dentro del ciclo. unit16 = se piensan en semicorcheas.
    struct Grouping { const char* name; int cycle; std::vector<int> hits; int fixedUnit; bool restartEachBar; };

    const std::vector<Grouping>& groupings()
    {
        // fixedUnit: 0 = la unidad la da la figura (o la del instrumento); >0 = unidad propia si no se elige figura.
        static const std::vector<Grouping> g {
            { "Recto",                                         1,  { 0 },                      0,  true },
            { "Cuatro al suelo (negras)",                      1,  { 0 },                      24, true },
            { "3+3+2 (tresillo cubano)",                       8,  { 0, 3, 6 },                6,  true },
            { "3+3+3+3+2+2",                                   16, { 0, 3, 6, 9, 12, 14 },     6,  true },
            { "3+3+3+3+4",                                     16, { 0, 3, 6, 9, 12 },         6,  true },
            { "2+3+3",                                         8,  { 0, 2, 5 },                6,  true },
            { "3+2+3",                                         8,  { 0, 3, 5 },                6,  true },
            { "Galope (corchea + 2 semicorcheas)",             4,  { 0, 2, 3 },                6,  true },
            { "Galope inverso (2 semicorcheas + corchea)",     4,  { 0, 1, 2 },                6,  true },
            { "Largo-corto (corchea con puntillo + semi)",     4,  { 0, 3 },                   6,  true },
            { "Corto-largo (semi + corchea con puntillo)",     4,  { 0, 1 },                   6,  true },
            { "Contratiempo",                                  4,  { 2 },                      6,  true },
            { "Síncopa (semicorcheas débiles)",                4,  { 1, 3 },                   6,  true },
            { "Anticipación (antes de cada tiempo)",           16, { 0, 3, 7, 11, 15 },        6,  true },
            { "Dembow / habanera",                             8,  { 0, 3, 4, 6 },             6,  true },
            { "Clave son 3-2",                                 16, { 0, 3, 6, 10, 12 },        6,  true },
            { "Clave son 2-3",                                 16, { 2, 4, 8, 11, 14 },        6,  true },
            { "Clave rumba 3-2",                               16, { 0, 3, 7, 10, 12 },        6,  true },
            { "Bossa nova",                                    16, { 0, 3, 6, 10, 13 },        6,  true },
            { "Cinquillo",                                     8,  { 0, 2, 3, 5, 6 },          6,  true },
            { "Charleston",                                    16, { 0, 6 },                   6,  true },
            { "Breakbeat",                                     16, { 0, 4, 10, 12 },           6,  true },
            { "Medio tiempo",                                  16, { 0, 8 },                   6,  true },
            { "Doble tiempo",                                  2,  { 0 },                      6,  true },
            { "Shuffle (tresillo sin la nota central)",        3,  { 0, 2 },                   8,  true },
            { "Hemiola (3 contra 4)",                          3,  { 0 },                      6,  false },
            { "Polirritmo 3:2",                                1,  { 0 },                      0,  false },   // especial
        };
        return g;
    }
    constexpr int kPolyGrouping = 27;   // índice en la lista con "Según género" delante

    const int figureUnits[]  = { 0, 96, 48, 24, 12, 6, 3 };
    const int dottedUnits[]  = { 0, 0, 72, 36, 18, 9, 0 };   // 6 = largo-corto
    const int tripletUnits[] = { 0, 0, 32, 16, 8, 4, 2, 0 };  // 7 = mezcla

    int pieceIndexOf (const char* id)
    {
        for (size_t i = 0; i < DrumMap::all().size(); ++i)
            if (juce::String (DrumMap::all()[i].id) == id) return (int) i;
        return -1;
    }
}

namespace RhythmOptions
{
bool isGabber (const juce::String& style)
{
    return style.containsIgnoreCase ("gabber") || style.containsIgnoreCase ("hardcore");
}

const std::vector<Option>& common()
{
    static const std::vector<Option> o = []
    {
        juce::StringArray groupingNames;
        groupingNames.add (U (kGenre));
        for (auto& g : groupings()) groupingNames.add (U (g.name));

        std::vector<Option> v {
            { "Figura", list ({ "Redonda", "Blanca", "Negra", "Corchea", "Semicorchea", "Fusa (1/32)" }),
              U ("Valor de nota base: cada cuánto hay golpe.") },
            { "Puntillo", list ({ "No", "Blanca con puntillo", "Negra con puntillo", "Corchea con puntillo",
                                  "Semicorchea con puntillo", "Largo-corto (puntillo + complemento)" }),
              U ("Figuras con puntillo: duran una vez y media.") },
            { "Tresillos", list ({ "No", "De blanca", "De negra", "De corchea", "De semicorchea", "De fusa",
                                   "Mezcla con figuras rectas" }),
              U ("Tres golpes en el espacio de dos.") },
            { U ("Agrupación"), groupingNames, U ("Figura rítmica que se repite: galopes, 3+3+2, claves, dembow...") },
            { U ("Posición"), list ({ "Sobre el tiempo", "A contratiempo", "Retrasado 1/16", "Retrasado 1/32",
                                      "Adelantado 1/16", "Adelantado 1/32" }),
              U ("Desplaza todos los golpes.") },
            { "Redobles", list ({ "No", "Final de cada compás", "Final de cada 2 compases", "Final de frase", "Aleatorios" }),
              U ("Repeticiones rápidas (ratchets).") },
            { "Velocidad del redoble", list ({ "Semicorcheas", "Fusas", "Tresillo de semicorchea", "Tresillo de fusa", "Acelerando" }), {} },
            { "Acentos", list ({ "Sin acentos", "Sobre el tiempo", "A contratiempo", "Backbeat (2 y 4)", "Cada 3 golpes",
                                 "Cada 5 golpes", "Primer golpe del compás" }), {} },
            { U ("Dinámica"), list ({ "Como se genera", "Plana", "Suave (60-90)", "Media (80-110)", "Fuerte (100-127)",
                                      "Creciente", "Decreciente", "Ola" }),
              U ("Rango de velocity.") },
            { "Notas fantasma", list ({ "No", "Pocas", "Muchas" }), {} },
            { "Humanizar", list ({ "Nada", "Poco", "Mucho" }), U ("Velocity y microtiempo menos exactos.") },
            { "Frase", list ({ "Como se genera", "Repetir el primer compás", "Cambiar el último compás",
                               "Pregunta y respuesta", "AAAB", "ABAB", "Variar cada 4 compases" }),
              U ("Cómo se repiten los compases.") },
        };
        jassert ((int) v.size() == kNumRhythmOptions);
        return v;
    }();
    return o;
}

const std::vector<Option>& extrasForInstrument (Instrument t)
{
    static const std::vector<Option> none;
    static const std::vector<Option> bass {
        { "Glide", list ({ "No", "A veces", "Siempre" }), U ("Notas que se solapan para el portamento (legato) de Serum o Sylenth1.") },
        { "Acid 303", list ({ "No", "Sí" }), U ("Acentos, slides y saltos de octava al estilo 303.") },
        { "Evitar el kick", list ({ "No", "Sí" }), U ("El bajo suena en los huecos del kick.") },
        { "Saltos de octava", list ({ "Como se genera", "No", "A veces", "Siempre" }), {} },
        { "Nota pedal", list ({ "No", "Sí" }), U ("Siempre la tónica.") },
    };
    static const std::vector<Option> chords {
        { "Voicing extra", list ({ "Como se elige arriba", "Quinta (power chord)", "Sus2", "Sus4", "Clúster", "Con sexta" }), {} },
        { "Notas por acorde", list ({ "Como se elige arriba", "2", "3", "4", "5", "6" }), {} },
    };
    static const std::vector<Option> pad {
        { "Entrada", list ({ "Con el acorde", "Anticipada", "Retrasada" }), {} },
        { "Nota pedal", list ({ "No", "Sí" }), U ("Añade la tónica grave sostenida.") },
        { "Capa de octava", list ({ "No", "Arriba", "Abajo" }), {} },
    };
    static const std::vector<Option> lead {
        { "Contorno", list ({ "Libre", "Ascendente", "Descendente", "Ola", "Saltos" }), {} },
        { "Intervalos", list ({ "Libres", "Por grados", "Saltos de 3.ª y 5.ª", "Octavas" }), {} },
        { "Forma", list ({ "Libre", "AAAB", "ABAB", "Pregunta y respuesta" }), {} },
        { U ("Notas por compás"), list ({ "Libre", "2", "4", "6 (tresillos)", "8", "12 (tresillos)", "16" }), {} },
    };
    static const std::vector<Option> pluck {
        { "Arpegio", list ({ "Como se genera", "Arriba", "Abajo", "Arriba-abajo", "Aleatorio", "Acordes en bloque" }), {} },
        { "Gate", list ({ "Como se genera", "Muy corto", "Corto", "Medio", "Legato" }), U ("Duración de cada nota.") },
    };
    static const std::vector<Option> synth {
        { "Rol extra", list ({ "Como se elige arriba", "Hoover", "Riff de una nota", "Acid", "Stab de rave" }), {} },
    };
    switch (t)
    {
        case Instrument::Bass:   return bass;
        case Instrument::Chords: return chords;
        case Instrument::Pad:    return pad;
        case Instrument::Lead:   return lead;
        case Instrument::Pluck:  return pluck;
        case Instrument::Synth:  return synth;
        case Instrument::Drums:  break;
    }
    return none;
}

const std::vector<Option>& extrasForPiece (int pieceIndex)
{
    static const std::vector<Option> none;
    static const std::vector<Option> kick {
        { U ("Patrón"), list ({ "Como se genera", "Cuatro al suelo", "Roto (break)", "Medio tiempo", "Doble bombo", "Galope" }), {} },
        { "Afinado", list ({ "No", "Sigue la raíz del acorde", "Sigue la raíz (octava grave)" }),
          U ("Cambia la nota de cada golpe para que el kick haga melodía (sale en el .mid).") },
        { "Redoble antes del cambio", list ({ "No", "Sí" }), U ("Semicorcheas y fusas en el último tiempo de la frase.") },
    };
    static const std::vector<Option> snare {
        { U ("Posición"), list ({ "Como se genera", "2 y 4", "Solo en el 3", "En todos los tiempos" }), {} },
        { "Flam", list ({ "No", "Sí" }), {} },
        { "Build-up", list ({ "No", "Último compás", "Últimos 2 compases" }), U ("Redoble que acelera hasta el cambio.") },
    };
    static const std::vector<Option> hat {
        { "Rolls de trap", list ({ "No", "Pocos", "Muchos" }), {} },
    };
    static const std::vector<Option> openHat {
        { U ("Posición"), list ({ "Como se genera", "A contratiempo", "Al final del compás" }), {} },
    };
    static const std::vector<Option> tom {
        { "Fill al final de frase", list ({ "No", "Sí" }), {} },
    };
    static const std::vector<Option> cymbal {
        { "Crash", list ({ "Como se genera", "Cada compás", "Cada 2 compases", "Cada 4 compases", "Cada 8 compases" }), {} },
    };
    static const std::vector<Option> riser {
        { U ("Duración"), list ({ "Como se genera", "1 compás", "2 compases", "4 compases" }), {} },
        { "Termina", list ({ "Justo antes del 1", "En el último tiempo" }), {} },
    };
    if (! juce::isPositiveAndBelow (pieceIndex, DrumMap::kNumPieces)) return none;
    const juce::String id (DrumMap::all()[(size_t) pieceIndex].id);
    if (id == "kick") return kick;
    if (id == "snare" || id == "clap") return snare;
    if (id == "hat" || id == "shaker") return hat;
    if (id == "open_hat") return openHat;
    if (id == "tom") return tom;
    if (id == "cymbal") return cymbal;
    if (id == "riser") return riser;
    return none;
}

// ------------------------------------------------------------------ valores por género

namespace
{
    // Lo que hace "Según género" en cada opción común. 0 en las de ritmo = conservar lo generado.
    int genreRhythm (const juce::String& style, Instrument type, int piece, int option)
    {
        const bool gabber = isGabber (style) || style.containsIgnoreCase ("hardstyle") || style.containsIgnoreCase ("newstyle");   // toda la familia hardcore
        const juce::String id = piece >= 0 ? juce::String (DrumMap::all()[(size_t) piece].id) : juce::String();
        switch (option)
        {
            case RFigure: case RDotted: case RTriplet: case RGrouping: case RPosition: return 0;
            case RDynamics:
                if (gabber) return 5;                                                   // fuerte
                return 1;
            case RAccent:
                if (gabber && (id == "kick" || type != Instrument::Drums)) return 2;     // sobre el tiempo
                return 1;
            case RHumanize:
                if (style.containsIgnoreCase ("lo-fi") || style.containsIgnoreCase ("lofi") || style.containsIgnoreCase ("boom")
                    || style.containsIgnoreCase ("funk"))
                    return 2;
                return 1;
            case RGhosts:
                if (style.containsIgnoreCase ("funk") && id == "snare") return 2;
                return 1;
            default: return 1;
        }
    }

    int genreExtra (const juce::String& style, Instrument type, int piece, int option)
    {
        const bool gabber = isGabber (style);
        const bool hardstyle = style.containsIgnoreCase ("hardstyle") || style.containsIgnoreCase ("newstyle");   // batería de la familia
        if (type == Instrument::Drums && piece >= 0)
        {
            const juce::String id (DrumMap::all()[(size_t) piece].id);
            if (gabber || hardstyle)     // la batería de toda la familia hardcore
            {
                if (id == "kick" && option == 1) return 2;          // afinado a la raíz
                if (id == "kick" && option == 2) return 2;          // redoble antes del cambio
                if ((id == "snare" || id == "clap") && option == 2) return 2;   // build-up en el último compás
                if (id == "open_hat" && option == 0) return 2;      // a contratiempo
                if (id == "cymbal" && option == 0) return 4;        // crash cada 4 compases
            }
            return 1;
        }
        if (gabber)
        {
            if (type == Instrument::Bass && option == 2) return 2;      // evitar el kick
            if (type == Instrument::Chords && option == 0) return 2;    // quinta
            if (type == Instrument::Lead && option == 2) return 2;      // AAAB
            if (type == Instrument::Pluck && option == 1) return 3;     // gate corto
            if (type == Instrument::Synth && option == 0) return 2;     // hoover
        }
        if (hardstyle)
        {
            if (type == Instrument::Bass && option == 2) return 2;      // el reverse bass no pisa el kick
            if (type == Instrument::Lead && option == 2) return 4;      // pregunta y respuesta (euphoric)
            if (type == Instrument::Pad && option == 2) return 2;       // capa de octava arriba (supersaw ancho)
        }
        if (style.containsIgnoreCase ("techno") || style.containsIgnoreCase ("house"))
            if (type == Instrument::Bass && option == 2) return 2;      // el bajo deja sitio al kick
        if (type == Instrument::Bass)
        {
            if (style.containsIgnoreCase ("acid") && option == 1) return 2;            // acid techno: 303
            if (style.containsIgnoreCase ("hard techno") && option == 3) return 2;     // rumble: sin saltos de octava
            if (style.containsIgnoreCase ("progressive") && option == 0) return 2;     // glide a veces
        }
        return 1;
    }
}

int effectiveRhythm (const SongSettings& s, Instrument type, int piece, int option)
{
    const auto& values = (type == Instrument::Drums && piece >= 0) ? s.pieces[(size_t) piece].rhythm
                                                                    : s.instruments[(size_t) type].rhythm;
    const int v = values[(size_t) option];
    return v > 0 ? v : genreRhythm (s.style, type, piece, option);
}

int effectiveExtra (const SongSettings& s, Instrument type, int piece, int option)
{
    const auto& values = (type == Instrument::Drums && piece >= 0) ? s.pieces[(size_t) piece].extra
                                                                    : s.instruments[(size_t) type].extra;
    const int v = values[(size_t) option];
    return v > 0 ? v : genreExtra (s.style, type, piece, option);
}

bool isCustomised (const RhythmValues& r, const ExtraValues& e)
{
    for (auto v : r) if (v != 0) return true;
    for (auto v : e) if (v != 0) return true;
    return false;
}

juce::String describeChanges (const RhythmValues& r, const ExtraValues& e, Instrument type, int piece)
{
    juce::StringArray parts;
    auto& c = common();
    for (int i = 0; i < kNumRhythmOptions; ++i)
        if (r[(size_t) i] > 0) parts.add (c[(size_t) i].name + " = " + c[(size_t) i].values[r[(size_t) i]]);
    auto& x = type == Instrument::Drums ? extrasForPiece (piece) : extrasForInstrument (type);
    for (size_t i = 0; i < x.size(); ++i)
        if (e[i] > 0) parts.add (x[i].name + " = " + x[i].values[e[i]]);
    return parts.joinIntoString ("; ");
}
}

// ============================================================================= Modelador

namespace RhythmShaper
{
using namespace RhythmOptions;

std::vector<Onset> buildOnsets (int figure, int dotted, int triplet, int grouping, int position,
                                int defaultUnit, int totalSteps, float density, juce::Random& rng)
{
    const Grouping* g = juce::isPositiveAndBelow (grouping - 1, (int) groupings().size()) ? &groupings()[(size_t) grouping - 1] : nullptr;
    int unit = defaultUnit;
    if (g != nullptr && g->fixedUnit > 0) unit = g->fixedUnit;
    if (figure > 0) unit = figureUnits[juce::jlimit (1, 6, figure)];
    bool longShort = false;
    if (dotted >= 2 && dotted <= 5) unit = dottedUnits[dotted];
    if (dotted == 6) longShort = true;
    const bool mixTriplets = triplet == 7;
    if (triplet >= 2 && triplet <= 6) unit = tripletUnits[triplet];
    unit = juce::jmax (1, unit);

    std::vector<int> starts;
    if (mixTriplets)
    {
        // Cada tiempo, al azar: tresillo de corchea o la figura recta.
        for (int beat = 0; beat < totalSteps; beat += kStepsPerBeat)
        {
            const int u = rng.nextBool() ? 8 : juce::jmin (unit, kStepsPerBeat);
            for (int st = beat; st < beat + kStepsPerBeat; st += u) starts.push_back (st);
        }
    }
    else if (grouping == kPolyGrouping)
    {
        const int spacing = juce::jmax (2, unit * 2 / 3);
        for (int st = 0; st < totalSteps; st += spacing) starts.push_back (st);
    }
    else
    {
        std::vector<int> hits { 0 };
        int cycle = 1;
        bool restart = true;
        if (longShort) { cycle = 4; hits = { 0, 3 }; unit = dotted == 6 && figure == 0 ? kSixteenth : unit; }
        else if (g != nullptr) { cycle = g->cycle; hits = g->hits; restart = g->restartEachBar; }

        const int period = cycle * unit;
        if (restart && period <= kStepsPerBar)
        {
            for (int bar = 0; bar < totalSteps; bar += kStepsPerBar)
                for (int c = bar; c < bar + kStepsPerBar; c += period)
                    for (auto h : hits)
                    {
                        const int st = c + h * unit;
                        if (st < bar + kStepsPerBar && st < totalSteps) starts.push_back (st);
                    }
        }
        else
            for (int c = 0; c < totalSteps; c += period)
                for (auto h : hits)
                    if (c + h * unit < totalSteps) starts.push_back (c + h * unit);
    }

    // Posición.
    int shift = 0;
    switch (position)
    {
        case 2: shift = juce::jmax (1, unit / 2); break;
        case 3: shift = kSixteenth; break;
        case 4: shift = kSixteenth / 2; break;
        case 5: shift = -kSixteenth; break;
        case 6: shift = -kSixteenth / 2; break;
        default: break;
    }
    for (auto& st : starts) st = ((st + shift) % totalSteps + totalSteps) % totalSteps;

    // Densidad: con poca se quitan golpes débiles (nunca el primero de cada compás).
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    if (density < 0.5f)
    {
        const float drop = (0.5f - density) * 1.6f;
        std::vector<int> kept;
        for (auto st : starts)
        {
            const bool strongPos = st % kStepsPerBeat == 0;
            const bool firstOfBar = std::none_of (kept.begin(), kept.end(), [st] (int k) { return k / kStepsPerBar == st / kStepsPerBar; });
            if (firstOfBar || (strongPos && rng.nextFloat() >= drop * 0.4f) || rng.nextFloat() >= drop)
                kept.push_back (st);
        }
        starts = kept;
    }

    std::vector<Onset> out;
    for (size_t i = 0; i < starts.size(); ++i)
    {
        const int next = i + 1 < starts.size() ? starts[i + 1] : totalSteps;
        out.push_back ({ starts[i], juce::jmax (1, juce::jmin (unit, next - starts[i])) });
    }
    return out;
}

namespace
{
    struct Ctx
    {
        const SongSettings& s;
        const Theory::Progression& prog;
        int total, bars;
        juce::Random& rng;
        const Track* drums;
    };

    const Theory::Chord& chordAt (const Ctx& c, int fineStep) { return Theory::chordAt (c.prog, fineStep / kSixteenth); }

    int scaleStep (int pitch, int steps, const Theory::Key& key)
    {
        int p = Theory::snapToScale (pitch, key);
        const int dir = steps > 0 ? 1 : -1;
        for (int i = 0; i < std::abs (steps); ++i) { p += dir; while (! key.contains (p)) p += dir; }
        return p;
    }

    void sortNotes (std::vector<Note>& n)
    {
        std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    }

    int defaultUnitFor (Instrument t, const juce::String& pieceId)
    {
        if (t == Instrument::Drums)
        {
            if (pieceId == "kick" || pieceId == "snare" || pieceId == "clap" || pieceId == "cymbal") return kStepsPerBeat;
            if (pieceId == "hat" || pieceId == "shaker") return kSixteenth;
            return 2 * kSixteenth;
        }
        switch (t)
        {
            case Instrument::Pad:    return kStepsPerBar;
            case Instrument::Chords: return kStepsPerBeat;
            case Instrument::Pluck:  return kSixteenth;
            default:                 return 2 * kSixteenth;
        }
    }

    // --------------------------------------------------------------- golpes nuevos

    std::vector<Note> rebuildDrum (const std::vector<Note>& old, int pitch, const std::vector<Onset>& onsets)
    {
        int vel = 100;
        if (! old.empty())
        {
            int sum = 0;
            for (auto& n : old) sum += n.velocity;
            vel = sum / (int) old.size();
        }
        std::vector<Note> out;
        for (auto& o : onsets) out.push_back ({ o.step, kSixteenth, pitch, vel });
        return out;
    }

    // Golpes nuevos con las mismas notas: cada golpe toma lo que sonaba en ese momento.
    std::vector<Note> rebuildMelodic (const std::vector<Note>& old, const std::vector<Onset>& onsets)
    {
        if (old.empty()) return {};
        std::vector<Note> out;
        for (auto& o : onsets)
        {
            int source = -1;
            for (auto& n : old)
                if (n.step <= o.step && (source < 0 || n.step > source)) source = n.step;
            if (source < 0) source = old.front().step;
            for (auto& n : old)
                if (n.step == source) out.push_back ({ o.step, o.length, n.pitch, n.velocity, 0 });
        }
        return out;
    }

    // --------------------------------------------------------------- frase

    void applyPhrase (std::vector<Note>& notes, int mode, bool drums, const Ctx& c)
    {
        if (mode <= 1 || c.bars < 2) return;
        auto barNotes = [&] (int bar)
        {
            std::vector<Note> r;
            for (auto& n : notes) if (n.step / kStepsPerBar == bar) r.push_back (n);
            return r;
        };
        // Copia un compás en otro; en los melódicos se transporta con el acorde.
        auto copyBar = [&] (std::vector<Note>& dst, const std::vector<Note>& src, int from, int to)
        {
            for (auto n : src)
            {
                const int rel = n.step - from * kStepsPerBar;
                Note m = n;
                m.step = to * kStepsPerBar + rel;
                if (! drums)
                {
                    const int shift = ((chordAt (c, m.step).root - chordAt (c, n.step).root) % 12 + 12) % 12;
                    m.pitch = n.pitch + (shift > 6 ? shift - 12 : shift);
                }
                dst.push_back (m);
            }
        };
        auto vary = [&] (std::vector<Note>& bar, int barIndex)
        {
            // Variación: el último tiempo cambia (relleno en percusión, subida a la tónica en melódicos).
            const int lastBeat = barIndex * kStepsPerBar + 3 * kStepsPerBeat;
            if (drums)
            {
                int pitch = bar.empty() ? 38 : bar.back().pitch;
                bar.erase (std::remove_if (bar.begin(), bar.end(), [&] (const Note& n) { return n.step >= lastBeat; }), bar.end());
                for (int st = lastBeat; st < lastBeat + kStepsPerBeat; st += kSixteenth)
                    bar.push_back ({ st, kSixteenth, pitch, 70 + (st - lastBeat) * 2 });
            }
            else
                for (auto& n : bar)
                    if (n.step >= lastBeat) n.pitch = scaleStep (n.pitch, 2, c.s.key);
        };

        std::vector<Note> out;
        const auto first = barNotes (0);
        for (int b = 0; b < c.bars; ++b)
        {
            std::vector<Note> bar;
            switch (mode)
            {
                case 2: copyBar (bar, first, 0, b); break;                                       // repetir el 1.º
                case 3: bar = barNotes (b); if (b == c.bars - 1) vary (bar, b); break;           // cambiar el último
                case 4: if (b % 2 == 0) bar = barNotes (b);                                       // pregunta y respuesta
                        else { copyBar (bar, barNotes (b - 1), b - 1, b); vary (bar, b); }
                        break;
                case 5: if (b % 4 == 3) bar = barNotes (b); else copyBar (bar, barNotes (b - b % 4), b - b % 4, b); break;   // AAAB
                case 6: if (b % 4 < 2) bar = barNotes (b); else copyBar (bar, barNotes (b - 2), b - 2, b); break;            // ABAB
                case 7: if (b < 4) bar = barNotes (b);                                            // variar cada 4
                        else { copyBar (bar, barNotes (b % 4), b % 4, b); if (b % 4 == 3) vary (bar, b); }
                        break;
                default: bar = barNotes (b); break;
            }
            out.insert (out.end(), bar.begin(), bar.end());
        }
        if (! out.empty()) notes = out;     // nunca deja la pista vacía (p. ej. compases impares sin notas)
    }

    // --------------------------------------------------------------- redobles, fantasmas, acentos, dinámica

    void applyRatchets (std::vector<Note>& notes, int where, int rate, bool drums, int fixedPitch, const Ctx& c)
    {
        if (where <= 1 || notes.empty()) return;
        std::vector<std::pair<int, int>> windows;   // [inicio, fin)
        const int beat = kStepsPerBeat;
        for (int b = 0; b < c.bars; ++b)
        {
            const int end = (b + 1) * kStepsPerBar;
            if (where == 2 || (where == 3 && b % 2 == 1) || (where == 4 && b == c.bars - 1)) windows.push_back ({ end - beat, end });
        }
        if (where == 5)
            for (auto& n : notes)
                if (c.rng.nextFloat() < 0.15f) windows.push_back ({ n.step, juce::jmin (c.total, n.step + 2 * kSixteenth) });

        for (auto& w : windows)
        {
            int pitch = fixedPitch;
            int vel = 90;
            if (! drums)
            {
                const Note* src = nullptr;
                for (auto& n : notes) if (n.step <= w.first && (src == nullptr || n.step > src->step)) src = &n;
                if (src == nullptr) continue;
                pitch = src->pitch; vel = src->velocity;
            }
            notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n)
                                         { return n.step >= w.first && n.step < w.second && (drums ? n.pitch == pitch : true); }),
                         notes.end());
            int st = w.first;
            while (st < w.second)
            {
                int step = 6;
                switch (rate)
                {
                    case 2: step = 3; break;
                    case 3: step = 4; break;
                    case 4: step = 2; break;
                    case 5: step = st < (w.first + w.second) / 2 ? 6 : 3; break;   // acelerando
                    default: step = 6; break;
                }
                const float ramp = (float) (st - w.first) / (float) juce::jmax (1, w.second - w.first);
                notes.push_back ({ st, juce::jmax (1, step - (drums ? 0 : 1)), pitch, juce::jlimit (30, 127, (int) (vel * (0.65f + 0.45f * ramp))) });
                st += step;
            }
        }
    }

    void applyGhosts (std::vector<Note>& notes, int amount, bool drums, int fixedPitch, const Ctx& c)
    {
        if (amount <= 1) return;
        const float p = amount == 2 ? 0.12f : 0.3f;
        std::vector<Note> extra;
        for (int st = 0; st < c.total; st += kSixteenth)
        {
            const bool busy = std::any_of (notes.begin(), notes.end(), [&] (const Note& n)
                                           { return st >= n.step && st < n.step + juce::jmax (1, drums ? kSixteenth : n.length); });
            if (busy || st % kStepsPerBeat == 0 || c.rng.nextFloat() >= p) continue;
            if (drums) extra.push_back ({ st, kSixteenth, fixedPitch, 35 + c.rng.nextInt (15) });
            else
            {
                const Note* prev = nullptr;
                for (auto& n : notes) if (n.step < st && (prev == nullptr || n.step > prev->step)) prev = &n;
                if (prev != nullptr) extra.push_back ({ st, kSixteenth / 2, prev->pitch, 40 + c.rng.nextInt (12) });
            }
        }
        notes.insert (notes.end(), extra.begin(), extra.end());
    }

    void applyAccents (std::vector<Note>& notes, int mode)
    {
        if (mode <= 1) return;
        sortNotes (notes);
        int index = -1, lastStep = -1;
        for (auto& n : notes)
        {
            if (n.step != lastStep) { ++index; lastStep = n.step; }
            bool accent = false;
            switch (mode)
            {
                case 2: accent = n.step % kStepsPerBeat == 0; break;
                case 3: accent = n.step % kStepsPerBeat == kStepsPerBeat / 2; break;
                case 4: accent = n.step % kStepsPerBar == kStepsPerBeat || n.step % kStepsPerBar == 3 * kStepsPerBeat; break;
                case 5: accent = index % 3 == 0; break;
                case 6: accent = index % 5 == 0; break;
                case 7: accent = n.step % kStepsPerBar == 0; break;
                default: break;
            }
            n.velocity = accent ? juce::jmin (127, n.velocity + 18) : juce::jmax (20, n.velocity - 10);
        }
    }

    void applyDynamics (std::vector<Note>& notes, int mode, int total)
    {
        if (mode <= 1) return;
        auto rescale = [] (int v, int lo, int hi) { return lo + (int) std::round ((v - 1) / 126.0 * (hi - lo)); };
        for (auto& n : notes)
        {
            const float pos = (float) n.step / (float) juce::jmax (1, total);
            switch (mode)
            {
                case 2: n.velocity = 100; break;
                case 3: n.velocity = rescale (n.velocity, 60, 90); break;
                case 4: n.velocity = rescale (n.velocity, 80, 110); break;
                case 5: n.velocity = rescale (n.velocity, 100, 127); break;
                case 6: n.velocity = (int) (n.velocity * (0.55f + 0.45f * pos)); break;
                case 7: n.velocity = (int) (n.velocity * (1.0f - 0.45f * pos)); break;
                case 8: n.velocity = (int) (n.velocity * (0.75f + 0.25f * std::sin ((float) n.step / kStepsPerBar * juce::MathConstants<float>::twoPi))); break;
                default: break;
            }
            n.velocity = juce::jlimit (1, 127, n.velocity);
        }
    }

    void applyHumanize (std::vector<Note>& notes, int mode, int total, juce::Random& rng)
    {
        if (mode <= 1) return;
        const int vel = mode == 2 ? 6 : 14;
        for (auto& n : notes)
        {
            n.velocity = juce::jlimit (1, 127, n.velocity + rng.nextInt (2 * vel + 1) - vel);
            if (mode == 3 && n.step % kStepsPerBeat != 0 && rng.nextFloat() < 0.5f)
                n.step = juce::jlimit (0, total - 1, n.step + (rng.nextBool() ? 1 : -1));
        }
    }

    // --------------------------------------------------------------- opciones comunes a una "voz"

    void applyCommon (std::vector<Note>& notes, Instrument type, int piece, int fixedPitch, float density, const Ctx& c)
    {
        auto r = [&] (int option) { return effectiveRhythm (c.s, type, piece, option); };
        const bool drums = type == Instrument::Drums;
        const juce::String id = piece >= 0 ? juce::String (DrumMap::all()[(size_t) piece].id) : juce::String();

        const int figure = r (RFigure), dotted = r (RDotted), triplet = r (RTriplet), grouping = r (RGrouping), position = r (RPosition);
        const bool rebuild = figure > 0 || (dotted >= 2) || (triplet >= 2) || grouping > 0 || position >= 2;
        if (rebuild && id != "riser")
        {
            auto onsets = buildOnsets (figure, dotted, triplet, grouping, position, defaultUnitFor (type, id), c.total, density, c.rng);
            notes = drums ? rebuildDrum (notes, fixedPitch, onsets) : rebuildMelodic (notes, onsets);
        }
        if (id == "riser") return;
        applyPhrase (notes, r (RPhrase), drums, c);
        applyRatchets (notes, r (RRatchet), r (RRatchetRate), drums, fixedPitch, c);
        if (id != "cymbal") applyGhosts (notes, r (RGhosts), drums, fixedPitch, c);
        applyAccents (notes, r (RAccent));
        applyDynamics (notes, r (RDynamics), c.total);
        applyHumanize (notes, r (RHumanize), c.total, c.rng);
    }

    // --------------------------------------------------------------- extras de percusión

    void applyPieceExtras (std::vector<Note>& notes, int piece, const Ctx& c)
    {
        auto x = [&] (int option) { return effectiveExtra (c.s, Instrument::Drums, piece, option); };
        const juce::String id (DrumMap::all()[(size_t) piece].id);
        const int pitch = DrumMap::all()[(size_t) piece].note;
        const int vel = notes.empty() ? 105 : notes.front().velocity;
        auto everyBar = [&] (std::initializer_list<int> stepsInBar, int v)
        {
            notes.clear();
            for (int b = 0; b < c.bars; ++b)
                for (auto st : stepsInBar) notes.push_back ({ b * kStepsPerBar + st, kSixteenth, pitch, v });
        };
        auto lastBeatRoll = [&] (int from, int to, int v)
        {
            notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.step >= from && n.step < to; }), notes.end());
            for (int st = from; st < to; st += (st < (from + to) / 2 ? 6 : 3))
                notes.push_back ({ st, 3, pitch, juce::jlimit (40, 127, v - 30 + (st - from) * 60 / juce::jmax (1, to - from)) });
        };

        if (id == "kick")
        {
            switch (x (0))
            {
                case 2: everyBar ({ 0, 24, 48, 72 }, vel); break;
                case 3: everyBar ({ 0, 60 }, vel); if (c.rng.nextBool()) for (int b = 0; b < c.bars; b += 2) notes.push_back ({ b * kStepsPerBar + 12, kSixteenth, pitch, vel - 10 }); break;
                case 4: everyBar ({ 0 }, vel); break;
                case 5: { notes.clear(); for (int st = 0; st < c.total; st += kSixteenth) notes.push_back ({ st, kSixteenth, pitch, st % kStepsPerBeat == 0 ? vel : vel - 20 }); } break;
                case 6: everyBar ({ 0, 12, 18, 24, 36, 42, 48, 60, 66, 72, 84, 90 }, vel); break;
                default: break;
            }
            if (x (2) == 2) lastBeatRoll (c.total - kStepsPerBeat, c.total, 120);
            const int tuning = x (1);
            if (tuning >= 2)
                for (auto& n : notes)
                {
                    int semis = ((chordAt (c, n.step).root - c.s.key.root) % 12 + 12) % 12;
                    if (semis > 6) semis -= 12;
                    n.tune = semis - (tuning == 3 ? 12 : 0);
                }
        }
        else if (id == "snare" || id == "clap")
        {
            switch (x (0))
            {
                case 2: everyBar ({ 24, 72 }, vel); break;
                case 3: everyBar ({ 48 }, vel); break;
                case 4: everyBar ({ 0, 24, 48, 72 }, vel); break;
                default: break;
            }
            if (x (1) == 2)
            {
                std::vector<Note> flams;
                for (auto& n : notes) if (n.step > 0) flams.push_back ({ n.step - 1, 1, pitch, juce::jmax (30, n.velocity / 2) });
                notes.insert (notes.end(), flams.begin(), flams.end());
            }
            const int build = x (2);
            if (build >= 2)
            {
                const int len = juce::jmin (c.total, (build == 3 ? 2 : 1) * kStepsPerBar);
                const int from = c.total - len;
                notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.step >= from; }), notes.end());
                // Negras, corcheas, semicorcheas y fusas: cada cuarto de la ventana más rápido.
                const int spacing[] = { 24, 12, 6, 3 };
                for (int q = 0; q < 4; ++q)
                {
                    const int a = from + q * len / 4, b = from + (q + 1) * len / 4;
                    for (int st = a; st < b; st += spacing[q])
                        notes.push_back ({ st, 3, pitch, juce::jlimit (40, 127, 60 + (st - from) * 67 / juce::jmax (1, len)) });
                }
            }
        }
        else if (id == "hat" || id == "shaker")
        {
            const int rolls = x (0);
            if (rolls >= 2)
                for (int st = 0; st < c.total; st += kStepsPerBeat / 2)
                    if (c.rng.nextFloat() < (rolls == 2 ? 0.12f : 0.3f))
                    {
                        const int rate = c.rng.nextBool() ? 3 : 4;      // fusas o tresillo de semicorchea
                        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.step >= st && n.step < st + 12; }), notes.end());
                        for (int k = st; k < st + 12; k += rate) notes.push_back ({ k, rate, pitch, 60 + (k - st) * 4 });
                    }
        }
        else if (id == "open_hat")
        {
            // A contratiempo puesto por el género (familia hardcore): la densidad de la pieza también se nota.
            const bool byGenre = c.s.pieces[(size_t) piece].extra[0] == 0;
            const float density = c.s.pieces[(size_t) piece].density;
            if (x (0) == 2 && byGenre && density < 0.3f) everyBar ({ 36, 84 }, vel);
            else if (x (0) == 2 && byGenre && density > 0.7f) everyBar ({ 12, 36, 60, 84, 90 }, vel);
            else if (x (0) == 2) everyBar ({ 12, 36, 60, 84 }, vel);
            if (x (0) == 3) everyBar ({ 84 }, vel);
        }
        else if (id == "tom")
        {
            if (x (0) == 2)
            {
                const int from = c.total - kStepsPerBeat;
                notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const Note& n) { return n.step >= from; }), notes.end());
                for (int st = from; st < c.total; st += kSixteenth) notes.push_back ({ st, kSixteenth, pitch, 100 - (st - from) });
            }
        }
        else if (id == "cymbal")
        {
            const int every[] = { 0, 0, 1, 2, 4, 8 };
            int e = every[juce::jlimit (0, 5, x (0))];
            // Crash puesto por el género: con mucha densidad, el doble de seguido.
            if (e > 1 && c.s.pieces[(size_t) piece].extra[0] == 0 && c.s.pieces[(size_t) piece].density > 0.7f) e /= 2;
            if (e > 0)
            {
                notes.clear();
                for (int b = 0; b < c.bars; b += e) notes.push_back ({ b * kStepsPerBar, kSixteenth, pitch, 110 });
            }
        }
        else if (id == "riser")
        {
            const int bars[] = { 0, 0, 1, 2, 4 };
            const int b = bars[juce::jlimit (0, 4, x (0))];
            if (notes.empty() && b == 0) return;   // sin duración elegida y sin riser generado (loop corto): nada
            int len = notes.empty() ? kStepsPerBar : notes.front().length;
            if (b > 0) len = juce::jmin (c.total, b * kStepsPerBar);
            int end = c.total;
            if (x (1) == 2) end -= kStepsPerBeat;
            len = juce::jmin (len, end);
            notes.clear();
            notes.push_back ({ end - len, len, pitch, 100 });
        }
    }

    // --------------------------------------------------------------- extras de instrumentos melódicos

    void applyBassExtras (std::vector<Note>& notes, const Ctx& c, int lo, int hi)
    {
        auto x = [&] (int option) { return effectiveExtra (c.s, Instrument::Bass, -1, option); };
        sortNotes (notes);

        if (x (4) == 2)   // nota pedal
            for (auto& n : notes) n.pitch = Theory::fitRange (lo + ((c.s.key.root - lo) % 12 + 12) % 12, lo, hi);

        const int octave = x (3);
        if (octave == 3 || octave == 4)
        {
            int k = 0;
            for (auto& n : notes)
                if (n.step != chordAt (c, n.step).start * kSixteenth && (octave == 4 ? (k++ % 2 == 1) : c.rng.nextFloat() < 0.3f))
                    n.pitch = Theory::fitRange (n.pitch + 12, lo, hi);
        }
        else if (octave == 2)
            for (auto& n : notes) n.pitch = Theory::fitRange (lo + ((n.pitch - lo) % 12 + 12) % 12, lo, hi);

        if (x (2) == 2 && c.drums != nullptr)   // evitar el kick
        {
            std::vector<int> kicks;
            for (auto& n : c.drums->notes) if (n.pitch == 36) kicks.push_back (n.step);
            std::vector<Note> kept;
            for (auto n : notes)
            {
                auto hit = [&] (int st) { return std::find (kicks.begin(), kicks.end(), st) != kicks.end(); };
                if (hit (n.step))
                {
                    const int moved = n.step + kStepsPerBeat / 2;
                    if (moved >= c.total || hit (moved)) continue;
                    n.step = moved;
                }
                n.length = juce::jmin (n.length, kStepsPerBeat / 2);
                kept.push_back (n);
            }
            if (! kept.empty()) notes = kept;
            sortNotes (notes);
            notes.erase (std::unique (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.step == b.step && a.pitch == b.pitch; }), notes.end());
        }

        if (x (1) == 2)   // acid 303
            for (size_t i = 0; i < notes.size(); ++i)
            {
                auto& n = notes[i];
                n.velocity = c.rng.nextFloat() < 0.35f ? 127 : 80;
                if (c.rng.nextFloat() < 0.25f) n.pitch = Theory::fitRange (n.pitch + 12, lo, hi);
                if (i + 1 < notes.size() && c.rng.nextFloat() < 0.3f) n.length = notes[i + 1].step - n.step + 2;   // slide
            }

        const int glide = x (0);
        if (glide >= 2)
            for (size_t i = 0; i + 1 < notes.size(); ++i)
                if (glide == 3 || c.rng.nextFloat() < 0.4f)
                    if (notes[i + 1].step > notes[i].step)
                        notes[i].length = notes[i + 1].step - notes[i].step + 2;
    }

    void applyChordExtras (std::vector<Note>& notes, const Ctx& c, int lo, int hi)
    {
        auto x = [&] (int option) { return effectiveExtra (c.s, Instrument::Chords, -1, option); };
        const int voicing = x (0), count = x (1);
        if (voicing <= 1 && count <= 1) return;

        std::map<int, std::vector<Note>> groups;
        for (auto& n : notes) groups[n.step].push_back (n);
        std::vector<Note> out;
        for (auto& entry : groups)
        {
            const int step = entry.first;
            const auto& group = entry.second;
            Theory::Chord ch = chordAt (c, step);
            switch (voicing)
            {
                case 2: ch.intervals = { 0, 7, 12 }; break;
                case 3: ch.intervals = { 0, 2, 7 }; break;
                case 4: ch.intervals = { 0, 5, 7 }; break;
                case 5: ch.intervals = { 0, 2, 3, 5 }; break;
                case 6: ch.intervals.push_back (9); break;
                default: break;
            }
            const int n = count >= 2 ? count : (int) group.size();
            auto pitches = Theory::voicing (ch, juce::jlimit (2, 6, n), lo, hi, {});
            for (auto p : pitches) out.push_back ({ step, group.front().length, p, group.front().velocity });
        }
        notes = out;
    }

    void applyPadExtras (std::vector<Note>& notes, const Ctx& c, int lo, int hi)
    {
        auto x = [&] (int option) { return effectiveExtra (c.s, Instrument::Pad, -1, option); };
        const int entry = x (0);
        const int shift = 2 * kSixteenth;
        for (auto& n : notes)
        {
            if (entry == 2 && n.step >= shift) { n.step -= shift; n.length += shift; }
            if (entry == 3 && n.length > shift) { n.step += shift; n.length -= shift; }
        }
        std::vector<Note> extra;
        if (x (2) >= 2)
            for (auto& n : notes) extra.push_back ({ n.step, n.length, Theory::fitRange (n.pitch + (x (2) == 2 ? 12 : -12), lo - 12, hi + 12), juce::jmax (30, n.velocity - 15) });
        if (x (1) == 2)
        {
            // Nota pedal: la tónica una octava por debajo de los acordes (en su octava chocaba con la nota del acorde
            // y se perdía al quitar las repetidas). Si la capa de octava abajo ya la ocupa, otra octava más grave.
            int pedal = lo - 12 + ((c.s.key.root - lo) % 12 + 12) % 12;
            for (auto& n : extra) if (n.step == 0 && n.pitch == pedal) pedal -= 12;
            for (auto& n : notes) if (n.step == 0 && n.pitch == pedal) pedal -= 12;
            extra.push_back ({ 0, c.total, juce::jmax (12, pedal), 70 });
        }
        notes.insert (notes.end(), extra.begin(), extra.end());
    }

    void applyLeadExtras (std::vector<Note>& notes, const Ctx& c, int lo, int hi)
    {
        auto x = [&] (int option) { return effectiveExtra (c.s, Instrument::Lead, -1, option); };
        const auto& key = c.s.key;

        const int perBar = x (3);
        if (perBar >= 2 && ! notes.empty())
        {
            const int counts[] = { 0, 0, 2, 4, 6, 8, 12, 16 };
            const int unit = kStepsPerBar / counts[juce::jlimit (2, 7, perBar)];
            std::vector<RhythmShaper::Onset> onsets;
            for (int st = 0; st < c.total; st += unit) onsets.push_back ({ st, unit });
            notes = rebuildMelodic (notes, onsets);
        }
        sortNotes (notes);

        const int contour = x (0);
        if (contour >= 2)
            for (int b = 0; b < c.bars; ++b)
            {
                std::vector<Note*> bar;
                for (auto& n : notes) if (n.step / kStepsPerBar == b) bar.push_back (&n);
                if (bar.size() < 2) continue;
                std::vector<int> pitches;
                for (auto* n : bar) pitches.push_back (n->pitch);
                std::sort (pitches.begin(), pitches.end());
                if (contour == 3) std::reverse (pitches.begin(), pitches.end());
                if (contour == 4)
                {
                    std::vector<int> wave;
                    for (size_t i = 0; i < pitches.size(); i += 2) wave.push_back (pitches[i]);
                    for (size_t i = pitches.size() % 2 == 0 ? pitches.size() - 1 : pitches.size() - 2; i < pitches.size(); i -= 2) wave.push_back (pitches[i]);
                    pitches = wave;
                }
                if (contour == 5)
                    for (size_t i = 1; i < pitches.size(); i += 2) pitches[i] = Theory::fitRange (scaleStep (pitches[i - 1], 4, key), lo, hi);
                for (size_t i = 0; i < bar.size() && i < pitches.size(); ++i) bar[i]->pitch = pitches[i];
            }

        const int intervals = x (1);
        if (intervals >= 2)
            for (size_t i = 1; i < notes.size(); ++i)
            {
                const int prev = notes[i - 1].pitch, want = notes[i].pitch;
                const int dir = want >= prev ? 1 : -1;
                int p = want;
                if (intervals == 2) p = scaleStep (prev, dir, key);
                if (intervals == 3) p = scaleStep (prev, dir * (c.rng.nextBool() ? 2 : 4), key);
                if (intervals == 4) p = prev + (i % 2 == 1 ? 12 : -12);
                if (p > hi || p < lo) p = scaleStep (prev, -dir * (intervals == 2 ? 1 : 2), key);
                notes[i].pitch = Theory::fitRange (p, lo, hi);
            }

        const int form = x (2);
        if (form >= 2) applyPhrase (notes, form == 2 ? 5 : form == 3 ? 6 : 4, false, c);
    }

    void applyPluckExtras (std::vector<Note>& notes, const Ctx& c, int lo, int hi)
    {
        auto x = [&] (int option) { return effectiveExtra (c.s, Instrument::Pluck, -1, option); };
        sortNotes (notes);
        const int arp = x (0);
        if (arp >= 2)
        {
            std::vector<Note> out;
            int k = 0, lastChord = -1;
            std::vector<int> seq;
            for (auto& n : notes)
            {
                if (! out.empty() && out.back().step == n.step) continue;   // un golpe = una nota
                auto& ch = chordAt (c, n.step);
                if (ch.start != lastChord)
                {
                    lastChord = ch.start;
                    auto tones = Theory::voicing (ch, 3, lo, hi - 12, {});
                    tones.push_back (tones.front() + 12);
                    seq = tones;
                    if (arp == 3) std::reverse (seq.begin(), seq.end());
                    if (arp == 4) for (int i = (int) tones.size() - 2; i > 0; --i) seq.push_back (tones[(size_t) i]);
                    k = 0;
                }
                if (arp == 6)
                {
                    for (auto p : Theory::voicing (ch, 3, lo, hi, {})) out.push_back ({ n.step, n.length, p, n.velocity });
                    continue;
                }
                const int p = arp == 5 ? seq[(size_t) c.rng.nextInt ((int) seq.size())] : seq[(size_t) k++ % seq.size()];
                out.push_back ({ n.step, n.length, Theory::fitRange (p, lo, hi), n.velocity });
            }
            notes = out;
        }
        const int gate = x (1);
        if (gate >= 2)
        {
            sortNotes (notes);
            for (size_t i = 0; i < notes.size(); ++i)
            {
                int next = c.total;
                for (size_t j = i + 1; j < notes.size(); ++j) if (notes[j].step > notes[i].step) { next = notes[j].step; break; }
                const int gap = next - notes[i].step;
                switch (gate)
                {
                    case 2: notes[i].length = 2; break;
                    case 3: notes[i].length = juce::jmin (gap, kSixteenth / 2 + 1); break;
                    case 4: notes[i].length = juce::jmin (gap, kSixteenth); break;
                    case 5: notes[i].length = gap; break;
                    default: break;
                }
            }
        }
    }

    void applySynthExtras (std::vector<Note>& notes, const Ctx& c, int lo, int hi)
    {
        const int role = effectiveExtra (c.s, Instrument::Synth, -1, 0);
        if (role <= 1) return;
        if (role == 2)   // hoover: acorde menor grueso por acorde de la progresión, sostenido o con ritmo de gabber
        {
            // 0 sostenido, 1 = 3+3+2 por medio compás, 2 = 3+3+3+3+2+2 por compás (los riffs de hoover de gabber).
            static const int cells[3][6] = { { 0, 0, 0, 0, 0, 0 }, { 3, 3, 2, 0, 0, 0 }, { 3, 3, 3, 3, 2, 2 } };
            int kind = c.rng.nextInt (3);
            // La densidad manda en el ritmo del hoover: poca = sostenido; mucha = el 3+3+3+3+2+2 de cada compás.
            const float density = c.s.instruments[(size_t) Instrument::Synth].density;
            if (density < 0.3f) kind = 0;
            else if (density > 0.7f) kind = 2;
            notes.clear();
            for (auto& ch : c.prog)
            {
                Theory::Chord h = ch;
                h.intervals = { 0, 7, 12, h.intervals.size() > 1 ? h.intervals[1] + 12 : 15 };
                const auto voices = Theory::voicing (h, 4, lo, hi, {});
                if (kind == 0)
                {
                    for (auto p : voices) notes.push_back ({ ch.start * kSixteenth, ch.length * kSixteenth, p, 112 });
                    continue;
                }
                for (int st = ch.start; st < ch.start + ch.length;)
                    for (int k = 0; k < 6 && cells[kind][k] > 0 && st < ch.start + ch.length; ++k)
                    {
                        const int len = juce::jmin (cells[kind][k], ch.start + ch.length - st);
                        for (auto p : voices) notes.push_back ({ st * kSixteenth, len * kSixteenth, p, k == 0 ? 118 : 104 });
                        st += len;
                    }
            }
            return;
        }
        if (notes.empty()) return;
        sortNotes (notes);
        std::vector<Note> out;
        for (auto& n : notes)
        {
            if (! out.empty() && out.back().step == n.step) continue;
            auto& ch = chordAt (c, n.step);
            const int root = Theory::fitRange (lo + ((ch.root - lo) % 12 + 12) % 12, lo, hi);
            if (role == 3) out.push_back ({ n.step, n.length, root, n.velocity });
            if (role == 4) out.push_back ({ n.step, c.rng.nextFloat() < 0.3f ? n.length + 2 : juce::jmin (n.length, kSixteenth),
                                            c.rng.nextFloat() < 0.25f ? Theory::fitRange (root + 12, lo, hi) : root,
                                            c.rng.nextFloat() < 0.35f ? 127 : 85 });
            if (role == 5)
                for (auto p : Theory::voicing (ch, 3, lo + 12, hi, {})) out.push_back ({ n.step, kSixteenth, p, 110 });
        }
        notes = out;
    }
}

void shape (Track& t, const SongSettings& s, const Theory::Progression& prog, const Track* drums, juce::Random& rng)
{
    if (prog.empty()) return;
    Ctx c { s, prog, s.bars * kStepsPerBar, s.bars, rng, drums };

    if (t.type == Instrument::Drums)
    {
        std::vector<Note> out;
        for (int i = 0; i < DrumMap::kNumPieces; ++i)
        {
            const int pitch = DrumMap::all()[(size_t) i].note;
            std::vector<Note> notes;
            for (auto& n : t.notes) if (n.pitch == pitch) notes.push_back (n);
            if (notes.empty() && ! s.pieces[(size_t) i].enabled) continue;
            if (notes.empty() && ! isCustomised (s.pieces[(size_t) i].rhythm, s.pieces[(size_t) i].extra)
                && effectiveExtra (s, Instrument::Drums, i, 0) <= 1)
                continue;
            applyCommon (notes, Instrument::Drums, i, pitch, s.pieces[(size_t) i].density, c);
            applyPieceExtras (notes, i, c);
            out.insert (out.end(), notes.begin(), notes.end());
        }
        t.notes = out;
    }
    else
    {
        const auto range = s.rangeFor (t.type);
        const int lo = range.first, hi = range.second;
        applyCommon (t.notes, t.type, -1, 0, s.instruments[(size_t) t.type].density, c);
        switch (t.type)
        {
            case Instrument::Bass:   applyBassExtras (t.notes, c, lo, hi); break;
            case Instrument::Chords: applyChordExtras (t.notes, c, lo, hi); break;
            case Instrument::Pad:    applyPadExtras (t.notes, c, lo, hi); break;
            case Instrument::Lead:   applyLeadExtras (t.notes, c, lo, hi); break;
            case Instrument::Pluck:  applyPluckExtras (t.notes, c, lo, hi); break;
            case Instrument::Synth:  applySynthExtras (t.notes, c, lo, hi); break;
            case Instrument::Drums:  break;
        }
    }
    sortNotes (t.notes);
}
}
