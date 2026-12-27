#include "Song.h"

const std::array<InstrumentInfo, kNumInstruments>& allInstruments()
{
    static const std::array<InstrumentInfo, kNumInstruments> infos {{
        { Instrument::Drums,  "bateria", U ("Percusión"), 36, 70, 10,
          "-", { "-" }, "Swing", { "Recto", "Ligero", "Marcado" }, "Redobles" },
        { Instrument::Bass,   "bajo",    "Bajo",    28, 52, 1,
          "Notas", { U ("Según género"), "Cortas", "Largas" }, "Movimiento",
          { U ("Según género"), U ("Raíces"), U ("Raíz y octava"), "Caminante", "Contratiempo", "Rodante 1/16", "808 largo",
            "Rumble (hard)", "Arpegio de acorde", U ("Hipnótico (pedal)"), "Reverse bass (hardstyle)" }, "Seguir kick" },
        { Instrument::Chords, "acordes", "Acordes", 48, 72, 2,
          "Voicing", { U ("Tríada"), U ("Séptima"), "Novena" }, "Ritmo", { U ("Según género"), "Sostenido", "Staccato", "Arpegiado" }, "Inversiones" },
        { Instrument::Pad,    "pad",     "Pad",     48, 76, 3,
          U ("Duración"), { "Por acorde", U ("1 compás"), "2 compases" }, "Voces", { "3", "4", "5" }, "Movimiento suave" },
        { Instrument::Lead,   "lead",    "Lead",    60, 84, 4,
          "Registro", { "Medio", "Agudo" }, "Estilo", { U ("Según género"), U ("Melódico"), U ("Rítmico"), "Espaciado" }, "Repetir motivo" },
        { Instrument::Pluck,  "pluck",   "Pluck",   60, 84, 5,
          U ("Patrón"), { U ("Según género"), "Arpegio", U ("Rítmico") }, "Velocidad", { "Corcheas", "Semicorcheas" }, "2 octavas" },
        { Instrument::Synth,  "synth",   "Synth",   48, 84, 6,
          "Rol", { U ("Según género"), "Riff", "Stab", U ("Contramelodía"), "Pito (newstyle)" }, "Notas", { "Cortas", "Largas" }, "Sincopado" },
    }};
    return infos;
}

const InstrumentInfo& infoFor (Instrument t) { return allInstruments()[(size_t) t]; }

int instrumentIndex (const juce::String& id)
{
    for (auto& i : allInstruments())
        if (id.equalsIgnoreCase (i.id)) return (int) i.type;
    return -1;
}

const std::vector<DrumMap::Piece>& DrumMap::all()
{
    static const std::vector<Piece> pieces {
        { "kick", "Kick", 36 }, { "snare", "Snare", 38 }, { "clap", "Clap", 39 }, { "hat", "Hat", 42 },
        { "open_hat", "Open hat", 46 }, { "hit", "Hit / perc", 37 }, { "shaker", "Shaker", 70 },
        { "tom", "Tom", 45 }, { "cymbal", "Cymbal", 49 }, { "riser", "Riser", DrumMap::kRiserNote },
    };
    jassert ((int) pieces.size() == kNumPieces);
    return pieces;
}

int DrumMap::indexForNote (int note)
{
    for (size_t i = 0; i < all().size(); ++i) if (all()[i].note == note) return (int) i;
    return -1;
}

int DrumMap::noteFor (const juce::String& id)
{
    auto key = id.toLowerCase().trim();
    if (key == "hat_cerrado" || key == "closed_hat" || key == "hihat") key = "hat";
    if (key == "hat_abierto" || key == "openhat") key = "open_hat";
    if (key == "rim" || key == "perc") key = "hit";
    if (key == "crash" || key == "ride" || key == "platillo") key = "cymbal";
    if (key.startsWith ("tom")) key = "tom";
    for (auto& p : all()) if (key == p.id) return p.note;
    return -1;
}

juce::String DrumMap::labelForNote (int note)
{
    for (auto& p : all()) if (p.note == note) return p.label;
    return juce::MidiMessage::getMidiNoteName (note, true, true, 3);
}

const Track* Variation::find (Instrument t) const
{
    for (auto& tr : tracks) if (tr.type == t) return &tr;
    return nullptr;
}

Track* Variation::find (Instrument t)
{
    for (auto& tr : tracks) if (tr.type == t) return &tr;
    return nullptr;
}

