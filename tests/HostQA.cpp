// Host simulado (bloque A5 de docs/2.0/calidad.md). QA: carga el procesador del plugin sin interfaz, genera, pone el bajo en "Canal de FL" y comprueba la salida MIDI.
#include "../Source/PluginProcessor.h"
#include <iostream>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static juce::var cmd (const juce::String& json) { return juce::JSON::parse (json); }

namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }   // de JUCE (juce_events)

// Corre body en otro hilo mientras el principal atiende mensajes (como el servidor MCP en FL).
// Sin runDispatchLoop/stopDispatchLoop: tras parar el bucle una vez, JUCE no deja volver a arrancarlo.
static void onWorker (std::function<void()> body)
{
    std::atomic<bool> done { false };
    struct Worker : juce::Thread
    {
        Worker() : juce::Thread ("QA") {}
        std::function<void()> body;
        void run() override { body(); }
    } worker;
    worker.body = [&] { body(); done = true; };
    worker.startThread();
    while (! done.load())
        if (! juce::detail::dispatchNextMessageOnSystemQueue (true)) juce::Thread::sleep (1);
    worker.stopThread (30000);
}

// A11 (#28): FL Link en solo lectura con un FL falso. Corre en otro hilo mientras el principal
// atiende mensajes: así se ve que esperar a FL nunca para el hilo de mensajes.
static int flLinkChecks (RhythmAIProcessor& proc)
{
    int fails = 0;
    FlProject mute;                                          // FL que nunca contesta
    mute.startTestMode ([] (const juce::MemoryBlock&) {}, 300);
    FlProject talk;                                          // FL que contesta como el bridge v2
    talk.startTestMode ([&talk] (const juce::MemoryBlock& body)
    {
        int client = 0, id = 0; char kind = 0; juce::String token, text;
        if (! FlLink::decodeRequest (body, client, id, kind, token, text)) return;
        juce::String out = "?";
        if (text == "dump channels") out = "0|Kick|sampler|vol=0.780|pan=0.000|mute=False|mixer=1\n1|Serum 2 Lead|plugin|vol=0.500|pan=-0.200|mute=True|mixer=3\n2|808|sampler|vol=0.640|pan=0.000|mute=False|mixer=2";
        if (text == "dump mixer") out = "0|Master|vol=0.800|pan=0.000|mute=False|canales=-\n1|Insert 1|vol=0.700|pan=0.000|mute=False|canales=0,9\n2|Insert 2|vol=0.700|pan=0.000|mute=False|canales=2";
        if (text == "dump patterns") out = "1|Drop|len=16\n2|Break|len=32";
        if (text == "dump state") out = "playing=False|recording=False|tempo=150.0|songpos=0.0|mode=pattern|pattern=1|channels=3";
        const auto reply = FlLink::encodeReply (client, id, 'O', out);
        juce::MessageManager::callAsync ([&talk, reply] { talk.link().injectForTest (reply); });
    }, 2000);

    std::atomic<int> ticks { 0 };
    struct Tick : juce::Timer { std::atomic<int>& n; explicit Tick (std::atomic<int>& t) : n (t) {} void timerCallback() override { ++n; } } tick (ticks);
    tick.startTimer (20);

    juce::var silent, canales, mixer, patrones, estado, viaMcp;
    double silentMs = 0, mcpMs = 0;
    int ticksDuringWait = 0;
    auto body = [&]
    {
        const int before = ticks.load();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        silent = mute.readBlocking ("canales", 300);
        silentMs = juce::Time::getMillisecondCounterHiRes() - t0;
        ticksDuringWait = ticks.load() - before;
        canales = talk.readBlocking ("canales", 2000);
        mixer = talk.readBlocking ("mixer", 2000);
        patrones = talk.readBlocking ("patrones", 2000);
        estado = talk.readBlocking ("estado", 2000);
        // MCP de verdad: el plugin no tiene FL (no hay puertos FLStudioMCP aquí) → error claro y rápido.
        juce::var call (new juce::DynamicObject());
        call.getDynamicObject()->setProperty ("jsonrpc", "2.0");
        call.getDynamicObject()->setProperty ("id", 7);
        call.getDynamicObject()->setProperty ("method", "tools/call");
        juce::var params (new juce::DynamicObject());
        params.getDynamicObject()->setProperty ("name", "fl_canales");
        params.getDynamicObject()->setProperty ("arguments", juce::var (new juce::DynamicObject()));
        call.getDynamicObject()->setProperty ("params", params);
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        viaMcp = McpServer::postLocal (proc.getMcp().getPort(), call, 15000);
        mcpMs = juce::Time::getMillisecondCounterHiRes() - t1;
    };
    onWorker (body);
    tick.stopTimer();

    const bool silentOk = ! (bool) silent["ok"] && silentMs < 2500 && ticksDuringWait >= 5;
    std::cout << "A11 FL que no responde: " << (silentOk ? "bien" : "MAL") << " (" << juce::roundToInt (silentMs) << " ms, "
              << ticksDuringWait << " ticks del hilo de mensajes mientras, error \"" << silent["error"].toString() << "\")" << std::endl;
    if (! silentOk) { ++fails; std::cout << "FALLO: A11 FL que no responde\n"; }

    const auto* ch = canales["canales"].getArray();
    const bool readOk = (bool) canales["ok"] && ch != nullptr && ch->size() == 3
        && (*ch)[1]["nombre"].toString() == "Serum 2 Lead" && (*ch)[1]["tipo"].toString() == "plugin" && (bool) (*ch)[1]["mute"]
        && (*ch)[2]["nombre"].toString() == "808" && (int) (*ch)[0]["mixer"] == 1
        && mixer["mixer"].size() == 3 && mixer["mixer"][0]["nombre"].toString() == "Master"
        && mixer["mixer"][1]["canales"].isString() && mixer["mixer"][2]["canales"].isString() && mixer["mixer"][2]["canales"].toString() == "2"
        && patrones["patrones"].size() == 2 && (int) patrones["patrones"][1]["len"] == 32
        && std::abs ((double) estado["estado"]["tempo"] - 150.0) < 0.001 && estado["estado"]["mode"].toString() == "pattern";
    std::cout << "A11 FL que responde: " << (readOk ? "bien" : "MAL") << " (canales " << (ch != nullptr ? ch->size() : -1)
              << ", mixer " << mixer["mixer"].size() << ", patterns " << patrones["patrones"].size() << ", tempo " << estado["estado"]["tempo"].toString() << ")" << std::endl;
    if (! readOk) { ++fails; std::cout << "FALLO: A11 lectura del FL falso\n" << juce::JSON::toString (canales) << "\n"; }

    const auto text = viaMcp["result"]["content"][0]["text"].toString();
    const bool mcpOk = (bool) viaMcp["result"]["isError"] && text.contains ("\"ok\": false") && mcpMs < 7000;
    std::cout << "A11 MCP fl_canales sin FL: " << (mcpOk ? "bien" : "MAL") << " (" << juce::roundToInt (mcpMs) << " ms) " << text.replace ("\n", " ").substring (0, 160) << std::endl;
    if (! mcpOk) { ++fails; std::cout << "FALLO: A11 MCP sin FL\n" << juce::JSON::toString (viaMcp) << "\n"; }

    const auto tools = McpServer::toolList()["tools"];
    int flTools = 0;
    for (int i = 0; i < tools.size(); ++i) if (tools[i]["name"].toString().startsWith ("fl_")) ++flTools;
    if (flTools != 4) { ++fails; std::cout << "FALLO: tools/list tiene " << flTools << " herramientas fl_* (deben ser 4)\n"; }
    return fails;
}

