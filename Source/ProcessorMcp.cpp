#include "PluginProcessor.h"
#include "Rhythm.h"
#include "Tweaks.h"
#include "Text.h"

// ============================================================================
// Herramientas de Claude para manejar el plugin al completo (v1.0.23):
// opciones de cada pista, ajustes en vivo, edición de notas, deshacer/nuevo,
// escucha y vista, sonido de cada pista y presets de configuración.
// ============================================================================

namespace
{
    struct TrackRef { Instrument type = Instrument::Drums; int piece = -1; bool ok = false; };

    TrackRef parseTrack (const juce::String& raw)
    {
        TrackRef r;
        const auto name = raw.trim();
        auto key = name.toLowerCase().replace (" ", "_");
        if (key.isEmpty()) return r;
        if (key == "percusion" || key == U ("percusión") || key == "drums" || key == "kit" || key == U ("batería"))
            key = "bateria";
        if (const int idx = instrumentIndex (key); idx >= 0) { r.type = static_cast<Instrument> (idx); r.ok = true; return r; }
        for (auto& info : allInstruments())
            if (info.label.equalsIgnoreCase (name)) { r.type = info.type; r.ok = true; return r; }
        if (const int note = DrumMap::noteFor (key); note >= 0)
        {
            r.piece = DrumMap::indexForNote (note);
            r.ok = r.piece >= 0;
            return r;
        }
        for (int i = 0; i < DrumMap::kNumPieces; ++i)
            if (DrumMap::all()[(size_t) i].label.equalsIgnoreCase (name)) { r.piece = i; r.ok = true; return r; }
        return r;
    }

    juce::String trackId (const TrackRef& t)
    {
        return t.piece >= 0 ? juce::String (DrumMap::all()[(size_t) t.piece].id) : juce::String (infoFor (t.type).id);
    }

    juce::String trackListText()
    {
        juce::StringArray ids;
        for (auto& i : allInstruments()) ids.add (i.id);
        for (auto& p : DrumMap::all()) ids.add (p.id);
        return ids.joinIntoString (", ");
    }

    // Índice del valor elegido: número, texto exacto (sin mayúsculas) o único texto que lo contiene.
    int matchValue (const juce::var& v, const juce::StringArray& values)
    {
        if (v.isInt() || v.isInt64() || v.isDouble() || v.isBool())
        {
            const int i = (int) v;
            return juce::isPositiveAndBelow (i, values.size()) ? i : -1;
        }
        const auto text = v.toString().trim();
        if (text.isEmpty()) return -1;
        if (text.containsOnly ("0123456789")) { const int i = text.getIntValue(); return juce::isPositiveAndBelow (i, values.size()) ? i : -1; }
        for (int i = 0; i < values.size(); ++i) if (values[i].equalsIgnoreCase (text)) return i;
        int found = -1;
        for (int i = 0; i < values.size(); ++i)
            if (values[i].containsIgnoreCase (text)) { if (found >= 0) return -1; found = i; }
        return found;
    }

    int parseNote (const juce::var& v)
    {
        if (v.isInt() || v.isInt64() || v.isDouble()) return juce::jlimit (-1, 127, (int) v);
        const auto t = v.toString().trim();
        if (t.containsOnly ("0123456789")) return juce::jlimit (-1, 127, t.getIntValue());
        return McpFormat::parseNoteName (t);
    }

    juce::var optionToVar (const RhythmOptions::Option& o, int value)
    {
        auto* d = new juce::DynamicObject();
        d->setProperty ("nombre", o.name);
        d->setProperty ("valor", o.values[value]);
        d->setProperty ("valores", o.values);
        if (o.help.isNotEmpty()) d->setProperty ("ayuda", o.help);
        return juce::var (d);
    }

    juce::var listChoice (const juce::String& name, const juce::StringArray& values, int value)
    {
        auto* d = new juce::DynamicObject();
        d->setProperty ("nombre", name);
        d->setProperty ("valor", values[value]);
        d->setProperty ("valores", values);
        return juce::var (d);
    }

    // Aplica {"Nombre": valor} sobre un bloque de opciones.
    template <size_t N>
    void applyOptionBlock (const juce::var& block, const std::vector<RhythmOptions::Option>& opts, std::array<int, N>& values,
                           juce::StringArray& changed, juce::StringArray& errors)
    {
        auto* obj = block.getDynamicObject();
        if (obj == nullptr) return;
        for (auto& prop : obj->getProperties())
        {
            const auto name = prop.name.toString();
            int which = -1;
            for (size_t i = 0; i < opts.size() && i < N; ++i)
                if (opts[i].name.equalsIgnoreCase (name)) which = (int) i;
            if (which < 0)
                for (size_t i = 0; i < opts.size() && i < N; ++i)
                    if (opts[i].name.containsIgnoreCase (name)) { which = (int) i; break; }
            if (which < 0) { errors.add (U ("opción desconocida: ") + name); continue; }
            const int v = matchValue (prop.value, opts[(size_t) which].values);
            if (v < 0) { errors.add (opts[(size_t) which].name + U (": valor no válido \"") + prop.value.toString() + "\""); continue; }
            values[(size_t) which] = v;
            changed.add (opts[(size_t) which].name + " = " + opts[(size_t) which].values[v]);
        }
    }

    // ------------------------------------------------------------------ nombres unificados (#25)
    // Los datos no cambian (mismos presets y estados): solo hay un nombre para cada idea. Los nombres
    // viejos siguen funcionando igual y la respuesta avisa en "obsoleto".

    // Bajo: Seguir kick (interruptor) + Evitar el kick (extra 2) = "Relación con el kick", como en el panel.
    const juce::StringArray& kickRelationValues()
    {
        static const juce::StringArray v { U ("Según género"), U ("Sigue al kick"), U ("Evita el kick"), U ("Libre") };
        return v;
    }
    int kickRelationOf (const InstrumentConfig& c)
    {
        if (c.extra[2] == 0) return 0;
        if (c.extra[2] == 2) return 2;
        return c.toggle ? 1 : 3;
    }
    void setKickRelation (InstrumentConfig& c, int v)
    {
        static const int ex[] = { 0, 1, 2, 1 };
        static const bool tg[] = { true, true, false, false };
        c.extra[2] = ex[juce::jlimit (0, 3, v)];
        c.toggle = tg[juce::jlimit (0, 3, v)];
    }

