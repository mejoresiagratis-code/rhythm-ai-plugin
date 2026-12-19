#include "PluginProcessor.h"
#include "Identity.h"
#include "PluginEditor.h"
#include <thread>

RhythmAIProcessor::RhythmAIProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    juce::PropertiesFile::Options o;
    o.applicationName = rai::kDataFolder;
    o.filenameSuffix = ".settings";
    o.folderName = rai::kDataFolder;
    o.osxLibrarySubFolder = "Application Support";
    userSettings = std::make_unique<juce::PropertiesFile> (o);
    for (auto& r : sampleRoot) r = 60;
    settings.stepsPerBar = validStepsPerBar ((int) getUserNumber ("pasosPorCompas", kCoarseStepsPerBar));   // la última rejilla elegida

    generateWithRules ({}, "Ejemplos con reglas. Pulsa Generar para crear con las reglas.");
    startTimerHz (10);
    // fl_estado, fl_canales, fl_mixer, fl_patrones: en el hilo del servidor, nunca en el de mensajes (ADR 0003).
    mcp.setDirectHandler ([this] (const juce::String& tool, const juce::var&) -> juce::var
    {
        static const juce::StringArray tools { "fl_estado", "fl_canales", "fl_mixer", "fl_patrones" };
        static const juce::StringArray what { "estado", "canales", "mixer", "patrones" };
        const int k = tools.indexOf (tool);
        return k < 0 ? juce::var() : flProject.readBlocking (what[k]);
    });
    mcp.start();
}

bool RhythmAIProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void RhythmAIProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    hosted.prepare (sr, block);
    drumSynth.prepare (sr);
    toneSynth.prepare (sr);
    samplePlayer.prepare (sr);
}

// ----------------------------------------------------------------------------- Ajustes de usuario

bool RhythmAIProcessor::getUserFlag (const juce::String& key) const { return userSettings->getBoolValue (key, false); }
void RhythmAIProcessor::setUserFlag (const juce::String& key, bool value) { userSettings->setValue (key, value); userSettings->saveIfNeeded(); }
double RhythmAIProcessor::getUserNumber (const juce::String& key, double fallback) const { return userSettings->getDoubleValue (key, fallback); }
void RhythmAIProcessor::setUserNumber (const juce::String& key, double value) { userSettings->setValue (key, value); userSettings->saveIfNeeded(); }
juce::String RhythmAIProcessor::getOllamaModel() const { return userSettings->getValue ("ollamaModel", OllamaGenerator::defaultModel()); }
void RhythmAIProcessor::setOllamaModel (const juce::String& m) { userSettings->setValue ("ollamaModel", m.trim()); userSettings->saveIfNeeded(); }
juce::String RhythmAIProcessor::getOllamaHost() const { return userSettings->getValue ("ollamaHost", OllamaGenerator::defaultHost()); }
void RhythmAIProcessor::setOllamaHost (const juce::String& h) { userSettings->setValue ("ollamaHost", h.trim()); userSettings->saveIfNeeded(); }

void RhythmAIProcessor::setSource (int which, bool on)
{
    userSettings->setValue (which == 0 ? "fuenteIA" : which == 1 ? "fuenteClaude" : "fuenteReglas", on);
    userSettings->saveIfNeeded();
    sendChangeMessage();
}

juce::String RhythmAIProcessor::sourcesText() const
{
    juce::StringArray on;
    if (sourceLocalAI()) on.add (U ("IA local"));
    if (sourceClaude())  on.add ("Claude");
    if (sourceRules())   on.add ("Reglas");
    return on.isEmpty() ? U ("ninguna") : on.joinIntoString (" + ");
}

// ----------------------------------------------------------------------------- Generación

void RhythmAIProcessor::generateWithRules (const std::optional<Variation>& locked, const juce::String& status)
{
    const int count = juce::jlimit (1, 8, settings.variations);
    // Semilla: la pedida una vez (MCP, "Repetir semilla"), la fija o una nueva. Con la misma semilla y los
    // mismos ajustes salen las mismas variaciones.
    const bool freshSeed = nextSeed <= 0 && fixedSeed <= 0;
    const juce::int64 seed = nextSeed > 0 ? nextSeed : fixedSeed > 0 ? fixedSeed : Engine::newSeed (rng);
    nextSeed = 0;
    lastSeed = seed;
    generatedWith = settings;
    const int previous = selected;
    // Con semilla nueva, se evitan los acordes de la tanda anterior (con semilla fija o pedida, todo se repite igual).
    variations = Engine::generate (settings, count, seed, locked ? &*locked : nullptr, freshSeed ? &lastBatchChords : nullptr);
    // Memoria de las 3 últimas tandas (2.0.61: entre la tanda 1 y la 3 se repetía alguna progresión).
    recentBatches.add ([this]
    {
        juce::StringArray c;
        for (auto& v : variations) c.addIfNotAlreadyThere (v.chords);
        return c.joinIntoString ("|");
    }());
    while (recentBatches.size() > 3) recentBatches.remove (0);
    lastBatchChords.clear();
    for (auto& b : recentBatches) lastBatchChords.addTokens (b, "|", {});
    lastBatchChords.removeDuplicates (false);
    // Se queda en la misma posición que tenía elegida (antes volvía siempre a la 1).
    selected = variations.empty() ? -1 : juce::jlimit (0, (int) variations.size() - 1, juce::jmax (0, previous));
    statusText = status;
    publishSelected();
    sendChangeMessage();
}

juce::String RhythmAIProcessor::prepareForGeneration (const std::optional<Variation>& locked)
{
    juce::StringArray notes;
    // 1. La descripción: tempo, tonalidad, compases y pistas pasan a los ajustes (una vez por texto,
    //    para que luego se puedan cambiar a mano).
    if (settings.description != lastDescriptionApplied)
    {
        lastDescriptionApplied = settings.description;
        const auto changed = Description::applyGlobals (settings);
        if (! changed.isEmpty()) { ++settingsVersion; notes.add (U ("De la descripción: ") + changed.joinIntoString (", ")); }
    }
    // 2. Las pistas fijadas mandan en la armonía: su tonalidad y sus acordes pasan a los ajustes.
    if (locked && harmonizeWithLocked())
    {
        const auto h = RuleGenerator::harmonyFromLocked (settings, *locked);
        if (h.found)
        {
            const bool changed = settings.key.root != h.key.root || settings.key.scale != h.key.scale || settings.chordsText != h.chords
                                 || (h.bars > 0 && settings.bars != h.bars);
            settings.key = h.key;
            settings.chordsText = h.chords;
            if (h.bars > 0) settings.bars = h.bars;
            if (changed) ++settingsVersion;
            notes.add (U ("Armonizado con ") + h.from.joinIntoString (" y ") + U (" fijado: ") + h.key.toString() + ", " + h.chords);
        }
    }
    return notes.joinIntoString (". ");
}

bool RhythmAIProcessor::claudeAvailable() const
{
    if (claudeCodePath().isNotEmpty()) return true;
    const auto a = mcp.getActivity();
    if (a.clientTime != juce::Time()) return true;
    return McpServer::checkClaudeDesktop().configured;
}

juce::String RhythmAIProcessor::claudeCodePath() const
{
    // Buscarlo cuesta poco, pero no en cada repintado: se recuerda un minuto.
    const auto now = juce::Time::getMillisecondCounter();
    if (cachedClaudeTime == 0 || now - cachedClaudeTime > 60000)
    {
        cachedClaudePath = ClaudeBridge::findClaudeCode().getFullPathName();
        cachedClaudeTime = juce::jmax ((juce::uint32) 1, now);
    }
    return cachedClaudePath;
}

void RhythmAIProcessor::askClaude (const juce::String& understood)
{
    auto* r = new juce::DynamicObject();
    r->setProperty ("descripcion", settings.description);
    r->setProperty ("entendido_por_palabras_clave", understood);
    r->setProperty ("variaciones", juce::jlimit (1, 8, settings.variations));
    r->setProperty ("creada", juce::Time::getCurrentTime().toISO8601 (true));
    r->setProperty ("instrucciones",
        U ("El usuario escribió esta descripción en Rhythm AI y pulsó Generar. El plugin ya generó variaciones con reglas y palabras clave. "
           "Lee estado_rhythm_ai (ajustes, pistas activas y fijadas, tonalidad y acordes) y crea tú las variaciones que mejor cumplan la "
           "descripción con enviar_variaciones (reemplazar false: se añaden a las del plugin, con nombre que empiece por \"Claude\"). "
           "Respeta las pistas fijadas (no las cambies), la tonalidad y los acordes. Si la descripción pide ajustes concretos (emoción, "
           "movimiento del bajo, agrupaciones...), cámbialos también con ajustes_de_pista o cambiar_ajustes."));
    claudeRequest = juce::var (r);

    const auto exe = claudeCodePath();
    if (exe.isNotEmpty() && ! getUserFlag ("sinClaudeCodeAuto") && mcp.getPort() > 0)
    {
        auto alive = aliveFlag;
        if (ClaudeBridge::runHeadless (juce::File (exe), mcp.getPort(), 300,
                [this, alive] (bool ok, juce::String out)
                {
                    if (! alive->load()) return;
                    if (ok) statusText = U ("Claude: ") + (out.isNotEmpty() ? out : U ("listo."));
                    else
                    {
                        // Sigue pendiente: Claude Desktop la puede atender.
                        juce::SystemClipboard::copyTextToClipboard (ClaudeBridge::desktopPrompt());
                        statusText = U ("Claude Code no pudo atenderla (") + out.upToFirstOccurrenceOf ("\n", false, false).substring (0, 120)
                                   + U ("). En Claude Desktop dile «atiende Rhythm AI» (copiado).");
                    }
                    sendChangeMessage();
                }))
        {
            statusText << U (" Claude Code está leyendo la descripción; sus variaciones se añadirán al final.");
            return;
        }
    }
    juce::SystemClipboard::copyTextToClipboard (ClaudeBridge::desktopPrompt());
    statusText << U (" Para que Claude la interprete, dile en Claude Desktop: «atiende Rhythm AI» (copiado; pégalo con Ctrl+V).");
}

juce::var RhythmAIProcessor::takeClaudeRequest()
{
    auto r = claudeRequest;
    claudeRequest = juce::var();
    return r;
}

void RhythmAIProcessor::generate (bool wantAI)
{
    // Fuentes encendidas (la IA solo escribe loops cortos: el tema entero lo arma el motor de reglas).
    const bool useAI = wantAI && sourceLocalAI() && settings.part != Arrange::Song;
    if (! useAI && ! sourceRules())
    {
        const bool claudeOnly = sourceClaude() && settings.description.isNotEmpty() && sendDescriptionToClaude() && claudeAvailable();
        if (claudeOnly)
        {
            askClaude (Description::summary (settings));
            statusText = U ("Solo Claude está encendido: le envié la petición. Las variaciones llegarán cuando las mande; nada se rellena con reglas.");
        }
        else if (wantAI && sourceLocalAI())
            statusText = U ("El tema entero lo arma el motor de reglas, que está apagado. Enciende «Reglas» o elige otra parte.");
        else
            statusText = U ("No hay ninguna fuente que genere (encendidas: ") + sourcesText() + U ("). Enciende IA local o Reglas; con solo Claude escribe una descripción.");
        sendChangeMessage();
        return;
    }
    pushUndo (U ("Generar"));
    std::optional<Variation> locked;
    if (auto* v = getSelected()) locked = *v;

    bool anyEnabled = false;
    for (auto& info : allInstruments()) anyEnabled |= RuleGenerator::isEnabled (settings, info.type);
    if (! anyEnabled)
    {
        statusText = "Activa al menos un instrumento.";
        sendChangeMessage();
        return;
    }

    auto notes = prepareForGeneration (locked);
    const auto understood = Description::summary (settings);
    const bool hasDescription = settings.description.isNotEmpty();
    auto withNotes = [notes] (juce::String status)
    {
        if (notes.isNotEmpty()) status << " " << notes << ".";
        return status;
    };

    // Tema entero: lo arma el motor de reglas (la IA local escribe loops cortos).
    const bool song = settings.part == Arrange::Song;
    if (! useAI || song)
    {
        juce::String st = song ? U ("Tema entero generado con el motor de reglas: ") + Arrange::help (Arrange::Song).fromFirstOccurrenceOf (": ", false, false)
                               : U ("Generado con el motor de reglas.");
        if (hasDescription) st << " " << (understood.isNotEmpty() ? understood + "." : U ("De la descripción no reconocí palabras clave."));
        generateWithRules (locked, withNotes (st));
        if (hasDescription && sourceClaude() && sendDescriptionToClaude() && claudeAvailable()) { askClaude (understood); sendChangeMessage(); }
        return;
    }

    variations.clear();
    selected = -1;
    publishSelected();

    const bool claude = hasDescription && sourceClaude() && sendDescriptionToClaude() && claudeAvailable();
    ollama.start (settings, getOllamaModel(), getOllamaHost(), locked,
        [this] (Variation v, int) { addVariation (std::move (v)); },
        [this, locked, withNotes, understood, hasDescription] (juce::String status, bool finished)
        {
            if (finished && variations.empty() && sourceRules())
            {
                // Ollama no respondió: reglas + palabras clave, y se dice claro.
                juce::String st = status;
                if (hasDescription)
                    st << " " << (understood.isNotEmpty() ? U ("La descripción se aplicó con palabras clave (") + understood.fromFirstOccurrenceOf (": ", false, false) + ")."
                                                          : U ("Sin la IA local la descripción solo usa palabras clave y no reconocí ninguna."));
                generateWithRules (locked, withNotes (st));
            }
            else
            {
                statusText = finished ? withNotes (status) : status;
                sendChangeMessage();
            }
        }, sourceRules());
    if (claude) askClaude (understood);
    sendChangeMessage();
}

