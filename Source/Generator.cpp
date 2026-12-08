#include "Generator.h"
#include "Rhythm.h"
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
    instruments[(size_t) Instrument::Drums].optionB = 1;           // swing ligero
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

std::pair<int, int> SongSettings::rangeFor (Instrument t) const
{
    auto& info = infoFor (t);
    auto& cfg = instruments[(size_t) t];
    int lo = info.low, hi = info.high;
    if (t == Instrument::Lead) { if (cfg.optionA == 0) hi -= 7; else lo += 7; }
    if (t == Instrument::Drums) return { lo, hi };
    return { juce::jlimit (0, 115, lo + cfg.octave * 12), juce::jlimit (12, 127, hi + cfg.octave * 12) };
}

juce::var SongSettings::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("estilo", style);
    o->setProperty ("descripcion", description);
    o->setProperty ("tempo", bpm);
    o->setProperty ("compases", bars);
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
    bpm = v.getProperty ("tempo", bpm);
    bars = v.getProperty ("compases", bars);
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
}

// ============================================================================= Plantillas de batería

namespace
{
    using Prob = std::array<float, 16>;
    struct LaneTemplate { const char* piece; Prob prob; int vel; };
    struct StyleTemplate { const char* name; float swing; std::vector<LaneTemplate> lanes; };