    // Acordes (Voicing) y synth (Rol): la lista de arriba + la de su extra, como en el panel.
    juce::StringArray mergedValues (Instrument t)
    {
        juce::StringArray items;
        if (t == Instrument::Chords) items.add (U ("Según género"));
        items.addArray (infoFor (t).optionA);
        const auto& extra = RhythmOptions::extrasForInstrument (t)[0].values;
        for (int i = 2; i < extra.size(); ++i) items.add (extra[i]);
        return items;
    }
    int mergedOf (Instrument t, const InstrumentConfig& c)
    {
        const int base = t == Instrument::Chords ? 1 : 0;
        const int countA = infoFor (t).optionA.size();
        if (c.extra[0] >= 2) return base + countA + c.extra[0] - 2;
        if (t == Instrument::Chords && c.extra[0] == 0 && c.optionA == 0) return 0;
        return base + c.optionA;
    }
    void setMerged (Instrument t, InstrumentConfig& c, int index)
    {
        const int base = t == Instrument::Chords ? 1 : 0;
        const int countA = infoFor (t).optionA.size();
        if (t == Instrument::Chords && index == 0) { c.optionA = 0; c.extra[0] = 0; return; }
        if (index - base < countA)
        {
            c.optionA = index - base;
            c.extra[0] = (t == Instrument::Synth && c.optionA == 0) ? 0 : 1;
            return;
        }
        c.optionA = 0;
        c.extra[0] = index - base - countA + 2;
    }

    // Batería: un solo "Relleno de fin de frase" para el interruptor Redobles del kit, el redoble del kick,
    // el build-up de snare y clap y el fill del tom.
    const juce::StringArray& fillValues()
    {
        static const juce::StringArray v { U ("Según género"), "No", "Fin de frase", "Build-up" };
        return v;
    }
    int pieceIndex (const char* id) { return DrumMap::indexForNote (DrumMap::noteFor (id)); }
    int fillOf (const SongSettings& s)
    {
        const bool kit = s.instruments[(size_t) Instrument::Drums].toggle;
        const int kick = s.pieces[(size_t) pieceIndex ("kick")].extra[2], snare = s.pieces[(size_t) pieceIndex ("snare")].extra[2];
        if (! kit && kick == 0 && snare == 0) return 0;
        if (! kit && kick <= 1 && snare <= 1) return 1;
        return snare == 3 ? 3 : 2;
    }
    void setFill (SongSettings& s, int v)
    {
        static const bool kit[] = { false, false, true, true };
        static const int kick[] = { 0, 1, 2, 2 }, snare[] = { 0, 1, 2, 3 }, tom[] = { 0, 1, 2, 2 };
        v = juce::jlimit (0, 3, v);
        s.instruments[(size_t) Instrument::Drums].toggle = kit[v];
        s.pieces[(size_t) pieceIndex ("kick")].extra[2] = kick[v];
        s.pieces[(size_t) pieceIndex ("snare")].extra[2] = snare[v];
        s.pieces[(size_t) pieceIndex ("clap")].extra[2] = snare[v];
        s.pieces[(size_t) pieceIndex ("tom")].extra[0] = tom[v];
    }

    // Cambia los nombres nuevos de "ritmo"/"extras" por los internos y apunta los viejos como obsoletos.
    juce::var translateBlock (const juce::var& block, bool extras, int piece, Instrument type, juce::StringArray& obsolete)
    {
        auto* obj = block.getDynamicObject();
        if (obj == nullptr) return block;
        auto* out = new juce::DynamicObject();
        const juce::String pieceId = piece >= 0 ? juce::String (DrumMap::all()[(size_t) piece].id) : juce::String();
        for (auto& prop : obj->getProperties())
        {
            auto name = prop.name.toString();
            if (! extras && name.equalsIgnoreCase ("Desplazamiento")) name = U ("Posición");
            else if (extras && name.equalsIgnoreCase (U ("Dónde cae"))) name = U ("Posición");
            else if (name.equalsIgnoreCase (U ("Posición")))
                obsolete.add (extras ? U ("extras.Posición → usa \"Dónde cae\"") : U ("ritmo.Posición → usa \"Desplazamiento\""));
            if (extras)
            {
                if (type == Instrument::Bass && name.containsIgnoreCase ("Evitar")) obsolete.add (U ("extras.Evitar el kick → usa relacion_kick"));
                if (type == Instrument::Synth && name.containsIgnoreCase ("Rol")) obsolete.add (U ("extras.Rol extra → usa rol"));
                if (type == Instrument::Chords && name.containsIgnoreCase ("Voicing")) obsolete.add (U ("extras.Voicing extra → usa voicing"));
                if (type == Instrument::Lead && name.equalsIgnoreCase ("Forma")) obsolete.add (U ("extras.Forma → usa forma (la Frase de ritmo)"));
                if ((pieceId == "kick" && name.containsIgnoreCase ("Redoble")) || ((pieceId == "snare" || pieceId == "clap") && name.containsIgnoreCase ("Build"))
                    || (pieceId == "tom" && name.containsIgnoreCase ("Fill")))
                    obsolete.add (name + U (" → usa relleno en la pista bateria"));
            }
            out->setProperty (name, prop.value);
        }
        return juce::var (out);
    }

    juce::String presetSafeName (const juce::String& name)
    {
        return juce::File::createLegalFileName (name.trim()).trim();
    }
}

// ----------------------------------------------------------------------------- Presets

juce::File RhythmAIProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Rhythm AI").getChildFile ("Presets");
}

juce::Array<juce::File> RhythmAIProcessor::listPresets() const
{
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.rhythmai");
    files.sort();
    return files;
}

bool RhythmAIProcessor::savePreset (const juce::String& name, juce::File& written, juce::String& error)
{
    const auto safe = presetSafeName (name);
    if (safe.isEmpty()) { error = U ("ponle un nombre al preset"); return false; }
    auto* root = new juce::DynamicObject();
    juce::var rootVar (root);
    root->setProperty ("tipo", "rhythm-ai-preset");
    // version 2 (Rhythm AI 2): los mismos campos que la 1, así Rhythm AI 1 también los abre.
    root->setProperty ("version", 2);
    root->setProperty ("plugin", JucePlugin_VersionString);
    root->setProperty ("nombre", name.trim());
    root->setProperty ("ajustes", settings.toVar());
    root->setProperty ("sonidos_de_pista", soundsToVar());
    presetFolder().createDirectory();
    written = presetFolder().getChildFile (safe + ".rhythmai");
    // Un preset de Rhythm AI 1 que se va a sobrescribir se guarda antes como .v1.bak (una vez).
    if (written.existsAsFile() && (int) juce::JSON::parse (written.loadFileAsString()).getProperty ("version", 1) < 2)
    {
        const auto bak = written.getSiblingFile (written.getFileName() + ".v1.bak");
        if (! bak.existsAsFile()) written.copyFileTo (bak);
    }
    if (! written.replaceWithText (juce::JSON::toString (rootVar, false)))
    {
        error = U ("no se pudo escribir ") + written.getFullPathName();
        return false;
    }
    statusText = U ("Preset guardado: ") + safe;
    sendChangeMessage();
    return true;
}