void RhythmAIProcessor::addVariation (Variation v)
{
    enableTracksIn ({ v });
    variations.push_back (std::move (v));
    if (selected < 0) { selected = 0; publishSelected(); }
    sendChangeMessage();
}

const Variation* RhythmAIProcessor::getSelected() const
{
    return juce::isPositiveAndBelow (selected, (int) variations.size()) ? &selectedView : nullptr;
}

void RhythmAIProcessor::setLiveDensity (Instrument type, int shift)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return;
    variations[(size_t) selected].liveDensity[(size_t) type] = juce::jlimit (-2, 2, shift);
    publishSelected();
    sendChangeMessage();
}

void RhythmAIProcessor::setLivePieceDensity (int piece, int shift)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size()) || ! juce::isPositiveAndBelow (piece, DrumMap::kNumPieces)) return;
    variations[(size_t) selected].livePieceDensity[(size_t) piece] = juce::jlimit (-2, 2, shift);
    publishSelected();
    sendChangeMessage();
}

int RhythmAIProcessor::getLivePieceDensity (int piece) const
{
    return juce::isPositiveAndBelow (selected, (int) variations.size()) && juce::isPositiveAndBelow (piece, DrumMap::kNumPieces)
               ? variations[(size_t) selected].livePieceDensity[(size_t) piece] : 0;
}

void RhythmAIProcessor::setLiveSwing (int choice)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return;
    variations[(size_t) selected].liveSwing = juce::jlimit (-1, (int) LiveTweaks::swingValues().size() - 1, choice);
    publishSelected();
    sendChangeMessage();
}

void RhythmAIProcessor::setSongSwing (int choice)
{
    settings.swing = juce::jlimit (-1, swingChoices() - 1, choice);
    for (auto& v : variations)
    {
        if (v.seed != 0)
        {
            // Del motor de reglas: su swing pasa a ser el elegido (o el del género).
            v.swing = RuleGenerator::swingFor (settings);
            v.liveSwing = -1;
        }
        else v.liveSwing = settings.swing;   // IA, Claude, Tu melodía: -1 = el suyo
    }
    publishSelected();
    sendChangeMessage();
}

int RhythmAIProcessor::getLiveDensity (Instrument type) const
{
    return juce::isPositiveAndBelow (selected, (int) variations.size()) ? variations[(size_t) selected].liveDensity[(size_t) type] : 0;
}

int RhythmAIProcessor::getLiveSwing() const
{
    return juce::isPositiveAndBelow (selected, (int) variations.size()) ? variations[(size_t) selected].liveSwing : -1;
}


void RhythmAIProcessor::select (int index)
{
    selected = juce::isPositiveAndBelow (index, (int) variations.size()) ? index : -1;
    publishSelected();
    sendChangeMessage();
}

bool RhythmAIProcessor::toggleNote (Instrument type, int step, int cell, int pitch, int velocity)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return false;
    auto& v = variations[(size_t) selected];
    if (v.find (type) == nullptr || ! juce::isPositiveAndBelow (step, v.totalSteps())) return false;
    beginEdit();
    auto* t = v.find (type);

    // Notas de esa altura que tocan la casilla (también tresillos o fusas que no empiezan en ella): se borran.
    const int before = (int) t->notes.size();
    t->notes.erase (std::remove_if (t->notes.begin(), t->notes.end(), [&] (const Note& n)
                                    { return n.pitch == pitch && n.step < step + cell && n.step + n.length > step; }),
                    t->notes.end());
    const bool added = (int) t->notes.size() == before;
    if (added)
    {
        const int len = type == Instrument::Drums ? (pitch == DrumMap::kRiserNote ? kStepsPerBar : kSixteenth) : 2 * kSixteenth;
        t->notes.push_back ({ step, juce::jmin (len, v.totalSteps() - step), pitch, velocity });
        std::sort (t->notes.begin(), t->notes.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
    }
    publishSelected();
    return added;
}

void RhythmAIProcessor::stopForEdit()
{
    internalPlay = false;
    flushVoices = true;
}

juce::uint64 RhythmAIProcessor::enabledMask() const
{
    juce::uint64 m = 0;
    for (int i = 0; i < kNumInstruments; ++i)
        if (settings.instruments[(size_t) i].enabled) m |= (juce::uint64) 1 << i;
    for (int p = 0; p < DrumMap::kNumPieces; ++p)
        if (settings.pieces[(size_t) p].enabled) m |= (juce::uint64) 1 << (16 + p);
    return m;
}

void RhythmAIProcessor::enableTracksIn (const std::vector<Variation>& vs)
{
    for (auto& v : vs)
        for (auto& t : v.tracks)
        {
            if (t.notes.empty()) continue;
            if (t.type != Instrument::Drums) { settings.instruments[(size_t) t.type].enabled = true; continue; }
            for (auto& n : t.notes)
            {
                const int p = DrumMap::indexForNote (n.pitch);
                if (juce::isPositiveAndBelow (p, DrumMap::kNumPieces)) settings.pieces[(size_t) p].enabled = true;
            }
        }
    ++settingsVersion;
}

void RhythmAIProcessor::beginEdit()
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return;
    stopForEdit();
    auto& v = variations[(size_t) selected];
    pushUndo (U ("Editar notas"));

    // Editar a mano fija la densidad en vivo: se parte de lo que se está viendo.
    bool hasDensity = false;
    for (auto d : v.liveDensity) hasDensity |= d != 0;
    for (auto d : v.livePieceDensity) hasDensity |= d != 0;
    if (hasDensity)
    {
        v.tracks = LiveTweaks::apply (v).tracks;
        v.liveDensity.fill (0);
        v.livePieceDensity.fill (0);
    }
}

bool RhythmAIProcessor::moveNote (Instrument type, int step, int pitch, int newStep, int newPitch)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return false;
    auto& v = variations[(size_t) selected];
    auto* t = v.find (type);
    if (t == nullptr) return false;
    newStep = juce::jlimit (0, v.totalSteps() - 1, newStep);
    newPitch = juce::jlimit (0, 127, newPitch);
    if (newStep == step && newPitch == pitch) return true;
    // No se apila sobre otra nota igual.
    for (auto& n : t->notes) if (n.step == newStep && n.pitch == newPitch) return false;
    for (auto& n : t->notes)
        if (n.step == step && n.pitch == pitch)
        {
            n.step = newStep;
            n.pitch = newPitch;
            n.length = juce::jmin (n.length, v.totalSteps() - newStep);
            if (type == Instrument::Drums) n.tune = 0;
            std::sort (t->notes.begin(), t->notes.end(), [] (const Note& a, const Note& b) { return a.step != b.step ? a.step < b.step : a.pitch < b.pitch; });
            publishSelected();
            return true;
        }
    return false;
}

bool RhythmAIProcessor::deleteNote (Instrument type, int step, int pitch)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return false;
    auto* t = variations[(size_t) selected].find (type);
    if (t == nullptr) return false;
    const auto before = t->notes.size();
    t->notes.erase (std::remove_if (t->notes.begin(), t->notes.end(), [&] (const Note& n) { return n.step == step && n.pitch == pitch; }), t->notes.end());
    publishSelected();
    return t->notes.size() != before;
}

void RhythmAIProcessor::setNoteVelocity (Instrument type, int step, int pitch, int velocity)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return;
    auto* t = variations[(size_t) selected].find (type);
    if (t == nullptr) return;
    for (auto& n : t->notes)
        if (n.step == step && n.pitch == pitch) { n.velocity = juce::jlimit (1, 127, velocity); publishSelected(); return; }
}

void RhythmAIProcessor::setNoteLength (Instrument type, int step, int pitch, int length)
{
    if (! juce::isPositiveAndBelow (selected, (int) variations.size())) return;
    auto& v = variations[(size_t) selected];
    auto* t = v.find (type);
    if (t == nullptr) return;
    for (auto& n : t->notes)
        if (n.step == step && n.pitch == pitch)
        {
            const int len = juce::jlimit (1, v.totalSteps() - step, length);
            if (len != n.length) { n.length = len; publishSelected(); }
            return;
        }
}

void RhythmAIProcessor::pushUndo (const juce::String& name)
{
    // Transacción con nombre: guarda las variaciones y la elegida tal como están ahora.
    if (variations.empty()) return;
    undoStack.push_back ({ name, variations, selected, lastSeed, generatedWith });
    if (undoStack.size() > 50) undoStack.erase (undoStack.begin());
}

juce::String RhythmAIProcessor::undoName() const
{
    return undoStack.empty() ? juce::String() : undoStack.back().name;
}

bool RhythmAIProcessor::undo()
{
    if (undoStack.empty()) return false;
    stopForEdit();
    auto step = std::move (undoStack.back());
    undoStack.pop_back();
    variations = std::move (step.variations);
    selected = juce::jlimit (-1, (int) variations.size() - 1, step.selected);
    lastSeed = step.seed;
    generatedWith = step.generatedWith;
    statusText = U ("Deshecho: ") + step.name + ".";
    publishSelected();
    sendChangeMessage();
    return true;
}

std::vector<Engine::TraceRow> RhythmAIProcessor::explainSelected() const
{
    auto* v = getSelected();
    return v != nullptr ? Engine::explain (generatedWith, *v) : std::vector<Engine::TraceRow>();
}

juce::String RhythmAIProcessor::explainSelectedCsv() const
{
    auto* v = getSelected();
    if (v == nullptr || v->seed == 0) return {};
    const auto& g = genreFor (generatedWith.style);
    return Engine::toCsv (explainSelected(), { g.family, g.name, v->mood, Arrange::name (v->part), lastSeed, selected + 1 });
}

std::vector<Engine::Clip> RhythmAIProcessor::clipsToSend() const
{
    std::vector<Engine::Clip> out;
    auto* v = getSelected();
    if (v == nullptr) return out;
    for (auto& c : Engine::toClips (*v, 96))
    {
        const int piece = DrumMap::noteFor (c.track) >= 0 ? DrumMap::indexForNote (DrumMap::noteFor (c.track)) : -1;
        const auto type = piece >= 0 ? Instrument::Drums : (Instrument) juce::jmax (0, instrumentIndex (c.track));
        if (isMuted (type, piece) || (piece >= 0 && isMuted (Instrument::Drums, -1))) continue;
        out.push_back (std::move (c));
    }
    return out;
}

juce::String RhythmAIProcessor::flMapName (const juce::String& track) const { return flMap[juce::Identifier (track)]["nombre"].toString(); }

int RhythmAIProcessor::flMapIndex (const juce::String& track) const
{
    const auto e = flMap[juce::Identifier (track)];
    return e.isObject() ? (int) e["canal"] : -1;
}

void RhythmAIProcessor::setFlMap (const juce::String& track, int index, const juce::String& name)
{
    auto* o = flMap.getDynamicObject();
    if (o == nullptr) { flMap = juce::var (new juce::DynamicObject()); o = flMap.getDynamicObject(); }
    if (index < 0) { o->removeProperty (juce::Identifier (track)); return; }
    auto* e = new juce::DynamicObject();
    e->setProperty ("canal", index);
    e->setProperty ("nombre", name);
    o->setProperty (juce::Identifier (track), juce::var (e));
}

bool RhythmAIProcessor::isMuted (Instrument t, int piece) const
{
    return (muteMask.load() >> muteBit (t, piece)) & 1;
}

void RhythmAIProcessor::setMuted (Instrument t, int piece, bool muted)
{
    const auto bit = (juce::uint64) 1 << muteBit (t, piece);
    auto m = muteMask.load();
    muteMask = muted ? (m | bit) : (m & ~bit);
    sendChangeMessage();
}

int RhythmAIProcessor::mutedCount() const
{
    int n = 0;
    for (auto m = muteMask.load(); m != 0; m &= m - 1) ++n;
    return n;
}

bool RhythmAIProcessor::isMono (Instrument t) const
{
    Track probe;
    probe.type = t;
    probe.voices = voiceMode[(size_t) t];
    return probe.isMono();
}

void RhythmAIProcessor::setMono (Instrument t, bool mono)
{
    if (t == Instrument::Drums) return;
    voiceMode[(size_t) t] = mono == Track::isMonophonic (t) ? 0 : (mono ? 1 : 2);
    publishSelected();   // suena y se guarda ya con el cambio
}

