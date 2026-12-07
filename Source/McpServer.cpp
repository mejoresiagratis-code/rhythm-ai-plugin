#include "McpServer.h"
#include "Text.h"

namespace
{
    // Herramientas que ve Claude (mismo formato que tools/list de MCP).
    const char* const kToolsJsonA = R"json([{"name":"estado_rhythm_ai","description":"Lee el estado del plugin Rhythm AI abierto en FL Studio: ajustes (género, tempo, tonalidad, acordes, instrumentos activos), lista de variaciones, las notas de la variación elegida, la melodía cargada y el vocabulario válido. Úsalo antes de escribir variaciones para respetar tonalidad y tempo.","inputSchema":{"type":"object","properties":{"con_notas":{"type":"boolean","description":"Incluir las notas de la variación elegida (por defecto sí)."}}}},{"name":"cambiar_ajustes","description":"Cambia los ajustes de Rhythm AI (género, BPM, compases, tonalidad, acordes, instrumentos y piezas activas). La interfaz del plugin se actualiza al momento.","inputSchema":{"type":"object","properties":{"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8],"description":"Compases que genera el motor de reglas."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}}},"required":["ajustes"]}},{"name":"generar_en_plugin","description":"Hace que Rhythm AI genere variaciones con su propio motor (reglas, gratis y al instante; o la IA local Ollama si usar_ia es true). Opcionalmente cambia antes los ajustes.","inputSchema":{"type":"object","properties":{"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8],"description":"Compases que genera el motor de reglas."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}},"usar_ia":{"type":"boolean"}}}},{"name":"enviar_variaciones","description":"Carga en Rhythm AI variaciones MIDI escritas por ti (Claude): aparecen en la lista del plugin para escucharlas y arrastrar cada pista al piano roll de FL. Úsalo para builds, drops, fills, líneas de bajo, melodías o progresiones que pida el usuario.\n\nFormato de una variación:\n{\"nombre\": \"Build techno\", \"descripcion\": \"...\", \"compases\": 8, \"pasos_por_compas\": 16, \"swing\": 0,\n \"ajustar_a_escala\": true,\n \"pistas\": {\n   \"bateria\": {\"kick\": \"X...X...X...X...\", \"snare\": [[4, 1, 100], [12, 1, 100]]},\n   \"bajo\": [[0, 2, 45, 110], [2, 1, 45, 80]],\n   \"lead\": [[0, 4, \"A4\", 100]]\n }}\n- Pasos: desde 0 al principio del compás 1; con pasos_por_compas 16 cada paso es una semicorchea (usa 24 o 48 para tresillos, 32 para fusas, 96 para lo más fino).\n- Notas melódicas: [paso, duración en pasos, nota MIDI o nombre (C4 = 60; FL Studio llama C5 al 60), velocity 1-127].\n- Batería: por pieza (kick, snare, clap, hat, open_hat, hit, shaker, tom, cymbal, riser), una cadena con un carácter por paso (X fuerte, x normal, o media, g fantasma, \".\" silencio, \"|\" separador opcional) o una lista [paso, velocity] o [paso, duración, velocity].\n- Pistas: bateria, bajo, acordes, pad, lead, pluck, synth (una de cada como mucho). Para acordes y pads, varias notas en el mismo paso.\n- ajustar_a_escala (por defecto true) lleva las notas a la tonalidad del plugin y a un rango razonable; ponlo a false para notas cromáticas a propósito.\n- Hasta 64 compases por variación.","inputSchema":{"type":"object","properties":{"variaciones":{"type":"array","minItems":1,"items":{"type":"object"},"description":"Una o varias variaciones en el formato descrito."},"reemplazar":{"type":"boolean","description":"true (por defecto): sustituye la lista; false: las añade al final."},"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8],"description":"Compases que genera el motor de reglas."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}}},"required":["variaciones"]}})json";
    const char* const kToolsJsonB = R"json(,{"name":"variaciones_de_melodia","description":"Usa \"Tu melodía\" de Rhythm AI: carga una melodía (un .mid del disco, o notas que escribas) y crea sus variaciones: original, humanizada, corregida, segunda voz, con pad, repetición con final, troceada y build de 8 o 16 compases + drop. Sin archivo ni notas, rehace las variaciones de la melodía ya cargada (útil para cambiar el build a 16).","inputSchema":{"type":"object","properties":{"archivo":{"type":"string","description":"Ruta completa de un .mid en el PC."},"notas":{"type":"array","items":{"type":"array"},"description":"[paso, duración, nota, velocity] como en enviar_variaciones."},"pasos_por_compas":{"type":"integer","description":"Para \"notas\"; por defecto 16."},"nombre":{"type":"string"},"opciones":{"type":"object","properties":{"es":{"type":"string","enum":["bajo","acordes","pad","lead","pluck","synth"],"description":"Qué instrumento es la melodía."},"build":{"type":"integer","enum":[8,16],"description":"Compases del build antes del drop."},"tonalidad_detectada":{"type":"boolean","description":"true: detecta la tonalidad; false: usa la del plugin."}}},"ajustes":{"type":"object","description":"Ajustes del plugin que cambiar (solo los que vengan). Los nombres válidos están en el \"vocabulario\" de estado_rhythm_ai.","properties":{"genero":{"type":"string","description":"Género, p. ej. \"Techno\", \"Gabber 90s\", \"Trap\". Otro texto vale como género libre."},"bpm":{"type":"number"},"compases":{"type":"integer","enum":[1,2,4,8],"description":"Compases que genera el motor de reglas."},"tonica":{"type":"string","description":"\"La\", \"A\", \"Do#\", \"Bb\"..."},"escala":{"type":"string","description":"\"Menor\", \"Mayor\", \"Dórica\", \"Frigia\", \"Menor armónica\"..."},"acordes":{"type":"string","description":"Progresión, p. ej. \"Am F C G\"; vacío = automática."},"descripcion":{"type":"string","description":"Texto libre para la IA local."},"variaciones":{"type":"integer","minimum":1,"maximum":8},"instrumentos":{"type":"object","description":"Activar o apagar: {\"bajo\": true, \"acordes\": false, \"pad\": ..., \"lead\": ..., \"pluck\": ..., \"synth\": ...}","additionalProperties":{"type":"boolean"}},"percusion":{"type":"object","description":"Piezas: {\"kick\": true, \"snare\": ..., \"clap\": ..., \"hat\": ..., \"open_hat\": ..., \"hit\": ..., \"shaker\": ..., \"tom\": ..., \"cymbal\": ..., \"riser\": ...}","additionalProperties":{"type":"boolean"}}}}}}},{"name":"elegir_variacion","description":"Elige qué variación de la lista suena y se ve en Rhythm AI (empieza en 1).","inputSchema":{"type":"object","properties":{"indice":{"type":"integer","minimum":1}},"required":["indice"]}},{"name":"guardar_midis","description":"Guarda un .mid por instrumento de la variación elegida en una carpeta (por defecto Documentos\\Rhythm AI) y devuelve las rutas.","inputSchema":{"type":"object","properties":{"carpeta":{"type":"string"}}}}])json";

    juce::var rpcResult (const juce::var& id, const juce::var& result)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("jsonrpc", "2.0");
        o->setProperty ("id", id);
        o->setProperty ("result", result);
        return juce::var (o);
    }

    juce::var rpcError (const juce::var& id, int code, const juce::String& message)
    {
        auto* e = new juce::DynamicObject();
        e->setProperty ("code", code);
        e->setProperty ("message", message);
        auto* o = new juce::DynamicObject();
        o->setProperty ("jsonrpc", "2.0");
        o->setProperty ("id", id);
        o->setProperty ("error", juce::var (e));
        return juce::var (o);
    }

    juce::var textResult (const juce::String& text, bool isError)
    {
        auto* item = new juce::DynamicObject();
        item->setProperty ("type", "text");
        item->setProperty ("text", text);
        auto* o = new juce::DynamicObject();
        o->setProperty ("content", juce::Array<juce::var> { juce::var (item) });
        o->setProperty ("isError", isError);
        return juce::var (o);
    }

    // De la llamada a una herramienta a la orden que entiende el plugin.
    juce::var commandFor (const juce::String& tool, const juce::var& a)
    {
        auto* c = new juce::DynamicObject();
        juce::var cmd (c);
        auto copy = [&] (const char* name) { if (a.hasProperty (name)) c->setProperty (name, a[name]); };
        if (tool == "estado_rhythm_ai")        { c->setProperty ("accion", "estado"); c->setProperty ("con_notas", ! a.hasProperty ("con_notas") || (bool) a["con_notas"]); }
        else if (tool == "cambiar_ajustes")    { c->setProperty ("accion", "ajustes"); copy ("ajustes"); }
        else if (tool == "generar_en_plugin")  { c->setProperty ("accion", "generar"); copy ("ajustes"); copy ("usar_ia"); }
        else if (tool == "enviar_variaciones") { c->setProperty ("accion", "variaciones"); copy ("variaciones"); copy ("ajustes");
                                                 c->setProperty ("reemplazar", ! a.hasProperty ("reemplazar") || (bool) a["reemplazar"]); }
        else if (tool == "variaciones_de_melodia") { c->setProperty ("accion", "melodia"); for (auto* k : { "archivo", "notas", "pasos_por_compas", "nombre", "opciones", "ajustes" }) copy (k); }
        else if (tool == "elegir_variacion")   { c->setProperty ("accion", "elegir"); copy ("indice"); }
        else if (tool == "guardar_midis")      { c->setProperty ("accion", "guardar"); copy ("carpeta"); }
        else return {};
        return cmd;
    }

    juce::String httpResponse (int code, const juce::String& reason, const juce::String& body, const juce::String& type = "application/json")
    {
        const auto bytes = body.toUTF8();
        juce::String r;
        r << "HTTP/1.1 " << code << " " << reason << "\r\n"
          << "Content-Type: " << type << "; charset=utf-8\r\n"
          << "Content-Length: " << (int) bytes.sizeInBytes() - 1 << "\r\n"
          << "Connection: close\r\n\r\n";
        return r + body;
    }
}

McpServer::McpServer (std::function<juce::var (const juce::var&)> h)
    : juce::Thread ("Rhythm AI MCP"), handler (std::move (h)), alive (std::make_shared<std::atomic<bool>> (true))
{
}

McpServer::~McpServer()
{
    alive->store (false);
    stop();
}

void McpServer::start()
{
    if (! isThreadRunning()) startThread();
}

void McpServer::stop()
{
    signalThreadShouldExit();
    {
        const juce::ScopedLock sl (pendingLock);
        if (pending != nullptr) pending->signal();
    }
    if (listener != nullptr) listener->close();
    stopThread (4000);
    listening = false;
}

juce::String McpServer::statusText() const
{
    return listening.load() ? U ("Conexión con Claude activa en 127.0.0.1:") + juce::String (kPort)
                            : U ("Conexión con Claude apagada: otro Rhythm AI abierto ya la atiende (solo puede uno a la vez).");
}

void McpServer::run()
{
    listener = std::make_unique<juce::StreamingSocket>();
    // Otro Rhythm AI abierto puede tener ya el puerto: se reintenta de vez en cuando por si se cierra.
    while (! threadShouldExit() && ! listener->createListener (kPort, "127.0.0.1"))
    {
        listening = false;
        listener = std::make_unique<juce::StreamingSocket>();
        wait (3000);
    }
    listening = ! threadShouldExit();
    while (! threadShouldExit())
    {
        std::unique_ptr<juce::StreamingSocket> client (listener->waitForNextConnection());
        if (client == nullptr || threadShouldExit()) continue;
        serve (*client);
    }
    listening = false;
}

void McpServer::serve (juce::StreamingSocket& s)
{
    // Cabeceras.
    juce::MemoryBlock data;
    int headerEnd = -1;
    char buf[4096];
    while (headerEnd < 0 && data.getSize() < 65536)
    {
        if (s.waitUntilReady (true, 5000) != 1) return;
        const int n = s.read (buf, (int) sizeof (buf), false);
        if (n <= 0) return;
        data.append (buf, (size_t) n);
        const auto text = data.toString();
        headerEnd = text.indexOf ("\r\n\r\n");
    }
    if (headerEnd < 0) return;
    const auto head = juce::String::createStringFromData (data.getData(), headerEnd);
    auto lines = juce::StringArray::fromLines (head);
    const auto requestLine = lines[0];
    const auto method = requestLine.upToFirstOccurrenceOf (" ", false, false);
    const auto path = requestLine.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
    int contentLength = 0;
    juce::String origin;
    for (int i = 1; i < lines.size(); ++i)
    {
        const auto name = lines[i].upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
        const auto value = lines[i].fromFirstOccurrenceOf (":", false, false).trim();
        if (name == "content-length") contentLength = value.getIntValue();
        if (name == "origin") origin = value;
    }

    auto send = [&s] (const juce::String& response)
    {
        const auto utf8 = response.toUTF8();
        s.write (utf8.getAddress(), (int) utf8.sizeInBytes() - 1);
    };

    // Solo programas del propio PC; una página web (lleva Origin) no puede mandar órdenes.
    if (origin.isNotEmpty()) { send (httpResponse (403, "Forbidden", "{}")); return; }
    if (! path.startsWith ("/mcp")) { send (httpResponse (404, "Not Found", "{}")); return; }
    if (method != "POST") { send (httpResponse (405, "Method Not Allowed", "{}")); return; }
    if (contentLength <= 0 || contentLength > 8 * 1024 * 1024) { send (httpResponse (400, "Bad Request", "{}")); return; }

    // Cuerpo.
    const size_t bodyStart = (size_t) headerEnd + 4;
    juce::MemoryBlock body;
    if (data.getSize() > bodyStart) body.append ((const char*) data.getData() + bodyStart, data.getSize() - bodyStart);
    while ((int) body.getSize() < contentLength)
    {
        if (s.waitUntilReady (true, 5000) != 1) return;
        const int n = s.read (buf, (int) juce::jmin ((int) sizeof (buf), contentLength - (int) body.getSize()), false);
        if (n <= 0) return;
        body.append (buf, (size_t) n);
    }

    const auto message = juce::JSON::parse (juce::String::fromUTF8 ((const char*) body.getData(), (int) body.getSize()));
    if (! message.isObject())
    {
        send (httpResponse (400, "Bad Request", juce::JSON::toString (rpcError ({}, -32700, "JSON no válido"), true)));
        return;
    }
    const auto reply = dispatch (message);
    if (reply.isVoid()) send (httpResponse (202, "Accepted", ""));
    else send (httpResponse (200, "OK", juce::JSON::toString (reply, true)));
}

juce::var McpServer::dispatch (const juce::var& msg)
{
    const auto id = msg["id"];
    const auto method = msg["method"].toString();
    const bool isRequest = msg.hasProperty ("id") && ! id.isVoid();

    if (method.startsWith ("notifications/") || ! isRequest) return {};
    if (method == "initialize")
    {
        auto* r = new juce::DynamicObject();
        const auto asked = msg["params"]["protocolVersion"].toString();
        r->setProperty ("protocolVersion", asked.isNotEmpty() ? asked : juce::String ("2025-06-18"));
        auto* caps = new juce::DynamicObject();
        caps->setProperty ("tools", juce::var (new juce::DynamicObject()));
        r->setProperty ("capabilities", juce::var (caps));
        auto* info = new juce::DynamicObject();
        info->setProperty ("name", "rhythm-ai");
        info->setProperty ("version", "1.1.0");
        r->setProperty ("serverInfo", juce::var (info));
        r->setProperty ("instructions", serverInstructions());
        return rpcResult (id, juce::var (r));
    }
    if (method == "ping") return rpcResult (id, juce::var (new juce::DynamicObject()));
    if (method == "tools/list") return rpcResult (id, toolList());
    if (method != "tools/call") return rpcError (id, -32601, "Método no soportado: " + method);

    const auto tool = msg["params"]["name"].toString();
    const auto cmd = commandFor (tool, msg["params"]["arguments"]);
    if (cmd.isVoid()) return rpcResult (id, textResult (U ("Herramienta desconocida: ") + tool, true));

    // La orden se ejecuta en el hilo de mensajes del plugin (donde vive todo lo demás).
    auto done = std::make_shared<juce::WaitableEvent>();
    auto reply = std::make_shared<juce::var>();
    auto aliveFlag = alive;
    auto run = handler;
    {
        const juce::ScopedLock sl (pendingLock);
        pending = done;
    }
    juce::MessageManager::callAsync ([done, reply, aliveFlag, run, cmd]
    {
        if (aliveFlag->load() && run) *reply = run (cmd);
        done->signal();
    });
    const bool finished = done->wait (20000);
    {
        const juce::ScopedLock sl (pendingLock);
        pending = nullptr;
    }
    if (! finished || ! reply->isObject())
        return rpcResult (id, textResult (U ("Rhythm AI no respondió a tiempo. Vuelve a intentarlo."), true));
    const bool ok = (bool) reply->getProperty ("ok", true);
    return rpcResult (id, textResult (juce::JSON::toString (*reply, false), ! ok));
}

juce::var McpServer::toolList()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("tools", juce::JSON::parse (juce::String::fromUTF8 (kToolsJsonA) + juce::String::fromUTF8 (kToolsJsonB)));
    return juce::var (o);
}