juce::var Variation::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", name);
    o->setProperty ("descripcion", description);
    o->setProperty ("compases", bars);
    o->setProperty ("rejilla", kStepsPerBar);
    o->setProperty ("swing", swing);
    o->setProperty ("tonalidad", key);
    o->setProperty ("acordes", chords);
    if (seed != 0) { o->setProperty ("semilla", juce::String (seed)); o->setProperty ("indice", index); }
    if (mood.isNotEmpty()) o->setProperty ("emocion", mood);
    if (part != 0) o->setProperty ("parte", part);
    if (character >= 0) o->setProperty ("caracter", character);
    auto* pistas = new juce::DynamicObject();
    for (auto& t : tracks)
    {
        juce::Array<juce::var> notes;
        for (auto& n : t.notes)
        {
            juce::Array<juce::var> a { n.step, n.length, n.pitch, n.velocity };
            if (n.tune != 0) a.add (n.tune);
            notes.add (a);
        }
        pistas->setProperty (infoFor (t.type).id, notes);
    }
    o->setProperty ("pistas", juce::var (pistas));
    juce::Array<juce::var> dens;
    for (auto d : liveDensity) dens.add (d);
    o->setProperty ("vivo_densidad", dens);
    juce::Array<juce::var> pdens;
    for (auto d : livePieceDensity) pdens.add (d);
    o->setProperty ("vivo_densidad_piezas", pdens);
    o->setProperty ("vivo_swing", liveSwing);
    return juce::var (o);
}

Variation Variation::fromVar (const juce::var& v)
{
    Variation r;
    r.name = v["nombre"].toString();
    r.description = v["descripcion"].toString();
    r.bars = juce::jlimit (1, 128, (int) v.getProperty ("compases", 2));   // tema entero: hasta 96
    r.swing = (float) (double) v.getProperty ("swing", 0.0);
    r.key = v["tonalidad"].toString();
    r.chords = v["acordes"].toString();
    r.seed = v["semilla"].toString().getLargeIntValue();
    r.index = (int) v.getProperty ("indice", 0);
    r.mood = v["emocion"].toString();
    r.part = juce::jlimit (0, 6, (int) v.getProperty ("parte", 0));
    r.character = juce::jlimit (-1, 7, (int) v.getProperty ("caracter", -1));
    if (auto* pistas = v["pistas"].getDynamicObject())
        for (auto& prop : pistas->getProperties())
        {
            auto idx = instrumentIndex (prop.name.toString());
            if (idx < 0) continue;
            Track t;
            t.type = (Instrument) idx;
            if (auto* arr = prop.value.getArray())
                for (auto& n : *arr)
                    if (n.size() >= 4)
                        t.notes.push_back ({ (int) n[0], (int) n[1], (int) n[2], (int) n[3], n.size() >= 5 ? (int) n[4] : 0 });
            r.tracks.push_back (std::move (t));
        }
    if (auto* dens = v["vivo_densidad"].getArray())
        for (int i = 0; i < juce::jmin (kNumInstruments, dens->size()); ++i)
            r.liveDensity[(size_t) i] = juce::jlimit (-2, 2, (int) (*dens)[i]);
    if (auto* pd = v["vivo_densidad_piezas"].getArray())
        for (int i = 0; i < juce::jmin (DrumMap::kNumPieces, pd->size()); ++i)
            r.livePieceDensity[(size_t) i] = juce::jlimit (-2, 2, (int) (*pd)[i]);
    r.liveSwing = (int) v.getProperty ("vivo_swing", -1);
    // Sesiones guardadas con la rejilla antigua de semicorcheas: se pasan a la fina.
    const int grid = (int) v.getProperty ("rejilla", kCoarseStepsPerBar);
    if (grid != kStepsPerBar && grid > 0 && kStepsPerBar % grid == 0)
        for (auto& t : r.tracks)
            for (auto& n : t.notes) { n.step *= kStepsPerBar / grid; n.length *= kStepsPerBar / grid; }
    return r;
}