void RhythmAIProcessor::applyVoices (Variation& v) const
{
    for (auto& t : v.tracks) t.voices = voiceMode[(size_t) t.type];
}

void RhythmAIProcessor::publishSelected()
{
    std::shared_ptr<const Playback> copy;
    if (juce::isPositiveAndBelow (selected, (int) variations.size()))
    {
        selectedView = LiveTweaks::apply (variations[(size_t) selected]);
        applyVoices (selectedView);
        auto pb = std::make_shared<Playback>();
        pb->v = selectedView;
        // Solo suenan las pistas y piezas activadas, y cada nota dura exactamente lo que dura (sin solapes).
        publishedMask = enabledMask();
        auto& tracks = pb->v.tracks;
        tracks.erase (std::remove_if (tracks.begin(), tracks.end(), [this] (const Track& t)
                                      { return t.type != Instrument::Drums && ! settings.instruments[(size_t) t.type].enabled; }),
                      tracks.end());
        for (auto& t : tracks)
        {
            if (t.type == Instrument::Drums)
                t.notes.erase (std::remove_if (t.notes.begin(), t.notes.end(), [this] (const Note& n)
                               {
                                   const int p = DrumMap::indexForNote (n.pitch);
                                   return juce::isPositiveAndBelow (p, DrumMap::kNumPieces) && ! settings.pieces[(size_t) p].enabled;
                               }), t.notes.end());
            t = t.playable (pb->v.totalSteps());
            juce::uint64 h = 1469598103934665603ull;
            for (auto& n : t.notes)
                for (int x : { n.step, n.length, n.pitch, n.tune })
                    h = (h ^ (juce::uint64) (juce::uint32) x) * 1099511628211ull;
            pb->hash[(size_t) t.type] = h | 1;
        }
        for (int n = 0; n < 128; ++n) pb->drumOut[(size_t) n] = n;
        for (int i = 0; i < DrumMap::kNumPieces; ++i) pb->aloneOut[(size_t) i] = settings.outputNoteFor (i, true);
        if (auto* drums = selectedView.find (Instrument::Drums))
        {
            juce::String suffix, label;
            auto mapped = settings.percussionForExport (*drums, suffix, label);
            for (size_t i = 0; i < drums->notes.size() && i < mapped.notes.size(); ++i)
                pb->drumOut[(size_t) juce::jlimit (0, 127, drums->notes[i].pitch)] = mapped.notes[i].pitch - drums->notes[i].tune;
        }
        copy = std::move (pb);
    }
    else
        selectedView = {};
    const juce::SpinLock::ScopedLockType sl (activeLock);
    active = std::move (copy);
}

double RhythmAIProcessor::getExportBpm() const
{
    auto b = hostBpm.load();
    return b > 0.0 ? b : settings.bpm;
}

Track RhythmAIProcessor::pieceOnly (const Track& drums, int piece)
{
    Track t { Instrument::Drums, {}, drums.fromAI };
    if (! juce::isPositiveAndBelow (piece, DrumMap::kNumPieces)) return t;
    const int note = DrumMap::all()[(size_t) piece].note;
    for (auto& n : drums.notes) if (n.pitch == note) t.notes.push_back (n);
    return t;
}

Track RhythmAIProcessor::kitOnly (const Track& drums)
{
    Track out = drums;
    out.notes.erase (std::remove_if (out.notes.begin(), out.notes.end(), [] (const Note& n) { return n.pitch == DrumMap::kRiserNote; }), out.notes.end());
    return out;
}

bool RhythmAIProcessor::writePercussion (const Variation& v, const Track& drums, const juce::File& folder, juce::File& written) const
{
    juce::String suffix, label;
    auto perc = settings.percussionForExport (drums, suffix, label);
    written = folder.getChildFile (MidiExport::fileNameFor (v, suffix));
    if (suffix != "percusion") return MidiExport::write (v, perc, getExportBpm(), written);

    // Varias piezas: una pista con nombre por pieza, cada una en su nota de salida.
    std::vector<std::pair<juce::String, Track>> parts;
    for (int p = 0; p < DrumMap::kNumPieces; ++p)
    {
        auto only = pieceOnly (drums, p);
        if (only.notes.empty()) continue;
        for (auto& n : only.notes) { n.pitch = juce::jlimit (0, 127, settings.outputNoteFor (p, false) + n.tune); n.tune = 0; }
        parts.emplace_back (DrumMap::all()[(size_t) p].label, std::move (only));
    }
    return MidiExport::writeKit (v, parts, getExportBpm(), written);
}

juce::String RhythmAIProcessor::dragLabel (Instrument type, int piece) const
{
    if (type == Instrument::Drums)
        if (auto* v = getSelected())
            if (auto* t = v->find (type))
            {
                juce::String suffix, label;
                const auto source = piece >= 0 ? pieceOnly (*t, piece) : kitOnly (*t);
                if (source.notes.empty()) return piece >= 0 ? DrumMap::all()[(size_t) piece].label + juce::String (U (" (vacío)")) : juce::String (U ("Percusión (vacía)"));
                settings.percussionForExport (source, suffix, label);
                return label;
            }
    return infoFor (type).label;
}

juce::File RhythmAIProcessor::exportTrackToTemp (Instrument type, int piece) const
{
    auto* v = getSelected();
    if (v == nullptr) return {};
    auto* t = v->find (type);
    if (t == nullptr) return {};

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (rai::kDataFolder);
    dir.createDirectory();

    if (type == Instrument::Drums)
    {
        const auto source = piece >= 0 ? pieceOnly (*t, piece) : kitOnly (*t);
        if (source.notes.empty()) return {};
        juce::File file;
        return writePercussion (*v, source, dir, file) ? file : juce::File();
    }
    auto file = dir.getChildFile (MidiExport::fileNameFor (*v, *t));
    return MidiExport::write (*v, *t, getExportBpm(), file) ? file : juce::File();
}

bool RhythmAIProcessor::exportMultitrack (const Variation& v, const juce::File& file) const
{
    // Una pista MIDI por instrumento y por pieza de percusión, con su nombre (FL la abre en un canal por pista).
    std::vector<std::pair<juce::String, Track>> parts;
    for (auto& info : allInstruments())
    {
        auto* t = v.find (info.type);
        if (t == nullptr || t->notes.empty()) continue;
        if (info.type != Instrument::Drums) { parts.emplace_back (info.label, *t); continue; }
        for (int p = 0; p < DrumMap::kNumPieces; ++p)
        {
            auto only = pieceOnly (*t, p);
            if (only.notes.empty()) continue;
            for (auto& n : only.notes) { n.pitch = juce::jlimit (0, 127, settings.outputNoteFor (p, false) + n.tune); n.tune = 0; }
            parts.emplace_back (DrumMap::all()[(size_t) p].label, std::move (only));
        }
    }
    if (parts.empty()) return false;
    return MidiExport::writeKit (v, parts, getExportBpm(), file);
}

juce::File RhythmAIProcessor::exportAll (const juce::File& folder, SaveMode mode) const
{
    auto* v = getSelected();
    if (v == nullptr) return {};
    auto dir = folder.getChildFile (juce::File::createLegalFileName (v->name));
    dir.createDirectory();
    if (mode != SaveMode::separate && ! exportMultitrack (*v, dir.getChildFile (MidiExport::fileNameFor (*v, "multipista"))))
        return {};
    if (mode == SaveMode::multitrack) return dir;
    for (auto& t : v->tracks)
    {
        if (t.type == Instrument::Drums)
        {
            // Kit (sin el riser) en un .mid; además, un .mid por pieza en su nota, para su propio canal de FL.
            const auto kit = kitOnly (t);
            juce::File combined;
            if (! kit.notes.empty()) writePercussion (*v, kit, dir, combined);
            for (int p = 0; p < DrumMap::kNumPieces; ++p)
            {
                const auto only = pieceOnly (t, p);
                if (only.notes.empty()) continue;
                const bool riser = DrumMap::all()[(size_t) p].note == DrumMap::kRiserNote;
                if (! riser && ! combined.getFileNameWithoutExtension().endsWith ("percusion")) continue;   // ya está como único elemento
                juce::String s2, l2;
                auto one = settings.percussionForExport (only, s2, l2);
                MidiExport::write (*v, one, getExportBpm(), dir.getChildFile (MidiExport::fileNameFor (*v, s2)));
            }
            continue;
        }
        MidiExport::write (*v, t, getExportBpm(), dir.getChildFile (MidiExport::fileNameFor (*v, t)));
    }
    return dir;
}

// ----------------------------------------------------------------------------- Tu melodía

bool RhythmAIProcessor::loadMelodyFile (const juce::File& file)
{
    Melody::Source src;
    juce::String error;
    if (! Melody::loadMidiFile (file, src, error))
    {
        statusText = "No se pudo cargar " + file.getFileName() + ": " + error;
        sendChangeMessage();
        return false;
    }
    melody = std::move (src);
    createMelodyVariations();
    return true;
}

bool RhythmAIProcessor::loadMelodyFromFlp (const juce::File& file, int pattern, int channel)
{
    Flp::Project project;
    juce::String error;
    auto fail = [&] (const juce::String& why)
    {
        statusText = "No se pudo leer " + file.getFileName() + ": " + why;
        sendChangeMessage();
        return false;
    };
    if (! Flp::read (file, project, error)) return fail (error);
    const auto parts = project.parts();
    const Flp::Project::Part* chosen = nullptr;
    for (auto& p : parts)
        if ((pattern < 0 || p.pattern == pattern) && (channel < 0 || p.channel == channel)) { chosen = &p; break; }
    if (chosen == nullptr) return fail (U ("ese pattern no tiene notas en ese canal"));

    auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("rhythm-ai-flp.mid");
    {
        temp.deleteFile();
        juce::FileOutputStream out (temp);
        if (! out.openedOk() || ! project.toMidi (chosen->pattern, chosen->channel).writeTo (out)) return fail (U ("no se pudo preparar el MIDI"));
    }
    Melody::Source src;
    if (! Melody::loadMidiFile (temp, src, error)) return fail (error);
    src.name = file.getFileNameWithoutExtension() + U (" · ") + chosen->label.upToLastOccurrenceOf (" (", false, false);
    if (project.bpm > 0.0)
    {
        settings.bpm = juce::jlimit (50.0, 300.0, project.bpm);
        src.bpm = project.bpm;
        ++settingsVersion;
    }
    melody = std::move (src);
    createMelodyVariations();
    return true;
}

juce::String RhythmAIProcessor::melodySummary() const
{
    if (melody.empty()) return U ("Aún no hay melodía. Arrastra un .mid aquí o grábala desde FL.");
    const auto a = melodyOptions.useDetectedKey ? Melody::analyse (melody) : Melody::analyse (melody, settings.key);
    juce::String s = melody.name + U (": ") + juce::String (melody.bars) + U (" compases, ") + juce::String ((int) melody.notes.size()) + U (" notas");
    if (melody.bpm > 0.0) s << U (", ") << juce::String (melody.bpm, 0) << " BPM";
    return s + "\n" + a.summary();
}

void RhythmAIProcessor::createMelodyVariations()
{
    if (melody.empty())
    {
        statusText = U ("Primero carga o graba tu melodía.");
        sendChangeMessage();
        return;
    }
    const auto a = melodyOptions.useDetectedKey ? Melody::analyse (melody) : Melody::analyse (melody, settings.key);
    auto vs = Melody::variations (melody, a, melodyOptions, rng);
    if (vs.empty())
    {
        statusText = U ("No se pudieron crear variaciones de la melodía.");
        sendChangeMessage();
        return;
    }
    enableTracksIn (vs);
    pushUndo (U ("Tu melodía"));
    variations = std::move (vs);
    selected = 0;
    statusText = U ("Variaciones de ") + melody.name + U (" (") + a.key.toString() + U (", ") + Theory::toText (a.chords)
               + U ("). Escúchalas y arrastra cada pista a su canal.");
    publishSelected();
    sendChangeMessage();
}

bool RhythmAIProcessor::isAudioFile (const juce::String& path)
{
    for (auto* ext : { ".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3", ".m4a", ".aac", ".wma", ".mp4" })
        if (path.endsWithIgnoreCase (ext)) return true;
    return false;
}

juce::File RhythmAIProcessor::audioToMidiFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Rhythm AI").getChildFile ("Audio a MIDI");
}