juce::String McpServer::serverInstructions()
{
    return U ("Controla el plugin Rhythm AI abierto en FL Studio. Lee primero estado_rhythm_ai; luego genera o envía variaciones MIDI. "
              "El usuario las escucha en el plugin y arrastra cada pista a su canal de FL. Responde en español.");
}

juce::String McpServer::claudeCodeCommand()
{
    return "claude mcp add --transport http rhythm-ai http://127.0.0.1:" + juce::String (kPort) + "/mcp";
}

juce::File McpServer::bridgeFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("RhythmAI").getChildFile ("mcp");
}

namespace
{
    // Puente stdio → HTTP para Claude Desktop. Solo ASCII: PowerShell 5.1 lee los .ps1 sin BOM como ANSI.
    const char* const kBridgeScript = R"ps1(# Rhythm AI: puente entre Claude Desktop (stdio) y el plugin (HTTP en 127.0.0.1).
# Lo instala el boton "Conectar con Claude" del plugin. No hace falta tocarlo.
$utf8 = New-Object System.Text.UTF8Encoding $false
$url = 'http://127.0.0.1:@@PORT@@/mcp'
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$in = New-Object System.IO.StreamReader ([Console]::OpenStandardInput(), $utf8)
$out = New-Object System.IO.StreamWriter ([Console]::OpenStandardOutput(), $utf8)
$out.AutoFlush = $true
function Reply($idJson, $resultJson) { $out.WriteLine('{"jsonrpc":"2.0","id":' + $idJson + ',"result":' + $resultJson + '}') }
while ($true) {
  $line = $in.ReadLine()
  if ($null -eq $line) { break }
  if ($line.Trim().Length -eq 0) { continue }
  try {
    $wc = New-Object System.Net.WebClient
    $wc.Proxy = $null
    $wc.Encoding = $utf8
    $wc.Headers['Content-Type'] = 'application/json'
    $wc.Headers['Accept'] = 'application/json, text/event-stream'
    $answer = $wc.UploadString($url, 'POST', $line)
    if ($answer -and $answer.Trim().Length -gt 0) { $out.WriteLine($answer.Trim()) }
    continue
  } catch { }
  # Plugin cerrado: respuestas propias para que Claude no de el servidor por roto.
  try { $msg = $line | ConvertFrom-Json } catch { continue }
  if ($null -eq $msg.id) { continue }
  $idJson = ConvertTo-Json $msg.id -Compress
  switch ($msg.method) {
    'initialize' {
      $v = '2025-06-18'
      if ($msg.params -and $msg.params.protocolVersion) { $v = [string]$msg.params.protocolVersion }
      Reply $idJson ([IO.File]::ReadAllText((Join-Path $dir 'inicio.json'), $utf8).Replace('@@VERSION@@', $v))
    }
    'tools/list' { Reply $idJson ([IO.File]::ReadAllText((Join-Path $dir 'herramientas.json'), $utf8)) }
    'tools/call' { Reply $idJson '{"content":[{"type":"text","text":"Rhythm AI no está abierto. Cárgalo en un canal de FL Studio y vuelve a intentarlo."}],"isError":true}' }
    default { Reply $idJson '{}' }
  }
}
)ps1";

    bool addToClaudeConfig (const juce::File& config, const juce::var& entry, juce::String& report)
    {
        juce::var root;
        if (config.existsAsFile())
        {
            const auto text = config.loadFileAsString();
            root = text.trim().isEmpty() ? juce::var (new juce::DynamicObject()) : juce::JSON::parse (text);
            if (! root.isObject())
            {
                report << U ("No toco ") << config.getFullPathName() << U (": no es JSON válido. Revísalo y vuelve a pulsar.\n");
                return false;
            }
            config.copyFileTo (config.getSiblingFile (config.getFileName() + ".antes-de-rhythm-ai"));
        }
        else
        {
            config.getParentDirectory().createDirectory();
            root = juce::var (new juce::DynamicObject());
        }
        auto servers = root["mcpServers"];
        if (! servers.isObject())
        {
            servers = juce::var (new juce::DynamicObject());
            root.getDynamicObject()->setProperty ("mcpServers", servers);
        }
        servers.getDynamicObject()->setProperty ("rhythm-ai", entry);
        if (! config.replaceWithText (juce::JSON::toString (root, false)))
        {
            report << U ("No se pudo escribir ") << config.getFullPathName() << "\n";
            return false;
        }
        report << U ("Añadido a ") << config.getFullPathName() << "\n";
        return true;
    }
}