bool RhythmAIProcessor::loadPreset (const juce::File& file, juce::String& error)
{
    const auto root = juce::JSON::parse (file.loadFileAsString());
    if (! root.isObject() || root["tipo"].toString() != "rhythm-ai-preset")
    {
        error = file.existsAsFile() ? U ("no es un preset de Rhythm AI: ") + file.getFileName()
                                    : U ("no existe ") + file.getFullPathName();
        return false;
    }
    const int version = (int) root.getProperty ("version", 1);
    settings.fromVar (root["ajustes"]);   // la 1 y la 2 guardan los mismos campos: se leen igual
    juce::StringArray missing;
    soundsFromVar (root["sonidos_de_pista"], missing);
    ++settingsVersion;
    publishSelected();
    statusText = U ("Preset cargado: ") + file.getFileNameWithoutExtension()
               + (version < 2 ? U (" (de Rhythm AI 1)") : version > 2 ? U (" (de una versión más nueva: puede faltar algo)") : juce::String())
               + (missing.isEmpty() ? juce::String() : U (". No encuentro: ") + missing.joinIntoString (", "));
    sendChangeMessage();
    return true;
}

// ----------------------------------------------------------------------------- Edición de notas

bool RhythmAIProcessor::applyNoteEdits (Instrument type, int piece, const juce::var& changes, int stepsPerBar,
                                        juce::StringArray& done, juce::StringArray& errors)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) { errors.add (U ("no hay variación elegida")); return false; }
    auto* list = changes.getArray();
    if (list == nullptr || list->isEmpty()) { errors.add (U ("\"cambios\" debe ser una lista")); return false; }
    if (stepsPerBar <= 0 || kStepsPerBar % stepsPerBar != 0) { errors.add (U ("pasos_por_compas debe dividir 96 (16, 24, 32, 48, 96...)")); return false; }
    const int unit = kStepsPerBar / stepsPerBar;

    beginEdit();
    auto& v = variations[(size_t) selected];
    auto* t = v.find (type);
    if (t == nullptr)
    {
        Track nt;
        nt.type = type;
        v.tracks.push_back (nt);
        t = &v.tracks.back();
    }
    const int total = v.totalSteps();
    const bool drums = type == Instrument::Drums;

    auto pitchFor = [&] (const juce::var& c, const char* key) -> int
    {
        if (drums && piece >= 0 && ! c.hasProperty (key)) return DrumMap::all()[(size_t) piece].note;
        const auto n = c[key];
        if (drums && n.isString())
            if (const int note = DrumMap::noteFor (n.toString()); note >= 0) return note;
        return parseNote (n);
    };
    auto findNote = [&] (int step, int pitch)
    {
        // La nota que empieza en ese paso (o, si no hay, la que suena en él).
        auto it = std::find_if (t->notes.begin(), t->notes.end(), [&] (const Note& n) { return n.pitch == pitch && n.step == step; });
        if (it == t->notes.end())
            it = std::find_if (t->notes.begin(), t->notes.end(), [&] (const Note& n) { return n.pitch == pitch && n.step <= step && step < n.step + n.length; });
        return it;
    };

    int applied = 0;
    for (int i = 0; i < list->size(); ++i)
    {
        const auto& c = (*list)[i];
        const auto what = c["accion"].toString().toLowerCase().trim();
        const auto where = U ("cambio ") + juce::String (i + 1) + ": ";
        if (what == "vaciar")
        {
            if (drums && piece >= 0)
            {
                const int note = DrumMap::all()[(size_t) piece].note;
                t->notes.erase (std::remove_if (t->notes.begin(), t->notes.end(), [note] (const Note& n) { return n.pitch == note; }), t->notes.end());
            }
            else t->notes.clear();
            ++applied;
            continue;
        }
        const int step = (int) c.getProperty ("paso", -1) * unit;
        const int pitch = pitchFor (c, "nota");
        if (! juce::isPositiveAndBelow (step, total)) { errors.add (where + U ("paso fuera de la variación")); continue; }
        if (pitch < 0) { errors.add (where + U ("falta la nota (número MIDI o nombre)")); continue; }

        if (what == "poner")
        {
            const int defLen = drums ? (pitch == DrumMap::kRiserNote ? kStepsPerBar : kSixteenth) : 2 * kSixteenth;
            const int len = c.hasProperty ("duracion") ? juce::jmax (1, (int) c["duracion"] * unit) : defLen;
            t->notes.erase (std::remove_if (t->notes.begin(), t->notes.end(), [&] (const Note& n) { return n.pitch == pitch && n.step == step; }), t->notes.end());
            t->notes.push_back ({ step, juce::jmin (len, total - step), pitch, juce::jlimit (1, 127, (int) c.getProperty ("velocity", 100)) });
            ++applied;
            continue;
        }
        auto it = findNote (step, pitch);
        if (it == t->notes.end()) { errors.add (where + U ("no hay nota ") + juce::String (pitch) + U (" en el paso ") + c["paso"].toString()); continue; }
        if (what == "quitar") t->notes.erase (it);
        else if (what == "velocity") it->velocity = juce::jlimit (1, 127, (int) c.getProperty ("velocity", it->velocity));
        else if (what == "duracion") it->length = juce::jlimit (1, total - it->step, (int) c.getProperty ("duracion", 1) * unit);
        else if (what == "mover")
        {
            const int ns = c.hasProperty ("nuevo_paso") ? (int) c["nuevo_paso"] * unit : it->step;
            const int np = c.hasProperty ("nueva_nota") ? pitchFor (c, "nueva_nota") : it->pitch;
            if (! juce::isPositiveAndBelow (ns, total) || np < 0) { errors.add (where + U ("destino no válido")); continue; }
            it->step = ns;
            it->pitch = np;
            it->length = juce::jmin (it->length, total - ns);
        }
        else { errors.add (where + U ("acción desconocida \"") + what + U ("\" (poner, quitar, mover, velocity, duracion, vaciar)")); continue; }
        ++applied;
    }
    std::sort (t->notes.begin(), t->notes.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    if (applied == 0) { if (! undoStack.empty()) undoStack.pop_back(); return false; }
    publishSelected();
    sendChangeMessage();
    done.add (juce::String (applied) + U (" cambios en ") + (piece >= 0 ? DrumMap::all()[(size_t) piece].label : infoFor (type).label)
              + U (" (se deshacen juntos con Deshacer)."));
    return true;
}