void RhythmAIProcessor::convertAudio (const juce::File& file, const AudioImport& options)
{
    if (isConvertingAudio()) return;
    auto job = std::make_shared<AudioJob>();
    audioJob = job;
    const bool drums = options.drums();
    statusText = (drums ? U ("Pasando la batería de ") : U ("Pasando a MIDI ")) + file.getFileName() + U ("...");
    sendChangeMessage();
    const double preferred = settings.bpm;
    auto alive = aliveFlag;
    const AudioReference reference = options.align == 1 ? audioReference : AudioReference();
    std::thread ([this, alive, job, file, options, preferred, reference]
    {
        const bool isDrums = options.drums();
        AudioToMidi::Conversion c;
        AudioReference ref = reference;
        juce::String error;
        bool ok = true;
        const bool fromFile = options.align == 2 && options.referenceFile.existsAsFile() && options.referenceFile != file;
        const double share = fromFile ? 0.3 : 0.0;   // parte de la barra para leer la referencia
        if (fromFile)
        {
            AudioToMidi::Conversion r;
            ok = AudioToMidi::convert (options.referenceFile, true, preferred, r, error, [job] (double p)
            {
                job->progress = p * 0.3;
                return ! job->cancel.load();
            });
            if (ok) { ref.print = std::move (r.print); ref.grid = r.grid; ref.name = options.referenceFile.getFileName(); }
            else error = options.referenceFile.getFileName() + ": " + error;
        }
        if (ok)
            ok = AudioToMidi::convert (file, isDrums, ref.grid.bpm > 0.0 ? ref.grid.bpm : preferred, c, error, [job, share] (double p)
            {
                job->progress = share + p * (1.0 - share);
                return ! job->cancel.load();
            });
        // Alinear con la referencia: su tempo y su tiempo 1, aunque los audios no duren lo mismo.
        juce::String alignNote;
        if (ok && options.align != 0)
        {
            if (ref.print.empty() || ref.grid.bpm <= 0.0)
                alignNote = U (" No había audio con el que alinear: busqué el tiempo 1 yo solo.");
            else
            {
                double quality = 0.0;
                const double offset = AudioToMidi::alignOffset (ref.print, c.print, quality);
                if (quality < 1.2)
                    alignNote = U (" No se parece lo bastante a ") + ref.name + U (": busqué el tiempo 1 yo solo (usa Mover si cae corrido).");
                else
                {
                    AudioToMidi::alignTo (c, ref.grid, offset);
                    const int secs = juce::roundToInt (std::abs (offset));
                    alignNote = U (" Alineado con ") + ref.name + U (": empieza en el ") + juce::String (secs / 60) + ":"
                              + juce::String (secs % 60).paddedLeft ('0', 2) + U (" de ese audio")
                              + (quality < 1.5 ? U (" (parecido justo: comprueba que cuadra).") : U ("."));
                }
            }
        }
        juce::MessageManager::callAsync ([this, alive, job, ok, error, options, alignNote, fromFile,
                                          ref = std::move (ref), c = std::move (c), name = file.getFileName()] () mutable
        {
            job->running = false;
            if (! alive->load()) return;
            if (! ok)
            {
                statusText = U ("No se pudo pasar ") + name + U (" a MIDI: ") + error
                           + (error.contains ("onnxruntime") ? U (". Vuelve a instalar Rhythm AI con su instalador.") : juce::String());
                sendChangeMessage();
                return;
            }
            // La referencia para los siguientes: el archivo elegido o, si no, la batería que se acaba de pasar.
            if (fromFile) audioReference = std::move (ref);
            else if (options.drums()) audioReference = { c.print, c.grid, c.name };
            applyAudioConversion (std::move (c), options, false, alignNote);
        });
    }).detach();
}

void RhythmAIProcessor::nudgeAudio (double beats)
{
    if (! canNudgeAudio()) return;
    auto c = *lastConversion;
    c.nudgeBeats += beats;
    applyAudioConversion (std::move (c), lastImport, true, {});
}

void RhythmAIProcessor::applyAudioConversion (AudioToMidi::Conversion c, const AudioImport& options, bool fromNudge, const juce::String& alignNote)
{
    const auto beats = AudioToMidi::toBeats (c);
    if (beats.empty())
    {
        statusText = U ("No se encontraron notas en ") + c.name + U (".");
        sendChangeMessage();
        return;
    }
    juce::String presetNote;
    if (! fromNudge)
    {
        if (options.saveFirst)
        {
            juce::File written;
            juce::String error;
            const auto presetName = U ("Antes de ") + c.name.upToLastOccurrenceOf (".", false, false)
                                  + juce::Time::getCurrentTime().formatted (" %H-%M");
            presetNote = savePreset (presetName, written, error)
                ? U (" Lo de antes está en el preset \"") + written.getFileNameWithoutExtension() + "\"."
                : U (" No se pudo guardar el preset: ") + error + ".";
        }
        if (options.fresh)
        {
            resetAll();
            for (auto& ic : settings.instruments) ic.enabled = false;
            for (auto& pc : settings.pieces) pc.enabled = false;
        }
    }
    lastConversion = std::make_unique<AudioToMidi::Conversion> (c);
    lastImport = options;
    if (! options.drums()) melodyOptions.as = options.as;

    const double bpm = c.grid.bpm;
    settings.bpm = juce::jlimit (50.0, 300.0, bpm);
    ++settingsVersion;
    const juce::String note = alignNote + presetNote
        + (std::abs (c.nudgeBeats) > 1.0e-6 ? U (" Movido ") + (c.nudgeBeats > 0 ? "+" : "") + juce::String (juce::roundToInt (c.nudgeBeats * 4.0)) + U ("/16.") : juce::String());

    // Los .mid completos, para arrastrarlos a FL.
    const auto folder = audioToMidiFolder().getChildFile (juce::File::createLegalFileName (c.name));
    folder.createDirectory();
    int totalBars = 1;
    for (auto& n : beats) totalBars = juce::jmax (totalBars, (int) (n.start / 4.0) + 1);
    if (c.drums)
    {
        const std::pair<AudioToMidi::Piece, const char*> pieces[] = { { AudioToMidi::Piece::Kick, "Kick" }, { AudioToMidi::Piece::Snare, "Snare" },
                                                                       { AudioToMidi::Piece::Hat, "Hat" } };
        for (auto& pc : pieces)
        {
            std::vector<AudioToMidi::BeatNote> only;
            for (auto& n : beats) if (n.pitch == AudioToMidi::gmNoteFor (pc.first)) only.push_back (n);
            if (! only.empty())
                AudioToMidi::writeMidi (only, bpm, folder.getChildFile (c.name + " - " + pc.second + " C5.mid"), pc.second, kSampleRootNote);
        }
        AudioToMidi::writeMidi (beats, bpm, folder.getChildFile (c.name + U (" - batería GM.mid")), U ("Batería"));
    }
    else
        AudioToMidi::writeMidi (beats, bpm, folder.getChildFile (c.name + U (" - melodía.mid")), U ("Melodía"));

    // Dentro del plugin caben 32 compases: los que más notas tienen.
    const int startBar = AudioToMidi::busiestWindow (beats, Melody::kMaxBars);
    const double from = startBar * 4.0, to = from + Melody::kMaxBars * 4.0;
    juce::String where = totalBars > Melody::kMaxBars
        ? U (" Dentro del plugin: compases ") + juce::String (startBar + 1) + "-" + juce::String (juce::jmin (totalBars, startBar + Melody::kMaxBars))
          + U (" de ") + juce::String (totalBars) + "."
        : juce::String();
    const juce::String saved = U (" Los .mid completos están en Documentos > Rhythm AI > Audio a MIDI > ") + folder.getFileName() + ".";

    if (! c.drums)
    {
        std::vector<Melody::RecordedNote> notes;
        for (auto& n : beats)
            if (n.start >= from && n.start < to) notes.push_back ({ n.start - from, juce::jmin (n.end, to) - from, n.pitch, n.velocity });
        auto src = Melody::fromRecording (notes, bpm);
        src.name = c.name;
        if (src.empty())
        {
            statusText = U ("No se encontraron notas en ") + c.name + U (".");
            sendChangeMessage();
            return;
        }
        std::vector<AudioToMidi::BeatNote> window;
        for (auto& n : notes) window.push_back ({ n.start, n.end, n.pitch, n.velocity });
        const auto detected = detectAudioSettings (window, options, src.bars, bpm);
        melody = std::move (src);
        createMelodyVariations();
        statusText = U ("Audio pasado a MIDI: ") + juce::String ((int) c.notes.size()) + U (" notas a ") + juce::String (bpm, 1) + " BPM." + where + note
                   + detected + saved;
        sendChangeMessage();
        return;
    }

    // Batería: la parte con más golpes y los bucles que más se repiten.
    auto toTrack = [] (const std::vector<AudioToMidi::BeatNote>& notes, double startBeat, int bars)
    {
        Track t;
        t.type = Instrument::Drums;
        for (auto& n : notes)
        {
            const int step = (int) std::round ((n.start - startBeat) * kStepsPerBeat);
            if (step < 0 || step >= bars * kStepsPerBar) continue;
            t.notes.push_back ({ step, kSixteenth, n.pitch, n.velocity });
        }
        return t;
    };
    std::vector<Variation> vs;
    {
        Variation v;
        v.bars = juce::jlimit (1, Melody::kMaxBars, totalBars - startBar);
        v.name = U ("Batería de ") + c.name;
        v.description = U ("Pasada desde audio a ") + juce::String (bpm, 1) + " BPM" + (where.isNotEmpty() ? where : juce::String());
        v.tracks.push_back (toTrack (beats, from, v.bars));
        vs.push_back (std::move (v));
    }
    // Bucles de 1, 2 y 4 compases: el patrón (golpes en semicorcheas) que más veces aparece.
    for (int len : { 1, 2, 4 })
    {
        std::map<juce::String, std::pair<int, int>> count;   // patrón → (veces, primer compás)
        for (int bar = 0; bar + len <= totalBars; bar += len)
        {
            juce::String key;
            for (auto& n : beats)
                if (n.start >= bar * 4.0 && n.start < (bar + len) * 4.0)
                    key << juce::String ((int) std::round ((n.start - bar * 4.0) * 12.0)) << ":" << n.pitch << ",";
            if (key.isEmpty()) continue;
            auto& e = count[key];
            if (e.first++ == 0) e.second = bar;
        }
        int best = -1, times = 0;
        for (auto& kv : count) if (kv.second.first > times) { times = kv.second.first; best = kv.second.second; }
        if (best < 0 || times < 2) continue;
        Variation v;
        v.bars = len;
        v.name = U ("Bucle de ") + juce::String (len) + (len == 1 ? U (" compás") : U (" compases"));
        v.description = U ("Se repite ") + juce::String (times) + U (" veces (desde el compás ") + juce::String (best + 1) + ")";
        v.tracks.push_back (toTrack (beats, best * 4.0, len));
        bool duplicate = false;
        for (auto& other : vs)
            if (other.bars == v.bars && other.tracks.front().notes.size() == v.tracks.front().notes.size()) duplicate = true;
        if (! duplicate) vs.push_back (std::move (v));
    }
    juce::String detected;
    {
        std::vector<AudioToMidi::BeatNote> window;
        for (auto& n : beats)
            if (n.start >= from && n.start < to) window.push_back ({ n.start - from, n.end - from, n.pitch, n.velocity });
        detected = detectAudioSettings (window, options, vs.front().bars, bpm);
    }
    enableTracksIn (vs);
    pushUndo (U ("Desde audio"));
    variations = std::move (vs);
    selected = 0;
    publishSelected();
    int counts[3] = {};
    for (auto& h : c.hits) ++counts[(int) h.piece];
    statusText = U ("Batería pasada a MIDI a ") + juce::String (bpm, 1) + U (" BPM: ") + juce::String (counts[0]) + U (" kicks, ")
               + juce::String (counts[1]) + U (" snares/claps y ") + juce::String (counts[2]) + U (" hats.") + where + note + detected + saved;
    sendChangeMessage();
}