Track Track::withoutOverlaps() const
{
    Track t = *this;
    std::sort (t.notes.begin(), t.notes.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    for (size_t i = 0; i < t.notes.size(); ++i)
        for (size_t j = i + 1; j < t.notes.size(); ++j)
            if (t.notes[j].pitch == t.notes[i].pitch)
            {
                if (t.notes[j].step > t.notes[i].step)
                    t.notes[i].length = juce::jmax (1, juce::jmin (t.notes[i].length, t.notes[j].step - t.notes[i].step));
                break;
            }
    return t;
}

bool Track::isMonophonic (Instrument t)
{
    return t == Instrument::Bass || t == Instrument::Lead || t == Instrument::Pluck || t == Instrument::Synth;
}

Track Track::playable (int totalSteps) const
{
    Track t = withoutOverlaps();
    if (type == Instrument::Drums) return t;
    const bool mono = isMono();
    for (size_t i = 0; i < t.notes.size(); ++i)
    {
        auto& n = t.notes[i];
        int end = n.step + juce::jmax (1, n.length);
        if (totalSteps > 0) end = juce::jmin (end, totalSteps);
        if (mono)
            for (size_t j = i + 1; j < t.notes.size(); ++j)
                if (t.notes[j].step > n.step) { end = juce::jmin (end, t.notes[j].step); break; }
        n.length = juce::jmax (1, end - n.step);
    }
    return t;
}

bool MidiExport::writeKit (const Variation& v, const std::vector<std::pair<juce::String, Track>>& parts, double bpm, const juce::File& file)
{
    constexpr int ppq = 960;
    constexpr int ticksPerStep = ppq / kStepsPerBeat;
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);

    juce::MidiMessageSequence tempo;
    tempo.addEvent (juce::MidiMessage::textMetaEvent (3, v.name), 0);
    tempo.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / juce::jmax (20.0, bpm))), 0);
    tempo.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    tempo.addEvent (juce::MidiMessage::endOfTrack(), (double) v.totalSteps() * ticksPerStep);
    mf.addTrack (tempo);

    int channel = 1;
    for (auto& part : parts)
    {
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, part.first), 0);
        for (auto& n : part.second.playable (v.totalSteps()).notes)
        {
            const double start = n.step * ticksPerStep + (isSwungStep (n.step) ? v.swing * kSixteenth * ticksPerStep : 0.0);
            const int endStep = n.step + juce::jmax (1, n.length);   // el final también lleva el swing de su paso: no pisa la siguiente
            const double len = juce::jmax (1.0, endStep * ticksPerStep + (isSwungStep (endStep) ? v.swing * kSixteenth * ticksPerStep : 0.0) - start - 1);
            seq.addEvent (juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) juce::jlimit (1, 127, n.velocity)), start);
            seq.addEvent (juce::MidiMessage::noteOff (channel, n.pitch), start + len);
        }
        seq.addEvent (juce::MidiMessage::endOfTrack(), (double) v.totalSteps() * ticksPerStep);
        seq.updateMatchedPairs();
        seq.sort();
        mf.addTrack (seq);
        channel = channel % 16 + 1;
    }
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && mf.writeTo (out);
}

juce::MidiFile MidiExport::build (const Variation& v, const Track& t, double bpm)
{
    constexpr int ppq = 960;
    constexpr int ticksPerStep = ppq / kStepsPerBeat;
    const int channel = t.type == Instrument::Drums ? 10 : 1;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, v.name), 0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / juce::jmax (20.0, bpm))), 0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);

    for (auto& n : t.playable (v.totalSteps()).notes)
    {
        const double start = n.step * ticksPerStep + (isSwungStep (n.step) ? v.swing * kSixteenth * ticksPerStep : 0.0);
        const int endStep = n.step + juce::jmax (1, n.length);   // el final también lleva el swing de su paso: no pisa la siguiente
            const double len = juce::jmax (1.0, endStep * ticksPerStep + (isSwungStep (endStep) ? v.swing * kSixteenth * ticksPerStep : 0.0) - start - 1);
        seq.addEvent (juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) juce::jlimit (1, 127, n.velocity)), start);
        seq.addEvent (juce::MidiMessage::noteOff (channel, n.pitch), start + len);
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), (double) v.totalSteps() * ticksPerStep);
    seq.updateMatchedPairs();
    seq.sort();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (seq);
    return mf;
}

bool MidiExport::write (const Variation& v, const Track& t, double bpm, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && build (v, t, bpm).writeTo (out, 1);
}

juce::String MidiExport::fileNameFor (const Variation& v, const juce::String& suffix)
{
    auto base = juce::File::createLegalFileName (v.name.isNotEmpty() ? v.name : "Variacion").replaceCharacter (' ', '_');
    return base + "_" + suffix + ".mid";
}

juce::String MidiExport::fileNameFor (const Variation& v, const Track& t)
{
    return fileNameFor (v, infoFor (t.type).id);
}

juce::String gridChoiceLabel (int n)
{
    switch (n)
    {
        case 4:  return U ("4 (negras)");
        case 8:  return U ("8 (corcheas)");
        case 12: return U ("12 (tresillos de corchea)");
        case 16: return U ("16 (semicorcheas)");
        case 24: return U ("24 (tresillos de semicorchea)");
        case 32: return U ("32 (fusas)");
        case 48: return U ("48 (tresillos de fusa)");
        case 96: return U ("96 (libre)");
        default: return juce::String (n);
    }
}