bool McpServer::installForClaudeDesktop (juce::String& report)
{
   #if JUCE_WINDOWS
    auto dir = bridgeFolder();
    dir.createDirectory();
    auto script = dir.getChildFile ("rhythm-ai-mcp.ps1");
    const bool wrote = script.replaceWithText (juce::String (kBridgeScript).replace ("@@PORT@@", juce::String (kPort)))
                    && dir.getChildFile ("herramientas.json").replaceWithText (juce::JSON::toString (toolList(), true))
                    && dir.getChildFile ("inicio.json").replaceWithText (
                           U ("{\"protocolVersion\":\"@@VERSION@@\",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"rhythm-ai\",\"version\":\"1.1.0\"},\"instructions\":")
                           + juce::JSON::toString (serverInstructions()) + "}");
    if (! wrote)
    {
        report << U ("No se pudo escribir el puente en ") << dir.getFullPathName() << "\n";
        return false;
    }

    auto* e = new juce::DynamicObject();
    juce::var entry (e);
    e->setProperty ("command", "powershell.exe");
    e->setProperty ("args", juce::StringArray { "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script.getFullPathName() });

    // Instalación normal y la de la Microsoft Store (guarda la configuración en otra carpeta).
    juce::Array<juce::File> configs { juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                          .getChildFile ("Claude").getChildFile ("claude_desktop_config.json") };
    juce::File packages (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", "") + "\\Packages");
    if (packages.isDirectory())
        for (auto& p : packages.findChildFiles (juce::File::findDirectories, false, "Claude_*"))
            configs.add (p.getChildFile ("LocalCache").getChildFile ("Roaming").getChildFile ("Claude").getChildFile ("claude_desktop_config.json"));

    bool any = false;
    for (auto& c : configs) any |= addToClaudeConfig (c, entry, report);
    if (any) report << U ("Cierra Claude Desktop del todo (también desde la bandeja, junto al reloj) y vuelve a abrirlo. "
                          "En el chat, el botón de herramientas mostrará \"rhythm-ai\".");
    return any;
   #else
    report << U ("La instalación automática es para Claude Desktop en Windows. Con Claude Code usa: ") << claudeCodeCommand();
    return false;
   #endif
}