// Ajustes sacados del MIDI que llega del audio: tempo (ya puesto), tonalidad, acordes, compases y, en la pista
// elegida, octava, densidad, una voz, tresillos, posición y figura. Si se empieza de cero, también el género por BPM.
// Devuelve lo detectado para la barra de estado.
juce::String RhythmAIProcessor::detectAudioSettings (const std::vector<AudioToMidi::BeatNote>& notes, const AudioImport& options,
                                                     int bars, double bpm)
{
    if (notes.empty()) return {};
    juce::StringArray found;
    bars = juce::jmax (1, bars);
    {
        int b = 1;
        for (int choice : { 1, 2, 4, 8, 16, 32 }) if (choice <= bars) b = choice;
        settings.bars = b;
        found.add (juce::String (b) + (b == 1 ? U (" compás") : U (" compases")));
    }
    if (options.fresh)
    {
        juce::String best;
        double bestDiff = 10.0;
        for (auto& style : availableStyles())
        {
            const double d = std::abs (genreFor (style).bpm - bpm);
            if (d <= bestDiff) { bestDiff = d; best = style; }
        }
        if (best.isNotEmpty()) { settings.style = best; found.add (U ("género ") + best + U (" (por el tempo)")); }
    }

    if (options.drums())
    {
        const std::pair<int, const char*> kinds[] = { { 36, "kick" }, { 38, "snare" }, { 42, "hat" } };
        for (auto& k : kinds)
        {
            const int piece = DrumMap::indexForNote (k.first);
            if (piece < 0) continue;
            int count = 0;
            for (auto& n : notes) if (n.pitch == k.first) ++count;
            if (count == 0) continue;
            auto& pc = settings.pieces[(size_t) piece];
            pc.enabled = true;
            pc.density = juce::jlimit (0.1f, 1.0f, (float) count / (float) (bars * 16));
            found.add (juce::String (k.second) + U (" densidad ") + juce::String (juce::roundToInt (pc.density * 100.0f)) + " %");
        }
        ++settingsVersion;
        return U (" Detectado: ") + found.joinIntoString (", ") + ".";
    }

    // Tonalidad y acordes: los mismos que analiza Tu melodía (se pasan a Ajustes para que las demás pistas armonicen).
    {
        std::vector<Melody::RecordedNote> rec;
        for (auto& n : notes) rec.push_back ({ n.start, n.end, n.pitch, n.velocity });
        const auto src = Melody::fromRecording (rec, bpm);
        if (! src.empty())
        {
            const auto a = Melody::analyse (src);
            settings.key = a.key;
            Theory::Progression first4 (a.chords.begin(), a.chords.begin() + (long) juce::jmin ((size_t) 4, a.chords.size()));
            settings.chordsText = Theory::toText (first4);
            found.add (a.key.toString());
            if (settings.chordsText.isNotEmpty()) found.add (U ("acordes ") + settings.chordsText);
        }
    }
    auto& ic = settings.instruments[(size_t) options.as];
    ic.enabled = true;
    // Octava: la nota mediana frente al centro del rango del instrumento.
    {
        std::vector<int> pitches;
        for (auto& n : notes) pitches.push_back (n.pitch);
        std::nth_element (pitches.begin(), pitches.begin() + (long) pitches.size() / 2, pitches.end());
        const auto& info = infoFor (options.as);
        const int median = pitches[pitches.size() / 2];
        ic.octave = juce::jlimit (-2, 2, (int) std::round ((median - (info.low + info.high) / 2.0) / 12.0));
        found.add (U ("octava ") + (ic.octave > 0 ? "+" : "") + juce::String (ic.octave));
    }
    // Inicios distintos (acordes cuentan una vez), polifonía y huecos entre notas.
    std::vector<double> starts;
    for (auto& n : notes) starts.push_back (n.start);
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end(), [] (double x, double y) { return std::abs (x - y) < 1.0e-6; }), starts.end());
    ic.density = juce::jlimit (0.1f, 1.0f, (float) starts.size() / (float) (bars * 16));
    found.add (U ("densidad ") + juce::String (juce::roundToInt (ic.density * 100.0f)) + " %");
    bool overlaps = false;
    for (size_t i = 0; i < notes.size() && ! overlaps; ++i)
        for (size_t j = i + 1; j < notes.size(); ++j)
        {
            if (notes[j].start >= notes[i].end - 1.0e-6) break;
            if (notes[j].pitch != notes[i].pitch) { overlaps = true; break; }
        }
    setMono (options.as, ! overlaps);
    found.add (overlaps ? U ("varias voces") : U ("una voz"));
    int triplets = 0, onBeat = 0, offEighth = 0;
    for (double st : starts)
    {
        const double sixteenths = st * 4.0, thirds = st * 3.0, sixths = st * 6.0;
        const bool straight = std::abs (sixteenths - std::round (sixteenths)) < 1.0e-3;
        if (! straight && (std::abs (thirds - std::round (thirds)) < 1.0e-3 || std::abs (sixths - std::round (sixths)) < 1.0e-3)) ++triplets;
        if (std::abs (st - std::round (st)) < 1.0e-3) ++onBeat;
        else if (std::abs (st - std::round (st) - 0.5) < 1.0e-3 || std::abs (st - std::round (st) + 0.5) < 1.0e-3) ++offEighth;
    }
    const double total = (double) starts.size();
    ic.rhythm[RTriplet] = triplets > total * 0.25 ? 7 : (triplets == 0 ? 1 : 0);
    if (triplets > total * 0.25) found.add (U ("tresillos"));
    ic.rhythm[RPosition] = (offEighth > total * 0.4 && onBeat < total * 0.15) ? 2 : 0;
    if (ic.rhythm[RPosition] == 2) found.add (U ("a contratiempo"));
    // Figura: el hueco más común entre inicios (redonda 4 negras ... fusa 1/8 de negra).
    if (starts.size() >= 4)
    {
        std::vector<double> gaps;
        for (size_t i = 1; i < starts.size(); ++i) gaps.push_back (starts[i] - starts[i - 1]);
        std::nth_element (gaps.begin(), gaps.begin() + (long) gaps.size() / 2, gaps.end());
        const double g = gaps[gaps.size() / 2];
        const double figures[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
        const char* names[] = { "redondas", "blancas", "negras", "corcheas", "semicorcheas", "fusas" };
        int best = 0;
        for (int i = 1; i < 6; ++i)
            if (std::abs (std::log2 (g / figures[i])) < std::abs (std::log2 (g / figures[best]))) best = i;
        ic.rhythm[RFigure] = best + 1;
        found.add (U ("figura ") + names[best]);
    }
    ++settingsVersion;
    return U (" Detectado: ") + found.joinIntoString (", ") + U (" (puedes cambiarlo en el panel de la pista).");
}

void RhythmAIProcessor::startRecording()
{
    recFifo.reset();
    recNotes.clear();
    recOpen.clear();
    recLastBeat = 0.0;
    recFreeBeat = 0.0;
    recWasPlaying = false;
    recHostStopped = false;
    recordAs = (int) melodyOptions.as;
    recordArmed = true;
    statusText = U ("Grabando: toca tu melodía (Rhythm AI tiene que recibir el MIDI). Se para al parar FL o al pulsar Parar.");
    sendChangeMessage();
}

void RhythmAIProcessor::stopRecording()
{
    if (! recordArmed.load()) return;
    finishRecording();
}

void RhythmAIProcessor::timerCallback()
{
    drainRecording();
    // Samples sustituidos: se liberan aquí cuando ya no los usa ninguna voz.
    retiredSamples.erase (std::remove_if (retiredSamples.begin(), retiredSamples.end(),
                                          [] (const std::shared_ptr<const SampleSlot>& p) { return p.use_count() <= 1; }),
                          retiredSamples.end());
    retiredSets.erase (std::remove_if (retiredSets.begin(), retiredSets.end(),
                                       [] (const std::shared_ptr<const SampleSet>& p) { return p.use_count() <= 1; }),
                       retiredSets.end());
    if (recordArmed.load() && recHostStopped.load()) finishRecording();
    if (pendingSince != 0 && juce::Time::getMillisecondCounter() - pendingSince >= 150) regenerateTracksNow();
    if (enabledMask() != publishedMask) publishSelected();   // se encendió o apagó una pista: suena al momento como está
    if (++dirtyTicks >= 5) { dirtyTicks = 0; checkUnsavedChanges(); }
}

juce::int64 RhythmAIProcessor::stateHash()
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    return juce::DefaultHashFunctions::generateHash (juce::String::fromUTF8 ((const char*) mb.getData(), (int) mb.getSize()), std::numeric_limits<int>::max())
           ^ (juce::int64) mb.getSize() << 32;
}

void RhythmAIProcessor::checkUnsavedChanges()
{
    // Cada medio segundo: si el estado que guardaría FL cambió (generar, elegir variación, editar...),
    // se le avisa para que el proyecto quede "con cambios sin guardar" y pregunte al cerrar (VST3 setDirty).
    const auto h = stateHash();
    if (knownStateHash == 0) { knownStateHash = h; return; }
    if (h != knownStateHash)
    {
        knownStateHash = h;
        updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
    }
}

void RhythmAIProcessor::trackSettingsChanged (Instrument type, int piece, bool switchOnly)
{
    if (! liveTrackChanges() || variations.empty()) return;
    pendingSwitchOnly = pendingSwitchOnly && switchOnly;
    if (type == Instrument::Drums && juce::isPositiveAndBelow (piece, DrumMap::kNumPieces)) pendingPieces[(size_t) piece] = true;
    else pendingTracks[(size_t) type] = true;
    pendingSince = juce::jmax ((juce::uint32) 1, juce::Time::getMillisecondCounter());
}

int RhythmAIProcessor::regenerateTracksNow()
{
    pendingSince = 0;
    auto tracks = pendingTracks;
    auto pieces = pendingPieces;
    pendingTracks = {};
    pendingPieces = {};
    const bool switchOnly = pendingSwitchOnly;
    pendingSwitchOnly = true;
    if (variations.empty()) return 0;
    // Deshacer vuelve a la pista de antes. Encender o apagar una pista no para la escucha: el resto sigue
    // sonando igual y lo que suena de la pista apagada se corta al momento. Cambiar sus ajustes sí la para.
    if (switchOnly && juce::isPositiveAndBelow (selected, (int) variations.size()))
    {
        pushUndo (U ("Cambiar pistas"));
    }
    else
        beginEdit();
    int changed = 0, skipped = 0;
    juce::StringArray names;
    for (auto& v : variations)
    {
        const int wantBars = v.part == Arrange::Song ? Arrange::songBars (settings.bars) : settings.bars;
        if (v.seed == 0 || v.bars != wantBars)
        {
            // No es del motor de reglas (IA, Claude, Tu melodía) o cambió el largo: la densidad se aplica igual,
            // al momento y sin tocar las notas (como los antiguos botones de densidad de la barra).
            auto shiftFor = [] (float d) { return juce::jlimit (-2, 2, juce::roundToInt ((d - 0.5f) / 0.225f)); };
            for (int t = 1; t < kNumInstruments; ++t)
                if (tracks[(size_t) t]) v.liveDensity[(size_t) t] = shiftFor (settings.instruments[(size_t) t].density);
            for (int p = 0; p < DrumMap::kNumPieces; ++p)
                if (pieces[(size_t) p]) v.livePieceDensity[(size_t) p] = shiftFor (settings.pieces[(size_t) p].density);
            ++skipped;
            continue;
        }
        bool any = false;
        for (int t = 0; t < kNumInstruments; ++t)
        {
            const auto type = static_cast<Instrument> (t);
            if (! tracks[(size_t) t]) continue;
            // Una pista fijada no cambia (como al regenerar).
            if (type != Instrument::Drums && settings.instruments[(size_t) t].locked && RuleGenerator::isEnabled (settings, type)) continue;
            // La densidad la lleva ya la pista rehecha: fuera el ajuste "en vivo" antiguo (botones de la barra).
            if (RuleGenerator::regenerateTrack (v, settings, type)) { any = true; if (t > 0) v.liveDensity[(size_t) t] = 0; }
        }
        if (! tracks[(size_t) Instrument::Drums])
            for (int p = 0; p < DrumMap::kNumPieces; ++p)
                if (pieces[(size_t) p] && ! (settings.pieces[(size_t) p].locked && settings.pieces[(size_t) p].enabled))
                    if (RuleGenerator::regenerateTrack (v, settings, Instrument::Drums, p)) { any = true; v.livePieceDensity[(size_t) p] = 0; }
        changed += any ? 1 : 0;
    }
    if (changed == 0 && ! undoStack.empty()) undoStack.pop_back();
    for (int t = 0; t < kNumInstruments; ++t) if (tracks[(size_t) t]) names.add (infoFor (static_cast<Instrument> (t)).label);
    for (int p = 0; p < DrumMap::kNumPieces; ++p) if (pieces[(size_t) p]) names.add (DrumMap::all()[(size_t) p].label);
    if (changed > 0)
        statusText = names.joinIntoString (", ") + U (": rehecho al momento en ") + juce::String (changed)
                   + (changed == 1 ? U (" variación") : U (" variaciones")) + U (" (lo demás no cambia; Deshacer lo devuelve).");
    if (skipped > 0)
        statusText = (changed > 0 ? statusText + " " : juce::String())
                   + juce::String (skipped) + U (" variaciones no son del motor de reglas o cambió el número de compases: la densidad ya se aplica; lo demás, con Generar.");
    publishSelected();
    sendChangeMessage();
    return changed;
}

void RhythmAIProcessor::drainRecording()
{
    // Recoge lo que dejó el hilo de audio.
    const int ready = recFifo.getNumReady();
    if (ready > 0)
    {
        const auto scope = recFifo.read (ready);
        auto take = [this] (int start, int size)
        {
            for (int i = start; i < start + size; ++i)
            {
                const auto& e = recBuffer[(size_t) i];
                recLastBeat = juce::jmax (recLastBeat, e.beat);
                auto it = recOpen.find (e.pitch);
                if (it != recOpen.end())
                {
                    recNotes.push_back ({ it->second.first, juce::jmax (e.beat, it->second.first + 0.05), e.pitch, it->second.second });
                    recOpen.erase (it);
                }
                if (e.on) recOpen[e.pitch] = { e.beat, e.velocity };
            }
        };
        take (scope.startIndex1, scope.blockSize1);
        take (scope.startIndex2, scope.blockSize2);
    }
}