static juce::var rpc (const juce::String& method, const juce::var& params, int id = 1)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("jsonrpc", "2.0");
    o->setProperty ("id", id);
    o->setProperty ("method", method);
    o->setProperty ("params", params);
    return juce::var (o);
}

static juce::var toolCall (int port, const juce::String& tool, const juce::String& argsJson, double& ms)
{
    auto* params = new juce::DynamicObject();
    params->setProperty ("name", tool);
    params->setProperty ("arguments", juce::JSON::parse (argsJson));
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto r = McpServer::postLocal (port, rpc ("tools/call", juce::var (params)), 20000);
    ms = juce::Time::getMillisecondCounterHiRes() - t0;
    return r;
}

// A7 (#27): servidor MCP 2.0. Dos clientes a la vez, respuestas de menos de 1 s (salvo fl_*),
// versión de protocolo (F3), lotes (F4), valores fuera de rango o no válidos (F5, F6) y borrar preset (F2).
static int mcpChecks (RhythmAIProcessor& proc)
{
    int fails = 0;
    auto fail = [&fails] (const juce::String& what) { ++fails; std::cout << "FALLO: " << what << "\n"; };
    const int port = proc.getMcp().getPort();
    proc.getFl().startTestMode ([] (const juce::MemoryBlock&) {}, 3000);   // FL que tarda: fl_canales espera 3 s

    onWorker ([&]
    {
        // Dos clientes: uno espera a FL y el otro no tiene que esperar a ese.
        double slowMs = 0, fastMs = 0;
        juce::var slow;
        struct Slow : juce::Thread
        {
            Slow (int p, juce::var& r, double& m) : juce::Thread ("cliente lento"), port (p), result (r), ms (m) {}
            void run() override { result = toolCall (port, "fl_canales", "{}", ms); }
            int port; juce::var& result; double& ms;
        } slowClient (port, slow, slowMs);
        slowClient.startThread();
        juce::Thread::sleep (150);
        const auto fast = toolCall (port, "estado_rhythm_ai", R"({"con_notas":false})", fastMs);
        slowClient.stopThread (15000);
        const bool both = ! (bool) fast["result"]["isError"] && fastMs < 1000 && slowMs > 2500 && slow["result"].isObject();
        std::cout << "A7 dos clientes a la vez: " << (both ? "bien" : "MAL") << " (estado en " << juce::roundToInt (fastMs)
                  << " ms mientras fl_canales esperaba a FL " << juce::roundToInt (slowMs) << " ms)" << std::endl;
        if (! both) fail ("A7 dos clientes a la vez");

        // Cada herramienta del plugin responde en menos de 1 s.
        const std::vector<std::pair<juce::String, juce::String>> calls {
            { "estado_rhythm_ai", "{}" }, { "cambiar_ajustes", R"({"ajustes":{"genero":"Techno"}})" },
            { "generar_en_plugin", R"({"semilla":77})" }, { "elegir_variacion", R"({"indice":1})" },
            { "describir_opciones", R"({"pista":"bajo"})" }, { "ajustes_de_pista", R"({"pista":"bajo","densidad":60})" },
            { "ajustes_en_vivo", R"({"pista":"kick","densidad":1})" }, { "escuchar", R"({"ver":"todas"})" },
            { "sonido_de_pista", "{}" }, { "presets", R"({"accion":"lista"})" }, { "peticion_pendiente", "{}" },
            { "editar_notas", R"({"pista":"kick","cambios":[{"accion":"poner","paso":3}]})" },
            { "deshacer_o_nuevo", R"({"accion":"deshacer"})" }, { "instancias", "{}" } };
        double worst = 0; juce::String worstTool;
        for (auto& [tool, args] : calls)
        {
            double ms = 0;
            const auto r = toolCall (port, tool, args, ms);
            if (! r["result"].isObject()) fail ("A7 " + tool + " sin respuesta");
            if (ms > worst) { worst = ms; worstTool = tool; }
        }
        std::cout << "A7 respuestas: la más lenta " << worstTool << " " << juce::roundToInt (worst) << " ms" << std::endl;
        if (worst >= 1000) fail ("A7 una respuesta tarda 1 s o más: " + worstTool);

        // F3: versión de protocolo.
        auto init = [port] (const juce::String& v)
        {
            auto* p = new juce::DynamicObject();
            p->setProperty ("protocolVersion", v);
            return McpServer::postLocal (port, rpc ("initialize", juce::var (p)), 5000)["result"]["protocolVersion"].toString();
        };
        const auto weird = init ("1999-01-01"), known = init ("2025-06-18");
        std::cout << "F3 versión: 1999-01-01 -> " << weird << ", 2025-06-18 -> " << known << std::endl;
        if (weird != "2026-07-28" || known != "2025-06-18") fail ("F3 versión de protocolo");

        // F4: un lote → -32600.
        juce::Array<juce::var> batch { rpc ("ping", juce::var (new juce::DynamicObject()), 1), rpc ("ping", juce::var (new juce::DynamicObject()), 2) };
        const auto b = McpServer::postLocal (port, batch, 5000);
        std::cout << "F4 lote: " << b["error"]["code"].toString() << std::endl;
        if ((int) b["error"]["code"] != -32600) fail ("F4 lote");

        // F5 y F6: fuera de rango o no válido → isError y no se aplica.
        double ms = 0;
        auto isError = [] (const juce::var& r) { return (bool) r["result"]["isError"]; };
        const auto bpmBefore = proc.settings.bpm;
        const bool f5a = isError (toolCall (port, "ajustes_de_pista", R"({"pista":"bajo","densidad":500})", ms));
        const bool f5b = isError (toolCall (port, "ajustes_de_pista", R"({"pista":"bajo","octava":9})", ms));
        const bool f5c = isError (toolCall (port, "cambiar_ajustes", R"({"ajustes":{"bpm":-5}})", ms)) && std::abs (proc.settings.bpm - bpmBefore) < 0.001;
        const bool f6 = isError (toolCall (port, "ajustes_de_pista", R"({"pista":"bajo","opcion_b":"Valor inventado"})", ms));
        const bool density = juce::roundToInt (proc.settings.instruments[(size_t) Instrument::Bass].density * 100.0f) == 60;
        std::cout << "F5/F6 valores no válidos: densidad 500 " << f5a << ", octava 9 " << f5b << ", bpm -5 " << f5c << ", opcion_b inventada " << f6
                  << ", densidad sin tocar " << density << std::endl;
        if (! (f5a && f5b && f5c && f6 && density)) fail ("F5/F6 valores no válidos");

        // F2: borrar un preset.
        toolCall (port, "presets", R"({"accion":"guardar","nombre":"qa-borrar"})", ms);
        const auto del = toolCall (port, "presets", R"({"accion":"borrar","nombre":"qa-borrar"})", ms);
        const auto missing = toolCall (port, "presets", R"({"accion":"borrar","nombre":"qa-no-existe"})", ms);
        const bool f2 = ! isError (del) && isError (missing);
        std::cout << "F2 borrar preset: " << (f2 ? "bien" : "MAL") << std::endl;
        if (! f2) fail ("F2 borrar preset");
    });
    return fails;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<RhythmAIProcessor> p (dynamic_cast<RhythmAIProcessor*> (createPluginFilter()));
    const double sr = 48000; const int bs = 512;
    p->setPlayConfigDetails (0, 2, sr, bs);
    p->prepareToPlay (sr, bs);
    auto show = [] (const char* what, const juce::var& r) { std::cout << what << ": " << juce::JSON::toString (r, true).substring (0, 300) << std::endl; };
    show ("generar", p->handleMcpCommand (cmd (R"({"accion":"generar","ajustes":{"genero":"Techno","compases":4,"instrumentos":{"bajo":true}}})")));
    int fails = 0;
    for (auto [pista, expectNotes] : std::vector<std::pair<juce::String, bool>> { { "bajo", true }, { "kick", true }, { "bateria", true } })
    {
        show ("sonido", p->handleMcpCommand (cmd (R"({"accion":"sonido_de_pista","pista":")" + pista + R"(","fuente":"canal_fl"})")));
        p->internalPlay = true;
        juce::AudioBuffer<float> buf (2, bs);
        juce::MidiBuffer midi;
        int on = 0, off = 0; std::set<int> chans, notes; int maxOpen = 0, open = 0;
        const int blocks = (int) (sr * 60.0 / 132.0 * 16 / bs);   // 4 compases a 132 BPM
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear(); buf.clear();
            p->processBlock (buf, midi);
            for (const auto m : midi)
            {
                auto msg = m.getMessage();
                if (msg.isNoteOn()) { ++on; ++open; chans.insert (msg.getChannel()); notes.insert (msg.getNoteNumber()); }
                if (msg.isNoteOff()) { ++off; --open; }
                maxOpen = juce::jmax (maxOpen, open);
            }
        }
        p->internalPlay = false;
        midi.clear(); p->processBlock (buf, midi);
        int finalOffs = 0; for (const auto m : midi) if (m.getMessage().isAllNotesOff() || m.getMessage().isNoteOff()) ++finalOffs;
        std::cout << "MIDI " << pista << ": note-on " << on << ", note-off " << off << ", canales " << (int) chans.size() << " (" << (chans.empty() ? 0 : *chans.begin())
                  << "), notas distintas " << (int) notes.size() << ", max abiertas " << maxOpen << ", cortes al parar " << finalOffs << std::endl;
        if (expectNotes && on == 0) { ++fails; std::cout << "FALLO: no sale MIDI para " << pista << std::endl; }
        if (on - off > 0 && finalOffs == 0) { ++fails; std::cout << "FALLO: notas colgadas\n"; }
    }
    // Deshacer por transacciones (#20): Generar otra vez y Deshacer deja las variaciones de antes.
    {
        auto toText = [] (const std::vector<Variation>& vs)
        {
            juce::String t;
            for (auto& v : vs) t << juce::JSON::toString (v.toVar(), true);
            return t;
        };
        const auto before = toText (p->getVariations());
        const int selBefore = p->getSelectedIndex();
        p->handleMcpCommand (cmd (R"({"accion":"generar"})"));
        const bool changedAfterGenerate = toText (p->getVariations()) != before;
        const auto r = p->handleMcpCommand (cmd (R"({"accion":"deshacer_o_nuevo","que":"deshacer"})"));
        const bool restored = toText (p->getVariations()) == before && p->getSelectedIndex() == selBefore;
        std::cout << "deshacer tras generar: cambia " << (changedAfterGenerate ? "si" : "no") << ", vuelve igual " << (restored ? "si" : "no")
                  << " (" << juce::JSON::toString (r, true).substring (0, 120) << ")" << std::endl;
        if (! changedAfterGenerate || ! restored) { ++fails; std::cout << "FALLO: Deshacer no devuelve la generación anterior\n"; }
    }
    // Semilla (#23): generar por MCP con una semilla dos veces da lo mismo; la respuesta la dice; hay traza.
    {
        auto notes = [&p]
        {
            juce::String t;
            for (auto& v : p->getVariations()) for (auto& tr : v.tracks) for (auto& n : tr.notes) t << n.step << ":" << n.pitch << " ";
            return t;
        };
        const auto r1 = p->handleMcpCommand (cmd (R"({"accion":"generar","semilla":4321})"));
        const auto first = notes();
        p->handleMcpCommand (cmd (R"({"accion":"generar"})"));
        const auto other = notes();
        p->handleMcpCommand (cmd (R"({"accion":"generar","semilla":4321})"));
        const bool same = notes() == first && other != first && (int) r1.getProperty ("semilla", 0) == 4321 && p->getLastSeed() == 4321;
        const auto rows = p->explainSelected();
        std::cout << "semilla 4321 dos veces: " << (same ? "igual" : "DISTINTO") << ", traza " << (int) rows.size() << " filas" << std::endl;
        if (! same) { ++fails; std::cout << "FALLO: la misma semilla no repite las variaciones\n"; }
        if (rows.size() < 20 || ! p->explainSelectedCsv().contains ("familia,genero")) { ++fails; std::cout << "FALLO: sin traza de la variación\n"; }
    }
    // Nombres unificados del MCP (#25): los nuevos cambian lo mismo que el panel; los viejos avisan "obsoleto".
    {
        auto run = [&p] (const char* json) { return p->handleMcpCommand (cmd (json)); };
        auto& bass = p->settings.instruments[(size_t) Instrument::Bass];
        auto& synth = p->settings.instruments[(size_t) Instrument::Synth];
        const int kick = DrumMap::indexForNote (DrumMap::noteFor ("kick")), snare = DrumMap::indexForNote (DrumMap::noteFor ("snare"));
        run (R"({"accion":"ajustes_de_pista","pista":"bajo","relacion_kick":"Evita el kick"})");
        const bool rel = bass.extra[2] == 2 && ! bass.toggle;
        const auto old = run (R"({"accion":"ajustes_de_pista","pista":"bajo","interruptor":true})");
        const bool warned = old["obsoleto"].toString().contains ("relacion_kick");
        run (R"({"accion":"ajustes_de_pista","pista":"synth","rol":"Hoover"})");
        const bool rol = synth.extra[0] == 2 && synth.optionA == 0;
        run (R"({"accion":"ajustes_de_pista","pista":"bateria","relleno":"Build-up"})");
        const bool fill = p->settings.pieces[(size_t) snare].extra[2] == 3 && p->settings.pieces[(size_t) kick].extra[2] == 2;
        run (R"({"accion":"ajustes_de_pista","pista":"kick","patron":"Galope"})");
        const bool kickStyle = p->settings.pieces[(size_t) kick].extra[0] == 6;   // 0 Según género, 1 Como se genera ... 6 Galope
        const auto pos = run (R"({"accion":"ajustes_de_pista","pista":"lead","ritmo":{"Desplazamiento":"A contratiempo"}})");
        const bool shift = p->settings.instruments[(size_t) Instrument::Lead].rhythm[RPosition] == 2 && ! pos.hasProperty ("obsoleto");
        const auto desc = run (R"({"accion":"describir_opciones","pista":"bajo"})");
        const bool described = desc["pista"]["unificado"]["relacion_kick"]["valor"].toString().isNotEmpty();
        const bool all = rel && warned && rol && fill && kickStyle && shift && described;
        std::cout << "nombres unificados del MCP: " << (all ? "bien" : "MAL") << " (relacion " << rel << ", obsoleto " << warned << ", rol " << rol
                  << ", relleno " << fill << ", patron " << kickStyle << ", desplazamiento " << shift << ", describir " << described << ")" << std::endl;
        if (! all) { ++fails; std::cout << "FALLO: nombres unificados del MCP\n"; }
    }
    // Un estado de Rhythm AI 1 (sin "formato") se carga: mismo género y variaciones.
    {
        juce::MemoryBlock st; p->getStateInformation (st);
        auto root = juce::JSON::parse (st.toString());
        root.getDynamicObject()->removeProperty ("formato");
        const auto v1 = juce::JSON::toString (root);
        std::unique_ptr<RhythmAIProcessor> old (dynamic_cast<RhythmAIProcessor*> (createPluginFilter()));
        old->setStateInformation (v1.toRawUTF8(), (int) v1.getNumBytesAsUTF8());
        const bool same = old->getVariations().size() == p->getVariations().size()
                          && old->settings.style == p->settings.style;
        std::cout << "estado de la 1 (sin formato): " << (same ? "se carga igual" : "NO se carga igual") << std::endl;
        if (! same) { ++fails; std::cout << "FALLO: no se lee un estado de Rhythm AI 1\n"; }
    }
    // #20: un preset de Rhythm AI 1 (version 1) se carga sin perder nada, y al sobrescribirlo queda un .v1.bak.
    {
        const auto file = RhythmAIProcessor::presetFolder().getChildFile ("qa-preset-v1.rhythmai");
        const auto bak = file.getSiblingFile (file.getFileName() + ".v1.bak");
        bak.deleteFile();
        p->settings.style = "Gabber 90s"; p->settings.bpm = 182; p->settings.mood = "Oscura";
        p->settings.instruments[(size_t) Instrument::Lead].octave = 1;
        auto* root = new juce::DynamicObject();
        root->setProperty ("tipo", "rhythm-ai-preset");
        root->setProperty ("version", 1);
        root->setProperty ("plugin", "1.0.58");
        root->setProperty ("nombre", "qa-preset-v1");
        root->setProperty ("ajustes", p->settings.toVar());
        root->setProperty ("sonidos_de_pista", juce::var (new juce::DynamicObject()));
        RhythmAIProcessor::presetFolder().createDirectory();
        file.replaceWithText (juce::JSON::toString (juce::var (root), false));
        const auto expected = juce::JSON::toString (p->settings.toVar());
        std::unique_ptr<RhythmAIProcessor> fresh (dynamic_cast<RhythmAIProcessor*> (createPluginFilter()));
        juce::String error;
        const bool loaded = fresh->loadPreset (file, error);
        const bool same = loaded && juce::JSON::toString (fresh->settings.toVar()) == expected;
        juce::File written;
        fresh->savePreset ("qa-preset-v1", written, error);
        const bool backed = bak.existsAsFile() && (int) juce::JSON::parse (bak.loadFileAsString())["version"] == 1
                            && (int) juce::JSON::parse (written.loadFileAsString())["version"] == 2;
        std::cout << "preset de la 1: " << (same ? "se carga igual" : "NO se carga igual") << ", .v1.bak " << (backed ? "si" : "no") << std::endl;
        if (! same || ! backed) { ++fails; std::cout << "FALLO: preset de Rhythm AI 1\n"; }
        file.deleteFile(); bak.deleteFile();
    }
    fails += flLinkChecks (*p);
    fails += mcpChecks (*p);
    // Estado del plugin (guardar/cargar como hace FL al guardar el proyecto).
    juce::MemoryBlock state; p->getStateInformation (state);
    std::unique_ptr<RhythmAIProcessor> q (dynamic_cast<RhythmAIProcessor*> (createPluginFilter()));
    q->setStateInformation (state.getData(), (int) state.getSize());
    juce::MemoryBlock state2; q->getStateInformation (state2);
    std::cout << "estado: " << state.getSize() << " bytes, recargado " << state2.getSize() << " bytes, igual " << (state == state2 ? "si" : "no") << std::endl;
    if (state != state2) { ++fails; std::cout << "FALLO: guardar -> cargar -> guardar no da el mismo estado\n"; }
    p->releaseResources();
    std::cout << (fails == 0 ? "HOST QA OK" : "HOST QA CON FALLOS") << std::endl;
    return fails;
}