// ----------------------------------------------------------------------------- Herramientas

juce::var RhythmAIProcessor::handleMcpTool (const juce::var& cmd, juce::StringArray& done, juce::StringArray& errors, bool& ok)
{
    auto* out = new juce::DynamicObject();
    juce::var outVar (out);
    const auto action = cmd["accion"].toString();
    const auto trackText = cmd["pista"].toString();
    const auto ref = parseTrack (trackText);
    auto needTrack = [&]
    {
        if (ref.ok) return true;
        ok = false;
        errors.add (trackText.isEmpty() ? U ("falta \"pista\". Válidas: ") + trackListText()
                                        : U ("pista desconocida \"") + trackText + U ("\". Válidas: ") + trackListText());
        return false;
    };
    const int slot = ref.piece >= 0 ? Samples::slotForPiece (ref.piece) : Samples::slotForInstrument (ref.type);

    // Descripción completa de una pista: valores actuales y valores posibles.
    auto describe = [this] (const TrackRef& r)
    {
        auto* d = new juce::DynamicObject();
        d->setProperty ("pista", trackId (r));
        const bool isPiece = r.piece >= 0;
        const bool isKit = r.type == Instrument::Drums && ! isPiece;
        d->setProperty ("nombre", isPiece ? DrumMap::all()[(size_t) r.piece].label : infoFor (r.type).label);
        if (isKit)
        {
            d->setProperty ("activa", settings.percussionEnabled());
            juce::StringArray on;
            for (int i = 0; i < DrumMap::kNumPieces; ++i) if (settings.pieces[(size_t) i].enabled) on.add (DrumMap::all()[(size_t) i].id);
            d->setProperty ("piezas_activas", on);
            d->setProperty ("nota", U ("Las opciones rítmicas, el patrón y la nota de salida van por pieza (kick, snare...)."));
        }
        else if (isPiece)
        {
            const auto& c = settings.pieces[(size_t) r.piece];
            d->setProperty ("activa", c.enabled);
            d->setProperty ("bloqueada", c.locked);
            d->setProperty ("densidad", juce::roundToInt (c.density * 100.0f));
            d->setProperty ("patron", listChoice (U ("Patrón"), { U ("Según género"), "Simple", "Complejo" }, juce::jlimit (0, 2, c.pattern)));
            d->setProperty ("nota_salida", c.note < 0 ? juce::var ("auto") : juce::var (c.note));
            d->setProperty ("nota_salida_ahora", settings.outputNoteFor (r.piece, settings.enabledPieceCount() <= 1));
        }
        else
        {
            const auto& c = settings.instruments[(size_t) r.type];
            const auto& info = infoFor (r.type);
            d->setProperty ("activa", c.enabled);
            d->setProperty ("bloqueada", c.locked);
            d->setProperty ("densidad", juce::roundToInt (c.density * 100.0f));
            d->setProperty ("octava", c.octave);
            if (info.optionA.size() > 0) d->setProperty ("opcion_a", listChoice (info.optionAName, info.optionA, juce::jlimit (0, info.optionA.size() - 1, c.optionA)));
            if (info.optionB.size() > 0) d->setProperty ("opcion_b", listChoice (info.optionBName, info.optionB, juce::jlimit (0, info.optionB.size() - 1, c.optionB)));
            if (info.toggleName.isNotEmpty())
            {
                auto* tg = new juce::DynamicObject();
                tg->setProperty ("nombre", info.toggleName);
                tg->setProperty ("valor", c.toggle);
                d->setProperty ("interruptor", juce::var (tg));
            }
        }
        if (! isKit)
        {
            const auto& rv = isPiece ? settings.pieces[(size_t) r.piece].rhythm : settings.instruments[(size_t) r.type].rhythm;
            const auto& ev = isPiece ? settings.pieces[(size_t) r.piece].extra : settings.instruments[(size_t) r.type].extra;
            juce::Array<juce::var> rhythm, extras;
            const auto& common = RhythmOptions::common();
            for (size_t i = 0; i < common.size() && i < rv.size(); ++i) rhythm.add (optionToVar (common[i], juce::jlimit (0, common[i].values.size() - 1, rv[i])));
            const auto& xs = isPiece ? RhythmOptions::extrasForPiece (r.piece) : RhythmOptions::extrasForInstrument (r.type);
            for (size_t i = 0; i < xs.size() && i < ev.size(); ++i) extras.add (optionToVar (xs[i], juce::jlimit (0, xs[i].values.size() - 1, ev[i])));
            d->setProperty ("ritmo", rhythm);
            d->setProperty ("extras", extras);
        }
        // Nombres unificados (#25): un control por idea, como en el panel.
        {
            auto* u = new juce::DynamicObject();
            if (isKit) u->setProperty ("relleno", listChoice (U ("Relleno de fin de frase"), fillValues(), fillOf (settings)));
            else if (isPiece)
            {
                const auto& c = settings.pieces[(size_t) r.piece];
                u->setProperty ("complejidad", listChoice ("Complejidad", { U ("Según género"), "Simple", "Complejo" }, juce::jlimit (0, 2, c.pattern)));
                if (juce::String (DrumMap::all()[(size_t) r.piece].id) == "kick")
                    u->setProperty ("patron", listChoice (U ("Patrón"), RhythmOptions::extrasForPiece (r.piece)[0].values, c.extra[0]));
            }
            else
            {
                const auto& c = settings.instruments[(size_t) r.type];
                if (r.type == Instrument::Bass) u->setProperty ("relacion_kick", listChoice (U ("Relación con el kick"), kickRelationValues(), kickRelationOf (c)));
                if (r.type == Instrument::Synth) u->setProperty ("rol", listChoice ("Rol", mergedValues (r.type), mergedOf (r.type, c)));
                if (r.type == Instrument::Chords) u->setProperty ("voicing", listChoice ("Voicing", mergedValues (r.type), mergedOf (r.type, c)));
                if (r.type == Instrument::Lead || r.type == Instrument::Pluck || r.type == Instrument::Synth)
                    u->setProperty ("forma", listChoice ("Forma", RhythmOptions::common()[(size_t) RPhrase].values, c.rhythm[(size_t) RPhrase]));
            }
            u->setProperty ("nota", U ("Usa estos nombres en ajustes_de_pista. Los viejos (interruptor del bajo, Rol extra, Voicing extra, Forma del lead, "
                                       "patron como complejidad, Posición, redobles por pieza) siguen valiendo, pero están obsoletos."));
            d->setProperty ("unificado", juce::var (u));
        }
        auto* live = new juce::DynamicObject();
        live->setProperty ("densidad", isPiece ? getLivePieceDensity (r.piece) : getLiveDensity (r.type));
        live->setProperty ("densidad_valores", U ("-2 a +2 (") + LiveTweaks::densityLabels().joinIntoString (", ") + ")");
        d->setProperty ("en_vivo", juce::var (live));
        const int s = isPiece ? Samples::slotForPiece (r.piece) : Samples::slotForInstrument (r.type);
        d->setProperty ("sonido", soundLabel (s));
        return juce::var (d);
    };

    if (action == "describir_opciones")
    {
        if (trackText.isNotEmpty())
        {
            if (! needTrack()) return outVar;
            out->setProperty ("pista", describe (ref));
        }
        else
        {
            juce::Array<juce::var> all;
            for (auto& info : allInstruments()) { TrackRef r; r.type = info.type; r.ok = true; all.add (describe (r)); }
            for (int i = 0; i < DrumMap::kNumPieces; ++i) { TrackRef r; r.piece = i; r.ok = true; all.add (describe (r)); }
            out->setProperty ("pistas", all);
        }
        out->setProperty ("swing_en_vivo", LiveTweaks::swingLabels());
        out->setProperty ("swing_ahora", getLiveSwing() < 0 ? juce::String ("Original") : LiveTweaks::swingLabels()[getLiveSwing() + 1]);
        out->setProperty ("fuentes_de_sonido", juce::StringArray { "interno", "sample", "canal_fl", "vst3" });
    }
    else if (action == "ajustes_de_pista")
    {
        if (! needTrack()) return outVar;
        juce::StringArray changed, obsolete;
        auto reportObsolete = [&out, &obsolete]
        {
            obsolete.removeDuplicates (false);
            if (! obsolete.isEmpty()) out->setProperty ("obsoleto", obsolete.joinIntoString ("; "));
        };
        const bool isPiece = ref.piece >= 0;
        const bool isKit = ref.type == Instrument::Drums && ! isPiece;
        if (isKit)
        {
            if (cmd.hasProperty ("activa"))
            {
                const bool on = (bool) cmd["activa"];
                if (! on) for (auto& p : settings.pieces) p.enabled = false;
                else if (! settings.percussionEnabled())
                    for (auto* id : { "kick", "snare", "hat" }) settings.pieces[(size_t) DrumMap::indexForNote (DrumMap::noteFor (id))].enabled = true;
                changed.add (on ? U ("percusión activa") : U ("percusión apagada"));
            }
            if (cmd.hasProperty ("relleno"))
            {
                const int v = matchValue (cmd["relleno"], fillValues());
                if (v < 0) errors.add (U ("relleno no válido (") + fillValues().joinIntoString (", ") + ")");
                else { setFill (settings, v); changed.add (U ("relleno de fin de frase = ") + fillValues()[v]); }
            }
            for (auto* k : { "ritmo", "extras", "patron", "nota_salida", "densidad", "octava" })
                if (cmd.hasProperty (k)) errors.add (juce::String (k) + U (": en percusión va por pieza (kick, snare...)"));
        }
        else if (isPiece)
        {
            auto& c = settings.pieces[(size_t) ref.piece];
            if (cmd.hasProperty ("activa"))    { c.enabled = (bool) cmd["activa"]; changed.add (c.enabled ? "activa" : "apagada"); }
            if (cmd.hasProperty ("bloqueada")) { c.locked = (bool) cmd["bloqueada"]; changed.add (c.locked ? "bloqueada" : "desbloqueada"); }
            if (cmd.hasProperty ("densidad"))
            {
                const double d = (double) cmd["densidad"];
                if (d < 0.0 || d > 100.0) errors.add (U ("densidad fuera de rango (0-100 %): ") + cmd["densidad"].toString());
                else { c.density = (float) (d / 100.0); changed.add ("densidad " + juce::String (juce::roundToInt (d)) + " %"); }
            }
            const bool isKick = juce::String (DrumMap::all()[(size_t) ref.piece].id) == "kick";
            const juce::StringArray complexity { U ("Según género"), "Simple", "Complejo" };
            if (cmd.hasProperty ("complejidad"))
            {
                const int v = matchValue (cmd["complejidad"], complexity);
                if (v < 0) errors.add (U ("complejidad no válida (Según género, Simple, Complejo)")); else { c.pattern = v; changed.add (U ("complejidad ") + complexity[v]); }
            }
            if (cmd.hasProperty ("patron"))
            {
                const auto& kickStyles = RhythmOptions::extrasForPiece (ref.piece);
                const bool text = ! (cmd["patron"].isInt() || cmd["patron"].isDouble() || cmd["patron"].toString().containsOnly ("0123456789"));
                const int asStyle = isKick && text ? matchValue (cmd["patron"], kickStyles[0].values) : -1;
                if (asStyle > 0) { c.extra[0] = asStyle; changed.add (U ("patrón = ") + kickStyles[0].values[asStyle]); }
                else
                {
                    const int v = matchValue (cmd["patron"], complexity);
                    if (v < 0) errors.add (U ("patrón no válido (Según género, Simple, Complejo)")); else { c.pattern = v; changed.add (U ("complejidad ") + complexity[v]); }
                    obsolete.add (U ("patron como Simple/Complejo → usa complejidad") + (isKick ? U (" (en el kick, patron es el estilo: Cuatro al suelo, Galope...)") : juce::String()));
                }
            }
            if (cmd.hasProperty ("nota_salida"))
            {
                const auto t = cmd["nota_salida"].toString().trim();
                const int n = t.equalsIgnoreCase ("auto") ? -1 : parseNote (cmd["nota_salida"]);
                if (n < 0 && ! t.equalsIgnoreCase ("auto")) errors.add (U ("nota_salida no válida"));
                else { c.note = n; changed.add (n < 0 ? U ("nota de salida automática") : U ("nota de salida ") + juce::String (n)); }
            }
            if (cmd.hasProperty ("octava") || cmd.hasProperty ("opcion_a") || cmd.hasProperty ("opcion_b") || cmd.hasProperty ("interruptor"))
                errors.add (U ("octava, opcion_a, opcion_b e interruptor son de los instrumentos melódicos"));
            applyOptionBlock (translateBlock (cmd["ritmo"], false, ref.piece, Instrument::Drums, obsolete), RhythmOptions::common(), c.rhythm, changed, errors);
            applyOptionBlock (translateBlock (cmd["extras"], true, ref.piece, Instrument::Drums, obsolete), RhythmOptions::extrasForPiece (ref.piece), c.extra, changed, errors);
        }
        else
        {
            auto& c = settings.instruments[(size_t) ref.type];
            const auto& info = infoFor (ref.type);
            if (cmd.hasProperty ("activa"))    { c.enabled = (bool) cmd["activa"]; changed.add (c.enabled ? "activa" : "apagada"); }
            if (cmd.hasProperty ("bloqueada")) { c.locked = (bool) cmd["bloqueada"]; changed.add (c.locked ? "bloqueada" : "desbloqueada"); }
            if (cmd.hasProperty ("densidad"))
            {
                const double d = (double) cmd["densidad"];
                if (d < 0.0 || d > 100.0) errors.add (U ("densidad fuera de rango (0-100 %): ") + cmd["densidad"].toString());
                else { c.density = (float) (d / 100.0); changed.add ("densidad " + juce::String (juce::roundToInt (d)) + " %"); }
            }
            if (cmd.hasProperty ("octava"))
            {
                const int o = (int) cmd["octava"];
                if (o < -2 || o > 2) errors.add (U ("octava fuera de rango (-2 a +2): ") + cmd["octava"].toString());
                else { c.octave = o; changed.add ("octava " + juce::String (c.octave)); }
            }
            if (cmd.hasProperty ("relacion_kick"))
            {
                const int v = ref.type == Instrument::Bass ? matchValue (cmd["relacion_kick"], kickRelationValues()) : -1;
                if (v < 0) errors.add (U ("relacion_kick es del bajo: ") + kickRelationValues().joinIntoString (", "));
                else { setKickRelation (c, v); changed.add (U ("relación con el kick = ") + kickRelationValues()[v]); }
            }
            for (auto* key : { "rol", "voicing" })
                if (cmd.hasProperty (key))
                {
                    const auto want = juce::String (key) == "rol" ? Instrument::Synth : Instrument::Chords;
                    const int v = ref.type == want ? matchValue (cmd[key], mergedValues (want)) : -1;
                    if (v < 0) errors.add (juce::String (key) + U (" es de ") + infoFor (want).id + ": " + mergedValues (want).joinIntoString (", "));
                    else { setMerged (want, c, v); changed.add (juce::String (key) + " = " + mergedValues (want)[v]); }
                }
            if (cmd.hasProperty ("forma"))
            {
                const auto& phrase = RhythmOptions::common()[(size_t) RPhrase].values;
                const int v = ref.type == Instrument::Lead || ref.type == Instrument::Pluck || ref.type == Instrument::Synth ? matchValue (cmd["forma"], phrase) : -1;
                if (v < 0) errors.add (U ("forma es de lead, pluck o synth: ") + phrase.joinIntoString (", "));
                else { c.rhythm[(size_t) RPhrase] = v; changed.add ("forma = " + phrase[v]); }
            }
            if (cmd.hasProperty ("opcion_a") && (ref.type == Instrument::Synth || ref.type == Instrument::Chords))
                obsolete.add (U ("opcion_a → usa ") + (ref.type == Instrument::Synth ? "rol" : "voicing"));
            if (cmd.hasProperty ("interruptor") && ref.type == Instrument::Bass) obsolete.add (U ("interruptor (Seguir kick) → usa relacion_kick"));
            if (cmd.hasProperty ("opcion_a"))
            {
                const int v = matchValue (cmd["opcion_a"], info.optionA);
                if (v < 0) errors.add (info.optionAName + U (": valor no válido")); else { c.optionA = v; changed.add (info.optionAName + " = " + info.optionA[v]); }
            }
            if (cmd.hasProperty ("opcion_b"))
            {
                const int v = matchValue (cmd["opcion_b"], info.optionB);
                if (v < 0) errors.add (info.optionBName + U (": valor no válido")); else { c.optionB = v; changed.add (info.optionBName + " = " + info.optionB[v]); }
            }
            if (cmd.hasProperty ("interruptor"))
            {
                if (info.toggleName.isEmpty()) errors.add (U ("este instrumento no tiene interruptor"));
                else { c.toggle = (bool) cmd["interruptor"]; changed.add (info.toggleName + (c.toggle ? U (": sí") : U (": no"))); }
            }
            if (cmd.hasProperty ("patron") || cmd.hasProperty ("nota_salida")) errors.add (U ("patron y nota_salida son de las piezas de percusión"));
            applyOptionBlock (translateBlock (cmd["ritmo"], false, -1, ref.type, obsolete), RhythmOptions::common(), c.rhythm, changed, errors);
            applyOptionBlock (translateBlock (cmd["extras"], true, -1, ref.type, obsolete), RhythmOptions::extrasForInstrument (ref.type), c.extra, changed, errors);
        }
        if (! changed.isEmpty())
        {
            ++settingsVersion;
            done.add (trackId (ref) + ": " + changed.joinIntoString (", "));
            publishSelected();   // p. ej. nota de salida
        }
        if ((bool) cmd.getProperty ("regenerar", false))
        {
            generate (false);
            done.add (statusText);
        }
        else if (! changed.isEmpty() && ! variations.empty())
        {
            // Como en el panel: se rehace solo esta pista en las variaciones, al momento.
            const bool onlyLock = changed.size() == 1 && (changed[0] == "bloqueada" || changed[0] == "desbloqueada");
            if (! onlyLock)
            {
                trackSettingsChanged (ref.type, ref.piece, changed.size() == 1 && cmd.hasProperty ("activa"));
                if (regenerateTracksNow() > 0 || statusText.contains ("Generar")) done.add (statusText);
            }
        }
        sendChangeMessage();
        reportObsolete();
        out->setProperty ("pista", describe (ref));
    }
    else if (action == "ajustes_en_vivo")
    {
        if (getSelected() == nullptr) { ok = false; errors.add (U ("no hay variación elegida: genera primero")); return outVar; }
        if (cmd.hasProperty ("densidad"))
        {
            if (! needTrack()) return outVar;
            const int d = (int) cmd["densidad"];
            if (d < -2 || d > 2) errors.add (U ("densidad en vivo fuera de rango (-2 a +2): ") + cmd["densidad"].toString());
            else
            {
                if (ref.piece >= 0) setLivePieceDensity (ref.piece, d); else setLiveDensity (ref.type, d);
                done.add (U ("Densidad en vivo de ") + trackId (ref) + ": " + juce::String (d));
            }
        }
        if (cmd.hasProperty ("swing"))
        {
            const auto labels = LiveTweaks::swingLabels();
            const int v = matchValue (cmd["swing"], labels);
            if (v < 0) errors.add (U ("swing no válido. Valores: ") + labels.joinIntoString (", "));
            else { setLiveSwing (v - 1); done.add (U ("Swing en vivo: ") + labels[v]); }
        }
        if (done.isEmpty() && errors.isEmpty()) { ok = false; errors.add (U ("manda \"densidad\" (con pista) o \"swing\"")); }
    }
    else if (action == "editar_notas")
    {
        if (! needTrack()) return outVar;
        ok = applyNoteEdits (ref.type, ref.piece, cmd["cambios"], (int) cmd.getProperty ("pasos_por_compas", 16), done, errors);
        if (ok)
            if (auto* v = getSelected())
                if (auto* t = v->find (ref.type))
                {
                    Track shown = ref.piece >= 0 ? pieceOnly (*t, ref.piece) : *t;
                    Variation one;
                    one.name = v->name;
                    one.bars = v->bars;
                    one.tracks.push_back (shown);
                    out->setProperty ("notas", McpFormat::variationToVar (one, true)["pistas"]);
                }
    }
    else if (action == "deshacer_o_nuevo")
    {
        const auto what = cmd["que"].toString();
        if (what == "deshacer")
        {
            const auto name = undoName();
            if (undo()) done.add (U ("Deshecho: ") + name + ".");
            else { ok = false; errors.add (U ("no hay nada que deshacer")); }
        }
        else if (what == "nuevo")
        {
            if (! (bool) cmd.getProperty ("confirmar", false)) { ok = false; errors.add (U ("\"nuevo\" lo borra todo: repite con confirmar true si el usuario lo ha pedido")); }
            else { resetAll(); done.add (statusText); }
        }
        else { ok = false; errors.add (U ("accion debe ser deshacer o nuevo")); }
    }
    else if (action == "escuchar")
    {
        if (cmd.hasProperty ("reproducir"))
        {
            internalPlay = (bool) cmd["reproducir"];
            done.add (internalPlay.load() ? U ("Sonando en el plugin.") : U ("Parado."));
        }
        if (cmd.hasProperty ("ver"))
        {
            const auto v = cmd["ver"].toString().trim();
            ViewRequest r;
            if (v.equalsIgnoreCase ("todas") || v.equalsIgnoreCase ("todos")) r.all = true;
            else
            {
                const auto t = parseTrack (v);
                if (! t.ok) { errors.add (U ("pista desconocida en \"ver\": ") + v); }
                else { r.instrument = (int) t.type; r.piece = t.piece; }
            }
            if (r.all || r.instrument >= 0)
            {
                viewRequest = r;
                ++viewRequestVersion;
                done.add (r.all ? U ("Vista: todas las pistas.") : U ("Vista: ") + v);
            }
        }
        if (cmd.hasProperty ("solo"))
        {
            const auto v = cmd["solo"].toString().trim();
            if (v.isEmpty() || v.equalsIgnoreCase ("ninguna") || v.equalsIgnoreCase ("ninguno") || v.equalsIgnoreCase ("no"))
            {
                soloInstrument = -1;
                soloPiece = -1;
                done.add (U ("Sin solo: suenan todas."));
            }
            else if (const auto t = parseTrack (v); t.ok)
            {
                soloInstrument = (int) t.type;
                soloPiece = t.piece;
                done.add (U ("Solo: ") + v);
            }
            else errors.add (U ("pista desconocida en \"solo\": ") + v);
        }
        for (const char* key : { "mute", "quitar_mute" })
            if (auto* list = cmd[key].getArray())
            {
                const bool on = juce::String (key) == "mute";
                for (auto& item : *list)
                {
                    const auto name = item.toString().trim();
                    if (! on && (name.equalsIgnoreCase ("todas") || name.equalsIgnoreCase ("todo"))) { muteMask = 0; done.add (U ("Sin mute: suena todo lo activado.")); continue; }
                    if (const auto t = parseTrack (name); t.ok) { setMuted (t.type, t.piece, on); done.add ((on ? U ("Mute: ") : U ("Sin mute: ")) + name); }
                    else errors.add (U ("pista desconocida en \"") + key + "\": " + name);
                }
            }
        if (auto* obj = cmd["una_voz"].getDynamicObject())
            for (auto& p : obj->getProperties())
            {
                const auto t = parseTrack (p.name.toString());
                if (! t.ok || t.type == Instrument::Drums) { errors.add (U ("una_voz: pista melódica desconocida: ") + p.name.toString()); continue; }
                setMono (t.type, (bool) p.value);
                done.add (p.name.toString() + ((bool) p.value ? U (": una voz") : U (": las notas se solapan")));
            }
        sendChangeMessage();
        auto* st = new juce::DynamicObject();
        st->setProperty ("sonando", internalPlay.load());
        juce::StringArray muted, poly;
        for (auto& info : allInstruments())
        {
            if (isMuted (info.type, -1)) muted.add (info.id);
            if (info.type != Instrument::Drums && ! isMono (info.type)) poly.add (info.id);
        }
        for (int p = 0; p < DrumMap::kNumPieces; ++p)
            if (isMuted (Instrument::Drums, p)) muted.add (DrumMap::all()[(size_t) p].id);
        st->setProperty ("mute", muted.joinIntoString (", "));
        st->setProperty ("notas_que_se_solapan", poly.joinIntoString (", "));
        st->setProperty ("solo", soloInstrument.load() < 0 ? juce::String ("ninguna")
                                 : soloPiece.load() >= 0 ? juce::String (DrumMap::all()[(size_t) soloPiece.load()].id)
                                                         : juce::String (infoFor (static_cast<Instrument> (soloInstrument.load())).id));
        out->setProperty ("escucha", juce::var (st));
    }
    else if (action == "sonido_de_pista")
    {
        const auto source = cmd["fuente"].toString().toLowerCase().trim();
        if (source.isNotEmpty() || cmd.hasProperty ("abrir_ventana") || cmd.hasProperty ("probar") || cmd.hasProperty ("nota_raiz"))
        {
            if (! needTrack()) return outVar;
            const auto path = cmd["archivo"].toString().trim();
            if (source == "interno") { setSoundSource (slot, SoundInternal); done.add (slotLabel (slot) + U (": sonido interno")); }
            else if (source == "sample")
            {
                if (path.isNotEmpty()) { if (loadSample (slot, juce::File (path))) done.add (statusText); else { ok = false; errors.add (statusText); } }
                else if (sampleIn (slot) != nullptr) { setSoundSource (slot, SoundSample); done.add (slotLabel (slot) + ": " + soundLabel (slot)); }
                else { ok = false; errors.add (U ("esta pista no tiene sample: manda \"archivo\" con la ruta del audio")); }
            }
            else if (source == "canal_fl" || source == "fl")
            {
                setSoundSource (slot, SoundFl);
                done.add (slotLabel (slot) + U (": sale por MIDI al canal de FL. En FL, en el canal del sinte, pon el mismo puerto MIDI que en Rhythm AI (Output port / Input port)."));
            }
            else if (source == "vst3" || source == "vst")
            {
                if (path.isNotEmpty()) { if (loadVst (slot, juce::File (path))) done.add (statusText); else { ok = false; errors.add (statusText); } }
                else if (hosted.has (slot)) { setSoundSource (slot, SoundVst); done.add (slotLabel (slot) + ": " + soundLabel (slot)); }
                else { ok = false; errors.add (U ("esta pista no tiene VST3 cargado: manda \"archivo\" con la ruta del .vst3 (ver recientes)")); }
            }
            else if (source.isNotEmpty()) { ok = false; errors.add (U ("fuente no válida (interno, sample, canal_fl, vst3)")); }
            if (cmd.hasProperty ("nota_raiz"))
            {
                const int n = parseNote (cmd["nota_raiz"]);
                if (n < 0) errors.add (U ("nota_raiz no válida")); else { setSampleRoot (slot, n); done.add (U ("Nota raíz ") + juce::String (n)); }
            }
            if ((bool) cmd.getProperty ("abrir_ventana", false))
            {
                if (hosted.has (slot)) { showVstWindow (slot); done.add (U ("Abierta la ventana de ") + vstName (slot)); }
                else errors.add (U ("no hay VST3 en esta pista"));
            }
            if ((bool) cmd.getProperty ("probar", false))
            {
                if (flSlot() < 0) errors.add (U ("ninguna pista va a un canal de FL: usa fuente canal_fl primero"));
                else { sendTestNotes (flSlot()); done.add (U ("4 notas enviadas al canal de FL: si suenan, la conexión está bien.")); }
            }
            sendChangeMessage();
        }
        juce::Array<juce::var> all;
        auto addSlot = [&] (int s, const juce::String& id)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("pista", id);
            const int src = getSoundSource (s);
            o->setProperty ("fuente", juce::StringArray { "interno", "sample", "canal_fl", "vst3" }[src]);
            o->setProperty ("sonido", soundLabel (s));
            all.add (juce::var (o));
        };
        for (auto& info : allInstruments()) addSlot (Samples::slotForInstrument (info.type), info.id);
        for (int i = 0; i < DrumMap::kNumPieces; ++i) addSlot (Samples::slotForPiece (i), DrumMap::all()[(size_t) i].id);
        out->setProperty ("sonidos", all);
        out->setProperty ("vst3_recientes", recentVsts());
    }
    else if (action == "presets")
    {
        const auto what = cmd["que"].toString();
        const auto name = cmd["nombre"].toString().trim();
        auto findPreset = [&]() -> juce::File
        {
            if (juce::File::isAbsolutePath (name)) return juce::File (name);
            for (auto& f : listPresets()) if (f.getFileNameWithoutExtension().equalsIgnoreCase (name)) return f;
            return presetFolder().getChildFile (presetSafeName (name) + ".rhythmai");
        };
        if (what == "guardar")
        {
            juce::File written; juce::String err;
            if (savePreset (name, written, err)) { done.add (statusText); out->setProperty ("archivo", written.getFullPathName()); }
            else { ok = false; errors.add (err); }
        }
        else if (what == "cargar")
        {
            juce::String err;
            if (loadPreset (findPreset(), err))
            {
                done.add (statusText);
                if ((bool) cmd.getProperty ("regenerar", false)) { generate (false); done.add (statusText); }
            }
            else { ok = false; errors.add (err); }
        }
        else if (what == "borrar")
        {
            auto f = findPreset();
            // F2: si no hay papelera (o falla), se borra; y el mensaje dice lo que pasó de verdad.
            if (! f.existsAsFile() || ! f.hasFileExtension ("rhythmai")) { ok = false; errors.add (U ("no encuentro el preset ") + name); }
            else if (f.moveToTrash()) done.add (U ("Preset a la papelera: ") + f.getFileName());
            else if (f.deleteFile()) done.add (U ("Preset borrado (no se pudo mandar a la papelera): ") + f.getFileName());
            else { ok = false; errors.add (U ("el preset existe pero no se puede borrar: ") + f.getFullPathName()); }
        }
        else if (what != "lista") { ok = false; errors.add (U ("accion debe ser lista, guardar, cargar o borrar")); }
        juce::StringArray names;
        for (auto& f : listPresets()) names.add (f.getFileNameWithoutExtension());
        out->setProperty ("presets", names);
        out->setProperty ("carpeta", presetFolder().getFullPathName());
    }
    else if (action == "leer_flp")
    {
        Flp::Project project;
        juce::String err;
        const juce::File file (cmd["archivo"].toString());
        if (! juce::File::isAbsolutePath (cmd["archivo"].toString()) || ! Flp::read (file, project, err))
        {
            ok = false;
            errors.add (err.isNotEmpty() ? err : U ("manda \"archivo\" con la ruta completa del .flp"));
            return outVar;
        }
        out->setProperty ("tempo", project.bpm);
        out->setProperty ("version_fl", project.version);
        juce::Array<juce::var> channels, parts;
        for (auto& c : project.channels)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("id", c.first);
            o->setProperty ("nombre", project.channelName (c.first));
            channels.add (juce::var (o));
        }
        for (auto& p : project.parts())
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("patron", p.pattern);
            o->setProperty ("canal", p.channel);
            o->setProperty ("notas", p.notes);
            o->setProperty ("nombre", p.label);
            parts.add (juce::var (o));
        }
        out->setProperty ("canales", channels);
        out->setProperty ("partes", parts);
        out->setProperty ("aviso", U ("Un plugin no puede crear canales, efectos ni automatizaciones en FL: de aquí se usan el tempo y las notas "
                                      "(variaciones_de_melodia con archivo, patron y canal)."));
    }
    else if (action == "peticion_pendiente")
    {
        const auto r = takeClaudeRequest();
        if (r.isObject())
        {
            out->setProperty ("peticion", r);
            statusText = U ("Claude está atendiendo tu descripción...");
            sendChangeMessage();
        }
        else out->setProperty ("peticion", U ("No hay ninguna petición pendiente."));
    }
    else
    {
        ok = false;
        errors.add (U ("acción desconocida: ") + action);
    }
    return outVar;
}