void RhythmAIProcessor::finishRecording()
{
    recordArmed = false;
    drainRecording();    // lo último que quedara
    for (auto& o : recOpen) recNotes.push_back ({ o.second.first, juce::jmax (recLastBeat, o.second.first + 0.25), o.first, o.second.second });
    recOpen.clear();
    if (recNotes.empty())
    {
        statusText = U ("No llegó ninguna nota. En FL, envía el MIDI a Rhythm AI (o toca con el canal de Rhythm AI seleccionado).");
        sendChangeMessage();
        return;
    }
    auto src = Melody::fromRecording (recNotes, getExportBpm());
    src.name = U ("Grabación");
    melody = std::move (src);
    createMelodyVariations();
}

// ----------------------------------------------------------------------------- Tus samples

void RhythmAIProcessor::publishSamples()
{
    auto copy = std::make_shared<const SampleSet> (samples);
    std::shared_ptr<const SampleSet> old;
    {
        const juce::SpinLock::ScopedLockType sl (activeLock);
        old = std::move (activeSamples);
        activeSamples = std::move (copy);
    }
    if (old != nullptr)
    {
        // Solo los que dejan de usarse, una vez cada uno.
        for (auto& p : *old)
            if (p != nullptr && std::find (samples.begin(), samples.end(), p) == samples.end()
                && std::find (retiredSamples.begin(), retiredSamples.end(), p) == retiredSamples.end())
                retiredSamples.push_back (p);
        retiredSets.push_back (std::move (old));
    }
}

bool RhythmAIProcessor::loadSample (int slot, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) return false;
    juce::String error;
    auto s = Samples::load (file, error);
    if (s == nullptr)
    {
        statusText = U ("No se pudo cargar el sample: ") + error;
        sendChangeMessage();
        return false;
    }
    samples[(size_t) slot] = std::move (s);
    publishSamples();
    if (soundSource[(size_t) slot].load() != SoundFl) soundSource[(size_t) slot] = SoundSample;
    const auto who = slot < kNumInstruments ? infoFor (static_cast<Instrument> (slot)).label
                                            : DrumMap::all()[(size_t) (slot - kNumInstruments)].label;
    statusText = who + U (": se escucha con ") + file.getFileName()
               + (slot < kNumInstruments ? U (" (nota raíz ") + juce::MidiMessage::getMidiNoteName (getSampleRoot (slot), true, true, 5) + U (", cámbiala con clic en el nombre)") : juce::String());
    sendChangeMessage();
    return true;
}

void RhythmAIProcessor::clearSample (int slot)
{
    if (! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) return;
    samples[(size_t) slot] = nullptr;
    publishSamples();
    if (soundSource[(size_t) slot].load() == SoundSample) soundSource[(size_t) slot] = SoundInternal;
    sendChangeMessage();
}

bool RhythmAIProcessor::loadVst (int slot, const juce::File& file)
{
    juce::String error;
    if (! hosted.loadFile (slot, file, error))
    {
        statusText = U ("No se pudo cargar el VST3: ") + error;
        sendChangeMessage();
        return false;
    }
    soundSource[(size_t) slot] = SoundVst;
    auto recent = recentVsts();
    recent.removeString (file.getFullPathName());
    recent.insert (0, file.getFullPathName());
    recent.removeRange (8, recent.size());
    userSettings->setValue ("vst3Recientes", recent.joinIntoString ("\n"));
    userSettings->saveIfNeeded();
    statusText = slotLabel (slot) + U (" suena con ") + hosted.nameIn (slot) + U (". Elige el preset en su ventana.");
    sendChangeMessage();
    return true;
}

void RhythmAIProcessor::unloadVst (int slot)
{
    hosted.unload (slot);
    if (getSoundSource (slot) == SoundVst) soundSource[(size_t) slot] = samples[(size_t) slot] != nullptr ? (int) SoundSample : (int) SoundInternal;
    sendChangeMessage();
}

juce::StringArray RhythmAIProcessor::recentVsts() const
{
    juce::StringArray list;
    list.addLines (userSettings->getValue ("vst3Recientes"));
    list.removeEmptyStrings();
    return list;
}

int RhythmAIProcessor::flSlot() const
{
    for (int i = 0; i < Samples::kNumSlots; ++i)
        if (soundSource[(size_t) i].load() == SoundFl) return i;
    return -1;
}

juce::String RhythmAIProcessor::slotLabel (int slot) const
{
    if (slot == Samples::slotForInstrument (Instrument::Drums)) return U ("Percusión (kit)");
    return slot < kNumInstruments ? infoFor (static_cast<Instrument> (slot)).label
                                  : DrumMap::all()[(size_t) juce::jlimit (0, DrumMap::kNumPieces - 1, slot - kNumInstruments)].label;
}

juce::String RhythmAIProcessor::soundLabel (int slot) const
{
    switch (getSoundSource (slot))
    {
        case SoundSample: if (auto sm = sampleIn (slot)) return sm->name; return U ("Interno");
        case SoundFl:     return U ("Canal de FL");
        case SoundVst:    return hosted.has (slot) ? hosted.nameIn (slot) : U ("Interno");
        default:          return U ("Interno");
    }
}

void RhythmAIProcessor::setSoundSource (int slot, int source)
{
    if (! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) return;
    if (source == SoundFl)
    {
        // FL da un solo puerto MIDI de salida por plugin: la pista que tenía "Canal de FL" vuelve a su sonido.
        for (int i = 0; i < Samples::kNumSlots; ++i)
            if (i != slot && soundSource[(size_t) i].load() == SoundFl)
            {
                soundSource[(size_t) i] = samples[(size_t) i] != nullptr ? (int) SoundSample : (int) SoundInternal;
                statusText = slotLabel (i) + U (" vuelve a sonar dentro: solo una pista puede ir a un canal de FL a la vez.");
            }
        // El kit completo y sus piezas no pueden ir a la vez a FL y dentro de forma lógica: el kit manda.
    }
    if (source == SoundVst && ! hosted.has (slot)) return;
    soundSource[(size_t) slot] = juce::jlimit (0, (int) SoundVst, source);
    sendChangeMessage();
}

std::shared_ptr<const SampleSlot> RhythmAIProcessor::sampleIn (int slot) const
{
    return juce::isPositiveAndBelow (slot, Samples::kNumSlots) ? samples[(size_t) slot] : nullptr;
}

// ----------------------------------------------------------------------------- Claude (MCP)

juce::var RhythmAIProcessor::stateForMcp (bool withSelectedNotes) const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("ajustes", McpFormat::settingsToVar (settings));
    o->setProperty ("tempo_de_fl", hostBpm.load());
    juce::Array<juce::var> list;
    for (auto& v : variations) list.add (McpFormat::variationToVar (v, false));
    o->setProperty ("variaciones", list);
    o->setProperty ("seleccionada", selected);
    o->setProperty ("semilla", lastSeed);
    if (fixedSeed > 0) o->setProperty ("semilla_fija", fixedSeed);
    if (auto* v = getSelected(); v != nullptr && withSelectedNotes) o->setProperty ("variacion_seleccionada", McpFormat::variationToVar (*v, true));
    if (! melody.empty())
    {
        auto* m = new juce::DynamicObject();
        m->setProperty ("resumen", melodySummary());
        m->setProperty ("es", infoFor (melodyOptions.as).id);
        m->setProperty ("compases", melody.bars);
        o->setProperty ("melodia", juce::var (m));
    }
    o->setProperty ("grabando", recordArmed.load());
    o->setProperty ("estado", statusText);
    o->setProperty ("vocabulario", McpFormat::vocabulary());
    o->setProperty ("emociones_del_genero", Mood::namesFor (settings.style));
    if (settings.description.isNotEmpty()) o->setProperty ("descripcion_entendida", Description::summary (settings));
    if (claudeRequest.isObject()) o->setProperty ("peticion_pendiente", claudeRequest);
    return juce::var (o);
}

juce::var RhythmAIProcessor::handleMcpCommand (const juce::var& cmd)
{
    auto* reply = new juce::DynamicObject();
    juce::var replyVar (reply);
    const auto action = cmd["accion"].toString();
    juce::StringArray errors, done;
    bool ok = true;

    auto applySettings = [&]
    {
        if (! cmd.hasProperty ("ajustes")) return;
        auto changed = McpFormat::applySettings (settings, cmd["ajustes"], errors);
        if (! changed.isEmpty()) { done.add (U ("Ajustes: ") + changed.joinIntoString (", ")); ++settingsVersion; }
    };

    if (action == "estado")
    {
        reply->setProperty ("estado", stateForMcp ((bool) cmd.getProperty ("con_notas", true)));
    }
    else if (action == "ajustes")
    {
        applySettings();
        sendChangeMessage();
    }
    else if (action == "generar")
    {
        applySettings();
        const bool ai = (bool) cmd.getProperty ("usar_ia", false);
        if (! ai && (juce::int64) cmd.getProperty ("semilla", 0) > 0) nextSeed = (juce::int64) cmd["semilla"];
        generate (ai);
        if (! ai) reply->setProperty ("semilla", lastSeed);
        done.add (ai ? U ("Generando con la IA local (Ollama); las variaciones irán apareciendo.") : statusText);
    }
    else if (action == "variaciones")
    {
        if (! sourceClaude())
        {
            ok = false;
            errors.add (U ("Claude está apagado en el plugin (interruptor «Claude» de arriba): no se aceptan sus variaciones. Pídele a Pablo que lo encienda."));
        }
        else
        {
        applySettings();
        std::vector<Variation> parsed;
        if (auto* arr = cmd["variaciones"].getArray())
            for (int i = 0; i < arr->size(); ++i)
            {
                Variation v; juce::String err;
                if (McpFormat::parseVariation ((*arr)[i], settings, v, err)) parsed.push_back (std::move (v));
                if (err.isNotEmpty()) errors.add (U ("variación ") + juce::String (i + 1) + ": " + err);
            }
        if (parsed.empty()) { ok = false; errors.add (U ("no llegó ninguna variación válida")); }
        else
        {
            // Claude, la IA local y las reglas se complementan: lo que Claude no mandó (o mandó vacío) de las pistas
            // elegidas, y las piezas de percusión vacías, lo rellenan las reglas del género.
            if (sourceRules())
            {
                juce::Random fillRng (juce::Time::currentTimeMillis());
                for (auto& v : parsed)
                {
                    const auto resolved = Mood::resolve (Arrange::partSettings (settings, v.part), fillRng.nextInt64(), v.mood);
                    const auto& ps = resolved.settings;
                    const auto prog = Mood::progression (ps, resolved.mood, fillRng);
                    for (auto& info : allInstruments())
                    {
                        if (! RuleGenerator::isEnabled (ps, info.type)) continue;
                        auto* have = v.find (info.type);
                        if (have != nullptr && ! have->notes.empty())
                        {
                            if (info.type == Instrument::Drums) RuleGenerator::fillEmptyPieces (*have, ps);
                            continue;
                        }
                        auto t = RuleGenerator::generateTrack (info.type, ps, prog, v.find (Instrument::Drums), fillRng);
                        if (info.type == Instrument::Drums) RuleGenerator::fillEmptyPieces (t, ps);
                        if (t.notes.empty()) continue;
                        if (have != nullptr) *have = std::move (t); else v.tracks.push_back (std::move (t));
                    }
                }
            }
            const bool replace = (bool) cmd.getProperty ("reemplazar", true);
            enableTracksIn (parsed);
            pushUndo (U ("Variaciones de Claude"));
            if (replace) variations.clear();
            const int first = (int) variations.size();
            for (auto& v : parsed) variations.push_back (std::move (v));
            selected = first;
            statusText = juce::String ((int) parsed.size()) + U (" variaciones de Claude. Escúchalas y arrastra cada pista a su canal.");
            publishSelected();
            sendChangeMessage();
            done.add (statusText);
        }
        }
    }
    else if (action == "melodia")
    {
        applySettings();
        if (auto* m = cmd["opciones"].getDynamicObject())
        {
            const int idx = instrumentIndex (m->getProperty ("es").toString());
            if (idx > 0) melodyOptions.as = static_cast<Instrument> (idx);
            if (m->hasProperty ("build")) melodyOptions.buildBars = (int) m->getProperty ("build") == 16 ? 16 : 8;
            if (m->hasProperty ("tonalidad_detectada")) melodyOptions.useDetectedKey = (bool) m->getProperty ("tonalidad_detectada");
        }
        const auto path = cmd["archivo"].toString();
        if (path.isNotEmpty())
        {
            ok = path.endsWithIgnoreCase (".flp")
                     ? loadMelodyFromFlp (juce::File (path), (int) cmd.getProperty ("patron", -1), (int) cmd.getProperty ("canal", -1))
                     : loadMelodyFile (juce::File (path));
        }
        else if (auto* notes = cmd["notas"].getArray())
        {
            // Melodía dictada por Claude: [paso, duración, nota, velocity] en pasos_por_compas.
            const int ppb = (int) cmd.getProperty ("pasos_por_compas", 16);
            if (ppb <= 0 || kStepsPerBar % ppb != 0) { ok = false; errors.add (U ("pasos_por_compas debe dividir 96")); }
            else
            {
                const double perBeat = ppb / 4.0;
                std::vector<Melody::RecordedNote> rec;
                for (auto& n : *notes)
                {
                    if (! n.isArray() || n.size() < 3) continue;
                    const int pitch = n[2].isString() ? McpFormat::parseNoteName (n[2].toString()) : (int) n[2];
                    if (pitch < 0) continue;
                    const double start = (double) n[0] / perBeat;
                    rec.push_back ({ start, start + juce::jmax (1.0, (double) n[1]) / perBeat, pitch, n.size() >= 4 ? (int) n[3] : 100 });
                }
                if (rec.empty()) { ok = false; errors.add (U ("la melodía no tiene notas válidas")); }
                else
                {
                    auto src = Melody::fromRecording (rec, getExportBpm());
                    // fromRecording empieza en el compás de la primera nota; aquí el paso 0 es el compás 1.
                    if (! rec.empty())
                    {
                        double first = rec.front().start;
                        for (auto& r : rec) first = juce::jmin (first, r.start);
                        const int shift = (int) (std::floor (first / 4.0 + 1.0e-6)) * kStepsPerBar;
                        for (auto& n : src.notes) n.step += shift;
                        src.bars = juce::jlimit (1, Melody::kMaxBars, src.bars + shift / kStepsPerBar);
                    }
                    src.name = cmd.getProperty ("nombre", U ("Melodía de Claude")).toString();
                    melody = std::move (src);
                    createMelodyVariations();
                }
            }
        }
        else if (! melody.empty())
            createMelodyVariations();
        else { ok = false; errors.add (U ("no hay melodía: manda \"archivo\" o \"notas\"")); }
        if (ok) done.add (statusText);
        else if (path.isNotEmpty()) errors.add (statusText);
    }
    else if (action == "elegir")
    {
        const int i = (int) cmd.getProperty ("indice", 1) - 1;
        if (juce::isPositiveAndBelow (i, (int) variations.size())) { select (i); done.add (U ("Elegida la ") + juce::String (i + 1) + ": " + variations[(size_t) i].name); }
        else { ok = false; errors.add (U ("no hay variación ") + juce::String (i + 1)); }
        sendChangeMessage();
    }
    else if (action == "guardar")
    {
        auto folder = cmd["carpeta"].toString().isNotEmpty() ? juce::File (cmd["carpeta"].toString())
                                                             : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Rhythm AI");
        folder.createDirectory();
        const auto formato = cmd["formato"].toString();
        const auto mode = formato == "multipista" ? SaveMode::multitrack : formato == "ambas" ? SaveMode::both : SaveMode::separate;
        auto dir = exportAll (folder, mode);
        if (dir.isDirectory())
        {
            juce::StringArray names;
            for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.mid")) names.add (f.getFileName());
            reply->setProperty ("carpeta", dir.getFullPathName());
            reply->setProperty ("archivos", names);
            done.add (U ("Guardado en ") + dir.getFullPathName());
        }
        else { ok = false; errors.add (U ("no hay variación elegida o no se pudo escribir")); }
    }
    else
    {
        const auto extra = handleMcpTool (cmd, done, errors, ok);
        if (auto* e = extra.getDynamicObject())
            for (auto& prop : e->getProperties()) reply->setProperty (prop.name, prop.value);
    }

    if (! errors.isEmpty()) ok = false;   // F6: un valor no válido es un error (lo demás se aplica y sale en "hecho")
    reply->setProperty ("ok", ok);
    if (! done.isEmpty()) reply->setProperty ("hecho", done.joinIntoString ("\n"));
    if (! errors.isEmpty()) reply->setProperty ("avisos", errors.joinIntoString ("\n"));
    if (action != "estado" && action != "guardar" && action != "describir_opciones" && action != "presets" && action != "leer_flp")
    {
        auto* brief = new juce::DynamicObject();
        juce::Array<juce::var> names;
        for (size_t i = 0; i < variations.size(); ++i) names.add (juce::String ((int) i + 1) + ". " + variations[i].name);
        brief->setProperty ("variaciones", names);
        brief->setProperty ("seleccionada", selected + 1);
        brief->setProperty ("ajustes", McpFormat::settingsToVar (settings));
        reply->setProperty ("plugin", juce::var (brief));
    }
    return replyVar;
}