    const std::vector<StyleTemplate>& styleTemplates()
    {
        static const std::vector<StyleTemplate> t {
            { "Boom Bap", 0.12f, {
                { "kick",  {1,0,0,0, 0,0,.5f,0, 0,0,1,0, 0,0,.3f,0}, 112 },
                { "snare", {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,.2f}, 110 },
                { "hat",   {1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,.3f}, 85 },
                { "open_hat", {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,.25f,0}, 80 },
                { "rim",   {0,0,0,.2f, 0,0,.2f,0, 0,0,0,.2f, 0,0,0,0}, 70 } } },
            { "Lo-fi", 0.2f, {
                { "kick",  {1,0,0,.3f, 0,0,0,.4f, 0,.5f,.3f,0, 0,0,0,0}, 105 },
                { "snare", {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 95 },
                { "hat",   {1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0}, 70 },
                { "rim",   {0,0,0,0, 0,0,0,.3f, 0,0,0,0, 0,0,.3f,0}, 60 },
                { "shaker",{.3f,0,.3f,0, .3f,0,.3f,0, .3f,0,.3f,0, .3f,0,.3f,0}, 50 } } },
            { "Trap", 0.0f, {
                { "kick",  {1,0,0,.3f, 0,0,.2f,.5f, 0,.4f,0,0, .2f,0,.3f,0}, 115 },
                { "snare", {0,0,0,0, 0,0,0,0, 1,0,0,0, 0,0,0,0}, 110 },
                { "clap",  {0,0,0,0, 0,0,0,0, 1,0,0,0, 0,0,0,.1f}, 100 },
                { "hat",   {1,.6f,1,.6f, 1,.6f,1,.6f, 1,.6f,1,.6f, 1,.7f,1,.8f}, 85 },
                { "open_hat", {0,0,0,0, 0,0,0,.15f, 0,0,0,0, 0,0,0,.2f}, 80 } } },
            { "Drill", 0.0f, {
                { "kick",  {1,0,0,0, 0,0,0,0, 0,0,.5f,0, 0,0,.3f,0}, 115 },
                { "snare", {0,0,0,0, 0,0,0,0, 1,0,0,0, 0,0,0,0}, 110 },
                { "hat",   {1,0,0,1, 0,0,1,0, .6f,0,1,0, 0,1,0,.6f}, 85 },
                { "rim",   {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,.3f,0}, 75 } } },
            { "Reggaeton", 0.0f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 115 },
                { "snare", {0,0,0,1, 0,0,1,0, 0,0,0,1, 0,0,1,0}, 105 },
                { "rim",   {0,0,0,.3f, 0,0,.3f,0, 0,0,0,.3f, 0,0,.3f,0}, 80 },
                { "hat",   {.8f,0,.8f,0, .8f,0,.8f,0, .8f,0,.8f,0, .8f,0,.8f,.2f}, 75 },
                { "shaker",{.5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f}, 60 } } },
            { "House", 0.06f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 118 },
                { "clap",  {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 105 },
                { "hat",   {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0}, 80 },
                { "open_hat", {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0}, 85 },
                { "shaker",{.3f,.6f,.3f,.6f, .3f,.6f,.3f,.6f, .3f,.6f,.3f,.6f, .3f,.6f,.3f,.6f}, 55 } } },
            { "Techno", 0.0f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 120 },
                { "hat",   {.4f,.4f,1,.4f, .4f,.4f,1,.4f, .4f,.4f,1,.4f, .4f,.4f,1,.4f}, 80 },
                { "rim",   {0,0,0,.4f, 0,0,.3f,0, 0,.4f,0,0, 0,0,.3f,0}, 75 },
                { "clap",  {0,0,0,0, .7f,0,0,0, 0,0,0,0, .7f,0,0,0}, 95 },
                { "ride",  {0,0,.5f,0, 0,0,.5f,0, 0,0,.5f,0, 0,0,.5f,0}, 70 } } },
            // Subgéneros de techno
            { "Hard techno", 0.0f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 127 },
                { "open_hat", {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0}, 95 },
                { "hat",   {.5f,.7f,0,.7f, .5f,.7f,0,.7f, .5f,.7f,0,.7f, .5f,.7f,0,.7f}, 70 },
                { "clap",  {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 105 },
                { "rim",   {0,0,0,.3f, 0,0,0,0, 0,0,0,.3f, 0,.3f,0,0}, 85 } } },
            { "Melodic techno", 0.04f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 118 },
                { "clap",  {0,0,0,0, .9f,0,0,0, 0,0,0,0, .9f,0,0,0}, 95 },
                { "hat",   {0,.3f,1,.3f, 0,.3f,1,.3f, 0,.3f,1,.3f, 0,.3f,1,.3f}, 75 },
                { "shaker",{.4f,.6f,.4f,.6f, .4f,.6f,.4f,.6f, .4f,.6f,.4f,.6f, .4f,.6f,.4f,.6f}, 55 },
                { "rim",   {0,0,0,0, 0,0,0,.3f, 0,0,0,0, 0,0,.3f,0}, 70 } } },
            { "Progressive techno", 0.03f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 118 },
                { "hat",   {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0}, 78 },
                { "ride",  {0,0,.6f,0, 0,0,.6f,0, 0,0,.6f,0, 0,0,.6f,0}, 65 },
                { "shaker",{.5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f}, 55 },
                { "clap",  {0,0,0,0, .6f,0,0,0, 0,0,0,0, .6f,0,0,0}, 90 },
                { "rim",   {0,0,0,0, 0,0,0,.3f, 0,0,0,0, 0,0,.25f,0}, 70 } } },
            { "Acid techno", 0.05f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 122 },
                { "hat",   {.5f,.5f,1,.5f, .5f,.5f,1,.5f, .5f,.5f,1,.5f, .5f,.5f,1,.5f}, 80 },
                { "open_hat", {0,0,.5f,0, 0,0,.5f,0, 0,0,.5f,0, 0,0,.5f,0}, 85 },
                { "clap",  {0,0,0,0, .8f,0,0,0, 0,0,0,0, .8f,0,0,0}, 100 },
                { "rim",   {0,0,0,.4f, 0,0,.3f,0, 0,.4f,0,0, 0,0,.3f,0}, 75 } } },
            { "Drum & Bass", 0.0f, {
                { "kick",  {1,0,0,0, 0,0,0,0, 0,0,1,0, 0,.3f,0,0}, 118 },
                { "snare", {0,0,0,0, 1,0,0,.2f, 0,0,0,0, 1,0,.2f,0}, 112 },
                { "hat",   {1,.5f,1,.5f, 1,.5f,1,.5f, 1,.5f,1,.5f, 1,.5f,1,.5f}, 75 },
                { "ride",  {.3f,0,.3f,0, .3f,0,.3f,0, .3f,0,.3f,0, .3f,0,.3f,0}, 65 } } },
            { "Afrobeat", 0.1f, {
                { "kick",  {1,0,0,.4f, 0,0,.7f,0, 0,0,1,0, 0,0,0,0}, 112 },
                { "snare", {0,0,0,0, 0,0,0,0, 1,0,0,0, 0,0,0,0}, 100 },
                { "rim",   {0,0,0,1, 0,0,1,0, 0,0,0,1, 0,0,1,0}, 85 },
                { "shaker",{1,.6f,1,.6f, 1,.6f,1,.6f, 1,.6f,1,.6f, 1,.6f,1,.6f}, 60 },
                { "tom_alto", {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,.3f,0,.3f}, 85 } } },
            { "Funk", 0.1f, {
                { "kick",  {1,0,.3f,0, 0,0,0,.5f, 0,0,1,0, 0,.3f,0,0}, 112 },
                { "snare", {0,0,0,0, 1,0,0,.3f, 0,.25f,0,0, 1,0,0,.25f}, 108 },
                { "hat",   {1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1}, 72 },
                { "open_hat", {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,.3f,0}, 80 } } },
            { "Pop", 0.0f, {
                { "kick",  {1,0,0,0, 0,0,0,.3f, 1,0,.3f,0, 0,0,0,0}, 112 },
                { "snare", {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 105 },
                { "clap",  {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 90 },
                { "hat",   {1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,.3f}, 75 } } },
            { "Rock", 0.0f, {
                { "kick",  {1,0,0,0, 0,0,0,.3f, 1,0,.4f,0, 0,0,0,0}, 118 },
                { "snare", {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,.15f}, 115 },
                { "hat",   {1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0}, 85 },
                { "crash", {.25f,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0}, 100 } } },
            { "Gabber 90s", 0.0f, {
                { "kick",  {1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,0,0}, 127 },
                { "clap",  {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 110 },
                { "snare", {0,0,0,0, 1,0,0,0, 0,0,0,0, 1,0,0,0}, 100 },
                { "open_hat", {0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0}, 95 },
                { "hat",   {.3f,.5f,0,.5f, .3f,.5f,0,.5f, .3f,.5f,0,.5f, .3f,.5f,0,.5f}, 60 },
                { "rim",   {0,0,0,0, 0,0,.25f,0, 0,0,0,0, 0,0,.25f,0}, 90 },
                { "shaker",{.5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f}, 55 } } },
        };
        return t;
    }

    const StyleTemplate& templateFor (const juce::String& style)
    {
        // El nombre más largo que aparezca gana: "Hard techno" antes que "Techno".
        const StyleTemplate* best = nullptr;
        for (auto& t : styleTemplates())
            if (style.containsIgnoreCase (t.name) && (best == nullptr || juce::String (t.name).length() > juce::String (best->name).length()))
                best = &t;
        if (best != nullptr) return *best;
        if (style.containsIgnoreCase ("hip")) return styleTemplates()[0];
        if (style.containsIgnoreCase ("lofi")) return styleTemplates()[1];
        if (RhythmOptions::isGabber (style)) return styleTemplates().back();
        return styleTemplates()[0];
    }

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
        auto& tmpl = s.style.equalsIgnoreCase ("Libre") ? styleTemplates()[(size_t) rng.nextInt ((int) styleTemplates().size())]
                                                        : templateFor (s.style);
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
                    if (b == 0 || (cfg.density > 0.5f && b % 2 == 0) || (cfg.pattern == 2 && rng.nextBool()))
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
            for (auto& lt : tmpl.lanes)
                if (DrumMap::noteFor (lt.piece) == piece.note) { prob = lt.prob; baseVel = lt.vel; }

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

                if (global.toggle && lastBar && pos >= 12 && (id == "snare" || id == "tom")) p = juce::jmax (p, 0.6f);

                if (rng.nextFloat() < p)
                {
                    int vel = baseVel - (strong (pos) ? 0 : 12);
                    if (! anchor && rng.nextFloat() < 0.2f) vel = 50;     // nota fantasma
                    t.notes.push_back ({ st, 1, piece.note, humanize (vel, rng) });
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
        else if (move == 8)     // hipnótico (progressive): corchea a contratiempo en pedal
        {
            for (int st = 2; st < total; st += 4) hits.push_back (st);
            if (cfg.density > 0.6f) for (int st = 3; st < total; st += 16) hits.push_back (st);   // empujón al principio del compás
        }
        else
        {
            if (cfg.toggle || move == 5) hits = kicks;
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
            if (move == 7)      // arpegio de acorde: raíz, octava, quinta (y tercera con más densidad)
            {
                if (chord.start != arpChord) { arpIndex = 0; arpChord = chord.start; }
                const int third = chord.intervals.size() > 1 ? chord.intervals[1] : 3;
                const int fifth = chord.intervals.size() > 2 ? chord.intervals[2] : 7;
                const int offsets[] = { 0, 12, fifth, third + 12, fifth };
                const int pattern = cfg.density > 0.6f ? 5 : 3;
                pitch = Theory::fitRange (pitch + offsets[arpIndex++ % pattern], lo, hi);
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

            if ((move == 1 || move == 4) && st != chord.start && rng.nextBool()) pitch = Theory::fitRange (pitch + 12, lo, hi);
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

        for (auto& c : prog)
        {
            Theory::Chord rich = c;
            rich.intervals = chordIntervals (c, cfg.optionA, s.key);
            auto notes = Theory::voicing (rich, (int) rich.intervals.size(), lo, hi, cfg.toggle ? prev : std::vector<int>());
            prev = notes;

            const int rhythmType = eff (cfg.optionB, genreFor (s.style).chordRhythm);
            if (rhythmType == 0)                 // sostenido
            {
                for (auto p : notes) t.notes.push_back ({ c.start, c.length, p, humanize (80, rng) });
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
        const int voices = 3 + cfg.optionB;
        std::vector<int> prev;

        auto place = [&] (const Theory::Chord& c, int start, int length)
        {
            Theory::Chord rich = c;
            rich.intervals = chordIntervals (c, voices >= 4 ? 1 : 0, s.key);
            auto notes = Theory::voicing (rich, voices, lo, hi, cfg.toggle ? prev : std::vector<int>());
            prev = notes;
            for (auto p : notes) t.notes.push_back ({ start, length, p, humanize (65 + (int) (cfg.density * 20), rng) });
        };

        if (cfg.optionA == 0)
            for (auto& c : prog) place (c, c.start, c.length);
        else
        {
            const int span = cfg.optionA == 1 ? 16 : 32;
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
            for (int b = 0; b < s.bars; ++b)
            {
                if (b == s.bars - 1 && b > 0)
                {
                    auto answer = motif (s, prog, b * 16, 16, lo, hi, cfg.density, style, rng, pitch);
                    t.notes.insert (t.notes.end(), answer.begin(), answer.end());
                    continue;
                }
                for (auto n : m)
                {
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
        const bool upDown = rng.nextBool();

        for (auto& c : prog)
        {
            auto notes = Theory::voicing (c, 3, lo, hi - 12, {});
            if (cfg.toggle) { auto n = notes.size(); for (size_t i = 0; i < n; ++i) notes.push_back (notes[i] + 12); }
            std::vector<int> seq = notes;
            if (upDown && notes.size() > 2) for (size_t i = notes.size() - 2; i > 0; --i) seq.push_back (notes[i]);

            if (eff (cfg.optionA, genreFor (s.style).pluckPattern) == 0)   // arpegio
            {
                int k = 0;
                for (int st = c.start; st < c.start + c.length; st += rate, ++k)
                    if (rng.nextFloat() < 0.5f + cfg.density * 0.6f)
                        t.notes.push_back ({ st, rate, Theory::fitRange (seq[(size_t) k % seq.size()], lo, hi), humanize (strong (st) ? 95 : 78, rng) });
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
                const int len = (cfg.density > 0.5f ? 4 : 8);
                auto& chord = Theory::chordAt (prog, st);
                pitch = Theory::fitRange (Theory::nearestChordTone (scaleStep (pitch, rng.nextBool() ? 1 : -1, s.key), chord), lo, hi - 12);
                t.notes.push_back ({ st + (cfg.toggle ? 2 : 0), len - (cfg.toggle ? 2 : 0), pitch, humanize (78, rng) });
                st += len;
            }
        }
        return t;
    }
}

const GenreProfile& genreFor (const juce::String& style)
{
    static const std::vector<GenreProfile> g {
        { "Boom Bap",    90,  true,  0, 0, 0, 0, 0, 2, U ("Hip-hop de los 90: kick y snare con swing, bajo que sigue al kick, acordes jazzy de séptima, melodías de sample de soul.") },
        { "Lo-fi",       80,  true,  0, 1, 0, 2, 0, 2, U ("Lo-fi hip-hop: tempo lento, mucho swing, acordes de séptima y novena suaves, melodía espaciada y nostálgica.") },
        { "Trap",        140, true,  5, 1, 0, 0, 0, 0, U ("Trap: 808 largo que sigue al kick con saltos de octava, hats en semicorcheas con redobles, snare en el 3, melodía oscura tipo campanas.") },
        { "Drill",       142, true,  5, 1, 0, 2, 0, 2, U ("Drill: hats en patrón deslizado, snare en el 3, 808 con glides, melodías oscuras en escala menor o frigia.") },
        { "Reggaeton",   95,  true,  0, 0, 1, 1, 1, 1, U ("Reggaetón: ritmo dembow (kick en negras, snare en 3+ y 4), bajo con el kick, acordes y stabs cortos, melodía pegadiza.") },
        { "House",       124, true,  3, 0, 1, 1, 1, 1, U ("House: kick a negras, clap en 2 y 4, open hat a contratiempo, bajo a contratiempo, stabs de acordes con groove.") },
        { "Techno",      132, true,  4, 0, 1, 1, 1, 0, U ("Techno: kick a negras constante, bajo rodante en semicorcheas entre kicks, plucks cortos repetitivos, riffs hipnóticos de una o dos notas.") },
        { "Hard techno",        150, true, 6, 0, 1, 1, 1, 1, U ("Hard techno (subgénero de techno): 145-160 BPM, kick a negras muy fuerte y distorsionado, bajo rumble (tres golpes cortos de la tónica tras cada kick "
                                                                   "que caen de volumen, como la cola del kick), open hat a contratiempo, clap en 2 y 4, stabs y riffs cortos y agresivos, escala menor o frigia, sin swing.") },
        { "Melodic techno",     123, true, 7, 0, 0, 0, 0, 2, U ("Melodic techno (subgénero de techno): 120-126 BPM, kick a negras, bajo rodante o arpegiado en semicorcheas que sigue la raíz de cada acorde "
                                                                   "(raíz, octava y quinta), acordes menores largos que cambian cada 2 compases, pads amplios, lead melódico y emotivo, arpegios de pluck.") },
        { "Progressive techno", 127, true, 8, 0, 0, 2, 0, 0, U ("Progressive techno (subgénero de techno): 124-130 BPM, groove hipnótico que evoluciona despacio, bajo a contratiempo en pedal sobre la raíz "
                                                                   "con respuesta de octava al final de la frase, pocos cambios de acorde, lead espaciado, arpegios largos que se repiten.") },
        { "Acid techno",        135, true, 4, 0, 1, 1, 1, 0, U ("Acid techno (subgénero de techno): 130-140 BPM, línea de 303 en semicorcheas con acentos, slides y saltos de octava, "
                                                                   "kick a negras, hats rápidos, riffs de una nota, escala menor o frigia.") },
        { "Drum & Bass", 174, true,  1, 1, 0, 2, 0, 0, U ("Drum & bass: break rápido con snare en 2 y 4, bajo largo y profundo, pads amplios, melodía espaciada.") },
        { "Afrobeat",    105, true,  2, 0, 1, 0, 1, 0, U ("Afrobeats: percusión sincopada con shaker y hits, bajo melódico con groove, acordes cortos, plucks rítmicos.") },
        { "Funk",        105, false, 2, 0, 1, 1, 1, 1, U ("Funk: bajo sincopado y caminante con notas fantasma, acordes staccato en semicorcheas, hats continuos.") },
        { "Pop",         120, false, 0, 1, 0, 0, 0, 2, U ("Pop: estructura clara, acordes sostenidos, bajo en raíces, melodía cantable y repetitiva.") },
        { "Rock",        120, false, 1, 0, 1, 0, 0, 0, U ("Rock: batería directa, bajo en raíz y octava, acordes rítmicos tipo power chord, riffs.") },
        { "Gabber 90s",  180, true,  3, 0, 1, 1, 1, 1, U ("Gabber de Rotterdam de los 90 (hardcore): 170-190 BPM, kick distorsionado a negras que hace de bajo y se afina con la raíz del acorde, "
                                                          "open hat a contratiempo, clap en 2 y 4, redobles de kick y snare al final de frase, stabs menores con quinta y hoovers, "
                                                          "melodías cortas y agresivas en semicorcheas, escala menor o frigia, sin swing, todo con mucha fuerza.") },
        { "Libre",       110, true,  0, 0, 0, 0, 0, 0, U ("Estilo libre: sigue la descripción del usuario.") },
    };
    const GenreProfile* best = nullptr;      // el nombre más largo gana: "Hard techno" antes que "Techno"
    for (auto& p : g)
        if (style.containsIgnoreCase (p.name) && (best == nullptr || p.name.length() > best->name.length())) best = &p;
    if (best != nullptr) return *best;
    if (style.containsIgnoreCase ("hardtechno")) return g[7];
    if (style.containsIgnoreCase ("hip")) return g[0];
    if (style.containsIgnoreCase ("lofi")) return g[1];
    if (style.containsIgnoreCase ("reggaet") || style.containsIgnoreCase ("dembow")) return g[4];
    if (style.containsIgnoreCase ("dnb")) return g[11];
    if (RhythmOptions::isGabber (style)) return g[g.size() - 2];
    return g.back();
}

juce::StringArray availableStyles()
{
    juce::StringArray a;
    for (auto& t : styleTemplates()) a.add (t.name);
    a.add ("Libre");
    return a;
}

// ============================================================================= API pública

namespace RuleGenerator
{
Theory::Progression progressionFor (const SongSettings& s, juce::Random& rng)
{
    auto p = Theory::parse (s.chordsText, s.bars);
    return p.empty() ? Theory::automatic (s.key, s.bars, rng) : p;
}

float swingFor (const SongSettings& s)
{
    auto& cfg = s.instruments[(size_t) Instrument::Drums];
    static const float extra[] = { 0.0f, 0.08f, 0.18f };
    const float base = cfg.optionB == 0 ? 0.0f : templateFor (s.style).swing;   // el swing propio del género
    return juce::jlimit (0.0f, 0.35f, base + extra[juce::jlimit (0, 2, cfg.optionB)]);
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

void finish (Track& t, const SongSettings& s, const Theory::Progression& prog, const Track* fineDrums, juce::Random& rng)
{
    correct (t, s, s.bars * kCoarseStepsPerBar);
    t = toFine (t);
    RhythmShaper::shape (t, s, prog, fineDrums, rng);
    correct (t, s, s.bars * kStepsPerBar);
}

Track generateTrack (Instrument type, const SongSettings& s, const Theory::Progression& prog, const Track* drumTrack, juce::Random& rng)
{
    // Los generadores piensan en semicorcheas; luego se pasa a la rejilla fina y se aplican las opciones rítmicas.
    std::optional<Track> coarseDrums;
    if (drumTrack != nullptr) coarseDrums = toCoarse (*drumTrack);
    const Track* cd = coarseDrums ? &*coarseDrums : nullptr;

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
    finish (t, s, prog, drumTrack, rng);
    return t;
}

Variation generateVariation (const SongSettings& s, int index, juce::Random& rng, const Variation* locked)
{
    Variation v;
    v.bars = s.bars;
    v.swing = swingFor (s);
    v.key = s.key.toString();
    auto prog = progressionFor (s, rng);
    v.chords = Theory::toText (prog);
    v.name = s.style + " " + juce::String (index + 1);
    v.description = v.key + U (" · ") + v.chords + U (" · reglas");

    for (auto& info : allInstruments())
    {
        if (! isEnabled (s, info.type)) continue;
        auto& cfg = s.instruments[(size_t) info.type];
        if (info.type != Instrument::Drums && cfg.locked && locked != nullptr)
            if (auto* keep = locked->find (info.type)) { v.tracks.push_back (*keep); continue; }
        auto t = generateTrack (info.type, s, prog, v.find (Instrument::Drums), rng);
        if (info.type == Instrument::Drums) applyLockedPieces (t, s, locked);
        v.tracks.push_back (std::move (t));
    }
    return v;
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
    const int lo = range.first - (pad ? 12 : 0), hi = range.second + (pad ? 12 : 0);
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