// ----------------------------------------------------------------------------- Audio

void RhythmAIProcessor::schedule (const Variation& v, double ppqStart, double ppqEnd, double samplesPerBeat,
                                  int numSamples, std::vector<Event>& events)
{
    const double loopLen = v.lengthInBeats();
    const double stepLen = 4.0 / kStepsPerBar;
    const int solo = soloInstrument.load();
    const auto mutes = muteMask.load();
    auto toSample = [&] (double ppq) { return juce::jlimit (0, numSamples - 1, (int) ((ppq - ppqStart) * samplesPerBeat)); };

    for (double loopStart = std::floor (ppqStart / loopLen) * loopLen - loopLen; loopStart < ppqEnd; loopStart += loopLen)
        for (auto& t : v.tracks)
        {
            if (solo >= 0 && (int) t.type != solo) continue;
            if ((mutes >> (int) t.type) & 1) continue;
            const int soloNote = (solo == (int) Instrument::Drums && juce::isPositiveAndBelow (soloPiece.load(), DrumMap::kNumPieces))
                                     ? DrumMap::all()[(size_t) soloPiece.load()].note : -1;
            for (auto& n : t.notes)
            {
                if (soloNote >= 0 && n.pitch != soloNote) continue;
                if (t.type == Instrument::Drums && (mutes >> 16) != 0)
                    if (const int p = DrumMap::indexForNote (n.pitch); p >= 0 && ((mutes >> (16 + p)) & 1)) continue;
                const double on = loopStart + n.step * stepLen + (isSwungStep (n.step) ? v.swing * kSixteenth * stepLen : 0.0);
                // El final lleva el swing de su propio paso, como la nota siguiente: nunca se pisan.
                const int endStep = n.step + juce::jmax (1, n.length);
                const double off = (t.type == Instrument::Drums && n.pitch != DrumMap::kRiserNote)
                                       ? on + kSixteenth * 0.5 * stepLen - 0.01
                                       : loopStart + endStep * stepLen + (isSwungStep (endStep) ? v.swing * kSixteenth * stepLen : 0.0) - 0.01;
                const float seconds = (float) (n.length * stepLen * samplesPerBeat / sampleRate);
                if (on >= ppqStart && on < ppqEnd)  events.push_back ({ toSample (on), true, t.type, n.pitch, n.velocity, false, n.tune, seconds });
                if (off >= ppqStart && off < ppqEnd) events.push_back ({ toSample (off), false, t.type, n.pitch, 0, false, n.tune });
            }
        }
}

void RhythmAIProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    std::vector<Event> events;
    // Notas que entran (p. ej. del teclado o del piano roll de FL): suenan con la batería interna,
    // o con el sonido del instrumento elegido si se está grabando tu melodía.
    const bool recording = recordArmed.load();
    const auto recType = static_cast<Instrument> (recordAs.load());
    struct Incoming { int sample; int pitch; int velocity; bool on; };
    std::vector<Incoming> incoming;
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        const bool on = msg.isNoteOn(), off = msg.isNoteOff();
        if (! on && ! off) continue;
        if (recording)
        {
            incoming.push_back ({ m.samplePosition, msg.getNoteNumber(), msg.getVelocity(), on });
            events.push_back ({ m.samplePosition, on, recType, msg.getNoteNumber(), on ? msg.getVelocity() : 0, true });
        }
        else if (on)
            events.push_back ({ m.samplePosition, true, Instrument::Drums, msg.getNoteNumber(), msg.getVelocity(), true });
    }
    midi.clear();

    bool hostPlaying = false;
    double ppq = 0.0, bpm = settings.bpm;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm = *b; }
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }

    // Solo suena con "Escuchar" (o con el play de FL si se activa "Sonar con el play de FL"):
    // así, con los .mid ya en sus canales, darle a play en Pattern o Song no duplica las notas.
    const bool playing = internalPlay || (hostPlaying && followHost.load());
    if (! hostPlaying) ppq = internalPpq;

    std::shared_ptr<const Playback> pb;
    {
        const juce::SpinLock::ScopedTryLockType sl (activeLock);
        if (sl.isLocked()) pb = active;
    }
    const Variation* v = pb != nullptr ? &pb->v : nullptr;
    std::shared_ptr<const SampleSet> smp;
    {
        const juce::SpinLock::ScopedTryLockType sl (activeLock);
        if (sl.isLocked()) smp = activeSamples;
    }

    // La pista con "Sonido: Canal de FL" sale por MIDI (canal 1) y deja de sonar dentro. Solo puede haber una:
    // FL da un único puerto de salida MIDI por plugin. Una pieza sola sale en su nota (C5 por defecto);
    // el kit completo, con las notas de cada pieza y sin el riser.
    const int fl = flSlot();
    const int midiTarget = fl < 0 ? -1 : (fl < kNumInstruments ? fl : (int) Instrument::Drums);
    const int midiPiece = fl >= kNumInstruments ? fl - kNumInstruments : -1;
    const int midiPieceNote = midiPiece >= 0 ? DrumMap::all()[(size_t) midiPiece].note : -1;
    if (fl != lastMidiTarget)
    {
        for (int ch = 1; ch <= 16; ++ch) midi.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        lastMidiTarget = fl;
    }

    // Notas de prueba ("Probar" en Canal de FL): cuatro notas, una cada 0,3 s.
    if (const int req = testRequest.exchange (-1); req >= 0) { testSlot = req; testPos = 0; }
    if (testSlot >= 0)
    {
        const auto spacing = (juce::int64) (sampleRate * 0.3), len = (juce::int64) (sampleRate * 0.22);
        for (int k = 0; k < 4; ++k)
        {
            int note = 60 + (k == 1 ? 4 : k == 2 ? 7 : k == 3 ? 12 : 0);   // C5 E5 G5 C6 (nombres de FL)
            if (testSlot == Samples::slotForInstrument (Instrument::Drums)) note = k == 0 ? 36 : k == 1 ? 38 : k == 2 ? 42 : 46;
            else if (testSlot >= kNumInstruments) note = 60;
            for (int edge = 0; edge < 2; ++edge)
            {
                const juce::int64 at = k * spacing + (edge == 0 ? 0 : len) - testPos;
                if (at >= 0 && at < numSamples)
                    midi.addEvent (edge == 0 ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 110) : juce::MidiMessage::noteOff (1, note), (int) at);
            }
        }
        testPos += numSamples;
        if (testPos > 4 * spacing) testSlot = -1;
    }

    const double samplesPerBeat = sampleRate * 60.0 / juce::jmax (20.0, bpm);
    const double ppqEnd = ppq + numSamples / samplesPerBeat;

    if (recording)
    {
        // Con FL en marcha se usa su posición; parado, un reloj propio desde que se pulsó Grabar.
        const double base = playing ? ppq : recFreeBeat;
        for (auto& in : incoming)
        {
            if (recFifo.getFreeSpace() <= 0) break;
            const auto scope = recFifo.write (1);
            if (scope.blockSize1 > 0)
                recBuffer[(size_t) scope.startIndex1] = { base + in.sample / samplesPerBeat, in.pitch, in.velocity, in.on };
        }
        recFreeBeat += numSamples / samplesPerBeat;
        if (recWasPlaying && ! hostPlaying) recHostStopped = true;   // FL se ha parado: fin de la toma
        recWasPlaying = hostPlaying;
    }

    if (playing && v != nullptr && ! v->tracks.empty())
    {
        schedule (*v, ppq, ppqEnd, samplesPerBeat, numSamples, events);
        playheadStep = std::fmod (ppq, v->lengthInBeats()) / (4.0 / kStepsPerBar);
    }
    else
        playheadStep = -1.0;

    if ((wasPlaying && ! playing) || flushVoices.exchange (false))
    {
        for (int ch = 1; ch <= 16; ++ch) midi.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        toneSynth.reset();
        samplePlayer.reset();
        hosted.allNotesOff();
        for (auto& row : held) row.fill (0);
    }
    else if (pb != nullptr)
    {
        // Una nota que suena y cuya pista deja de oírse (apagada, en mute, solo de otra) o cambia sus notas
        // ya no recibiría su final: se corta aquí, al principio del bloque, por la misma salida por la que sonó.
        const int solo = soloInstrument.load();
        const int soloP = soloPiece.load();
        const auto mutes = muteMask.load();
        for (int ti = 0; ti < kNumInstruments; ++ti)
        {
            const auto h = pb->hash[(size_t) ti];
            const bool changed = h != heardHash[(size_t) ti];
            heardHash[(size_t) ti] = h;
            const bool trackGone = h == 0 || changed || ((mutes >> ti) & 1) || (solo >= 0 && solo != ti);
            for (int note = 0; note < 128; ++note)
            {
                if (held[(size_t) ti][(size_t) note] == 0) continue;
                bool cut = trackGone;
                if (! cut && ti == (int) Instrument::Drums)
                {
                    const int p = DrumMap::indexForNote (note);
                    cut = (p >= 0 && ((mutes >> (16 + p)) & 1))
                          || (solo == ti && juce::isPositiveAndBelow (soloP, DrumMap::kNumPieces) && DrumMap::all()[(size_t) soloP].note != note);
                }
                if (cut) events.push_back ({ 0, false, static_cast<Instrument> (ti), note, 0, false, 0 });
            }
        }
    }
    wasPlaying = playing;
    internalPpq = (internalPlay && ! hostPlaying) ? ppqEnd : 0.0;

    // En el mismo instante, primero los finales: una nota que acaba no corta a la que empieza a la vez.
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
                      { return a.sample != b.sample ? a.sample < b.sample : (! a.on && b.on); });

    int cursor = 0;
    for (auto& e : events)
    {
        if (e.sample > cursor)
        {
            drumSynth.render (buffer, cursor, e.sample - cursor);
            toneSynth.render (buffer, cursor, e.sample - cursor);
            samplePlayer.render (buffer, cursor, e.sample - cursor);
            cursor = e.sample;
        }
        if (! e.external) held[(size_t) e.type][(size_t) juce::jlimit (0, 127, e.note)] = e.on ? 1 : 0;
        const bool toMidi = ! e.external && midiTarget == (int) e.type
                            && (midiPieceNote < 0 ? ! (e.type == Instrument::Drums && e.note == DrumMap::kRiserNote)   // kit: sin el riser (FX)
                                                  : e.note == midiPieceNote);
        if (toMidi)
        {
            const int ch = 1;
            int note = e.note;
            if (e.type == Instrument::Drums && pb != nullptr)
                note = juce::jlimit (0, 127, (midiPiece >= 0 ? pb->aloneOut[(size_t) midiPiece] : pb->drumOut[(size_t) juce::jlimit (0, 127, e.note)]) + e.tune);
            midi.addEvent (e.on ? juce::MidiMessage::noteOn (ch, note, (juce::uint8) juce::jlimit (1, 127, e.velocity))
                                : juce::MidiMessage::noteOff (ch, note), e.sample);
        }
        const bool mutedInside = toMidi;   // lo que sale por MIDI ya suena en el otro canal de FL
        if (previewSound && ! mutedInside)
        {
            // Con un sample tuyo en ese instrumento o pieza, suena el sample; si no, el sonido interno.
            const int piece = e.type == Instrument::Drums ? DrumMap::indexForNote (e.note) : -1;
            const int slot = e.type == Instrument::Drums ? (piece >= 0 ? Samples::slotForPiece (piece) : -1) : Samples::slotForInstrument (e.type);
            // Tu VST3 cargado dentro: el del kit (todas las piezas menos el riser) o el de la pista/pieza.
            const int kitSlot = Samples::slotForInstrument (Instrument::Drums);
            const bool kitVst = e.type == Instrument::Drums && e.note != DrumMap::kRiserNote && soundSource[(size_t) kitSlot].load() == SoundVst;
            const int vstSlot = kitVst ? kitSlot : (slot >= 0 && soundSource[(size_t) slot].load() == SoundVst ? slot : -1);
            if (vstSlot >= 0 && hosted.has (vstSlot))
            {
                int note = e.note;
                if (e.type == Instrument::Drums && pb != nullptr)
                    note = juce::jlimit (0, 127, (kitVst ? pb->drumOut[(size_t) juce::jlimit (0, 127, e.note)] : pb->aloneOut[(size_t) juce::jmax (0, piece)]) + e.tune);
                if (e.on) hosted.addMidi (vstSlot, juce::MidiMessage::noteOn (1, note, (juce::uint8) juce::jlimit (1, 127, e.velocity)), e.sample);
                else hosted.addMidi (vstSlot, juce::MidiMessage::noteOff (1, note), e.sample);
                continue;
            }
            const bool wantsSample = slot >= 0 && soundSource[(size_t) slot].load() == SoundSample;
            const std::shared_ptr<const SampleSlot>* sample = (wantsSample && smp != nullptr && (*smp)[(size_t) slot] != nullptr) ? &(*smp)[(size_t) slot] : nullptr;
            if (sample != nullptr)
            {
                if (e.type == Instrument::Drums) { if (e.on) samplePlayer.noteOn (*sample, slot, e.note, e.velocity / 127.0f, e.tune, true); }
                else if (e.on) samplePlayer.noteOn (*sample, slot, e.note, e.velocity / 127.0f, e.note - sampleRoot[(size_t) slot].load(), false);
                else samplePlayer.noteOff (slot, e.note);
            }
            else if (e.type == Instrument::Drums) { if (e.on) drumSynth.trigger (e.note, e.velocity / 127.0f, e.seconds); }
            else if (e.on) toneSynth.noteOn (e.type, e.note, e.velocity / 127.0f);
            else toneSynth.noteOff (e.type, e.note);
        }
    }
    drumSynth.render (buffer, cursor, numSamples - cursor);
    toneSynth.render (buffer, cursor, numSamples - cursor);
    samplePlayer.render (buffer, cursor, numSamples - cursor);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < numSamples; ++i)
            buffer.setSample (ch, i, std::tanh (buffer.getSample (ch, i)));
    hosted.render (buffer, numSamples);   // tus VST3 suenan tal cual, sin el limitador del sonido interno
}

// ----------------------------------------------------------------------------- Estado

void RhythmAIProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto* root = new juce::DynamicObject();
    // Formato 2 = Rhythm AI 2. Los estados de la 1 (sin "formato") se leen igual: mismas claves.
    root->setProperty ("formato", 2);
    root->setProperty ("ajustes", settings.toVar());
    juce::Array<juce::var> arr;
    for (auto& v : variations) arr.add (v.toVar());
    root->setProperty ("variaciones", arr);
    root->setProperty ("seleccion", selected);
    root->setProperty ("semilla", lastSeed);
    root->setProperty ("semillaFija", fixedSeed);
    root->setProperty ("ajustesGeneracion", generatedWith.toVar());
    root->setProperty ("sonido", previewSound.load());
    root->setProperty ("seguir_play_fl", followHost.load());
    root->setProperty ("mapaFL", flMap);
    root->setProperty ("copiaPatternFL", flCopyPattern);
    // Guardar el var en una variable: si es un temporal, se destruye antes del cuerpo del if
    // y snd apuntaría a memoria liberada (fallo F1, lo detecta pluginval).
    const auto soundsVar = soundsToVar();
    if (auto* snd = soundsVar.getDynamicObject())
        for (auto& prop : snd->getProperties()) root->setProperty (prop.name, prop.value);
    if (! melody.empty()) root->setProperty ("melodia", melody.toVar());
    root->setProperty ("nombre_instancia", mcp.getCustomName());
    root->setProperty ("melodia_es", (int) melodyOptions.as);
    root->setProperty ("melodia_build", melodyOptions.buildBars);
    root->setProperty ("melodia_tono_detectado", melodyOptions.useDetectedKey);

    juce::MemoryOutputStream out (destData, false);
    out.writeString (juce::JSON::toString (juce::var (root), true));
}

void RhythmAIProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::MemoryInputStream in (data, (size_t) sizeInBytes, false);
    auto root = juce::JSON::parse (in.readString());
    if (! root.isObject()) return;

    settings.fromVar (root["ajustes"]);
    previewSound = (bool) root.getProperty ("sonido", true);
    followHost = (bool) root.getProperty ("seguir_play_fl", false);
    flMap = root["mapaFL"].isObject() ? root["mapaFL"] : juce::var (new juce::DynamicObject());
    flCopyPattern = (bool) root.getProperty ("copiaPatternFL", true);

    juce::StringArray missing;
    soundsFromVar (root, missing);
    mcp.setInstanceName (root["nombre_instancia"].toString());
    melody = Melody::Source::fromVar (root["melodia"]);
    melodyOptions.as = static_cast<Instrument> (juce::jlimit (0, kNumInstruments - 1, (int) root.getProperty ("melodia_es", (int) Instrument::Lead)));
    if (melodyOptions.as == Instrument::Drums) melodyOptions.as = Instrument::Lead;
    melodyOptions.buildBars = (int) root.getProperty ("melodia_build", 8) == 16 ? 16 : 8;
    melodyOptions.useDetectedKey = (bool) root.getProperty ("melodia_tono_detectado", true);

    variations.clear();
    undoStack.clear();
    if (auto* arr = root["variaciones"].getArray())
        for (auto& v : *arr) variations.push_back (Variation::fromVar (v));
    selected = juce::jlimit (-1, (int) variations.size() - 1, (int) root.getProperty ("seleccion", 0));
    lastSeed = (juce::int64) root.getProperty ("semilla", 0);
    fixedSeed = (juce::int64) root.getProperty ("semillaFija", 0);
    generatedWith = settings;
    if (root["ajustesGeneracion"].isObject()) generatedWith.fromVar (root["ajustesGeneracion"]);
    knownStateHash = 0;   // lo recién cargado no cuenta como cambio
    statusText = missing.isEmpty() ? U ("Sesión restaurada.")
                                   : U ("Sesión restaurada. No encuentro estos archivos o plugins: ") + missing.joinIntoString (", ");
    publishSelected();
    sendChangeMessage();
}

juce::var RhythmAIProcessor::soundsToVar() const
{
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> sources;
    for (auto& c : soundSource) sources.add (c.load());
    root->setProperty ("sonidos", sources);
    root->setProperty ("vst3", hosted.toVar());
    juce::Array<juce::var> sampleList;
    for (int i = 0; i < Samples::kNumSlots; ++i)
        if (auto& sm = samples[(size_t) i]; sm != nullptr)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("slot", i);
            o->setProperty ("archivo", sm->path);
            o->setProperty ("raiz", getSampleRoot (i));
            sampleList.add (juce::var (o));
        }
    root->setProperty ("samples", sampleList);
    root->setProperty ("mute", (juce::int64) muteMask.load());
    juce::Array<juce::var> voices;
    for (auto vm : voiceMode) voices.add (vm);
    root->setProperty ("voces", voices);
    return juce::var (root);
}

void RhythmAIProcessor::soundsFromVar (const juce::var& root, juce::StringArray& missing)
{
    for (auto& sm : samples) sm = nullptr;
    if (auto* list = root["samples"].getArray())
        for (auto& o : *list)
        {
            const int slot = (int) o.getProperty ("slot", -1);
            if (! juce::isPositiveAndBelow (slot, Samples::kNumSlots)) continue;
            setSampleRoot (slot, (int) o.getProperty ("raiz", 60));
            juce::File f (o["archivo"].toString());
            juce::String err;
            if (auto loaded = f.existsAsFile() ? Samples::load (f, err) : nullptr) samples[(size_t) slot] = std::move (loaded);
            else missing.add (f.getFileName());
        }
    publishSamples();
    // Sonido de cada pista. En sesiones antiguas: sample si había uno cargado, si no el interno.
    for (int i = 0; i < Samples::kNumSlots; ++i) soundSource[(size_t) i] = samples[(size_t) i] != nullptr ? (int) SoundSample : (int) SoundInternal;
    if (auto* list = root["sonidos"].getArray())
        for (int i = 0; i < juce::jmin (Samples::kNumSlots, list->size()); ++i)
            soundSource[(size_t) i] = juce::jlimit (0, (int) SoundVst, (int) (*list)[i]);
    // Tus VST3 con su preset. Si alguno no está en este PC, esa pista vuelve al sonido interno.
    const auto vstMissing = hosted.restore (root["vst3"]);
    for (int i = 0; i < Samples::kNumSlots; ++i)
        if (soundSource[(size_t) i].load() == SoundVst && ! hosted.has (i)) soundSource[(size_t) i] = SoundInternal;
    for (auto& m : vstMissing) missing.add (m);
    muteMask = (juce::uint64) (juce::int64) root.getProperty ("mute", 0);
    voiceMode.fill (0);
    if (auto* list = root["voces"].getArray())
        for (int i = 0; i < juce::jmin (kNumInstruments, list->size()); ++i)
            voiceMode[(size_t) i] = juce::jlimit (0, 2, (int) (*list)[i]);
}

void RhythmAIProcessor::resetAll()
{
    internalPlay = false;
    settings = SongSettings();
    settings.stepsPerBar = validStepsPerBar ((int) getUserNumber ("pasosPorCompas", kCoarseStepsPerBar));
    melody = Melody::Source();
    melodyOptions = Melody::Options();
    for (auto& sm : samples) sm = nullptr;
    for (auto& r : sampleRoot) r = 60;
    publishSamples();
    previewSound = true;
    followHost = false;
    for (auto& src : soundSource) src = SoundInternal;
    hosted.unloadAll();
    soloInstrument = -1;
    soloPiece = -1;
    muteMask = 0;
    voiceMode.fill (0);
    undoStack.clear();
    variations.clear();
    selected = -1;
    generateWithRules ({}, U ("Proyecto nuevo: ajustes de fábrica y unos ejemplos con reglas. Elige instrumentos y pulsa Generar."));
    ++settingsVersion;
    sendChangeMessage();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RhythmAIProcessor(); }
