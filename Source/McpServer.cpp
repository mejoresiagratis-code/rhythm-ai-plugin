#include "McpServer.h"
#include "Identity.h"
#include "Text.h"
#include "BinaryData.h"
#include <thread>

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "dev"   // pruebas (sin el envoltorio del plugin)
#endif

namespace
{

    // Herramientas de la v1.0.23 (control completo del plugin).

    // Versiones de MCP que entiende el servidor (HTTP sin sesión, solo herramientas): de la más nueva a la más vieja.
    const juce::StringArray& supportedVersions()
    {
        static const juce::StringArray v { "2026-07-28", "2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05" };
        return v;
    }

    juce::String negotiateVersion (const juce::String& asked)
    {
        return supportedVersions().contains (asked) ? asked : supportedVersions()[0];
    }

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

    // Registro de herramientas por tabla (#27): Resources/mcp/herramientas.json, dentro del plugin.
    // Cada entrada lleva lo que ve Claude (name, description, inputSchema) y cómo se convierte en
    // una orden del plugin (hilo, accion, argumentos, por_defecto, copiar_como).
    struct ToolTable
    {
        juce::var tools;                              // lista para tools/list (sin las claves internas)
        std::map<juce::String, juce::var> entries;    // nombre → entrada completa
    };

    juce::var expand (const juce::var& v, const juce::var& common)
    {
        if (v.isString() && v.toString().startsWith ("@")) return common[juce::Identifier (v.toString().substring (1))];
        if (auto* a = v.getArray())
        {
            juce::Array<juce::var> out;
            for (auto& x : *a) out.add (expand (x, common));
            return out;
        }
        if (auto* o = v.getDynamicObject())
        {
            auto* c = new juce::DynamicObject();
            for (auto& p : o->getProperties()) c->setProperty (p.name, expand (p.value, common));
            return juce::var (c);
        }
        return v;
    }

    const ToolTable& toolTable()
    {
        static const ToolTable table = []
        {
            ToolTable t;
            juce::var doc;
            for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
                if (juce::String (BinaryData::originalFilenames[i]) == "herramientas.json")
                {
                    int size = 0;
                    if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                        doc = juce::JSON::parse (juce::String::fromUTF8 (data, size));
                }
            jassert (doc.isObject());
            juce::Array<juce::var> list;
            if (auto* a = doc["herramientas"].getArray())
                for (auto& e : *a)
                {
                    const auto full = expand (e, doc["comunes"]);
                    t.entries[full["name"].toString()] = full;
                    auto* visible = new juce::DynamicObject();
                    for (auto* k : { "name", "description", "inputSchema" }) visible->setProperty (k, full[k]);
                    list.add (juce::var (visible));
                }
            t.tools = list;
            return t;
        }();
        return table;
    }

    // De la llamada a una herramienta a la orden que entiende el plugin (según la tabla).
    juce::var commandFor (const juce::String& tool, const juce::var& a)
    {
        const auto& entries = toolTable().entries;
        const auto it = entries.find (tool);
        if (it == entries.end() || it->second["hilo"].toString() != "plugin") return {};
        const auto& e = it->second;
        auto* c = new juce::DynamicObject();
        juce::var cmd (c);
        const auto args = e["argumentos"];
        if (args.toString() == "todos")
        {
            if (auto* src = a.getDynamicObject())
                for (auto& prop : src->getProperties()) c->setProperty (prop.name, prop.value);
        }
        else if (auto* list = args.getArray())
            for (auto& k : *list)
                if (a.hasProperty (juce::Identifier (k.toString()))) c->setProperty (juce::Identifier (k.toString()), a[juce::Identifier (k.toString())]);
        if (auto* defs = e["por_defecto"].getDynamicObject())
            for (auto& d : defs->getProperties())
                if (! c->hasProperty (d.name)) c->setProperty (d.name, d.value);
        if (auto* ren = e["copiar_como"].getDynamicObject())
            for (auto& r : ren->getProperties()) c->setProperty (juce::Identifier (r.value.toString()), a[r.name]);
        c->setProperty ("accion", e["accion"]);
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

void McpServer::wakeAll()
{
    const juce::ScopedLock sl (pendingLock);
    for (auto& e : pending) e->signal();
}

void McpServer::start()
{
    if (! isThreadRunning()) startThread();
}

void McpServer::stop()
{
    signalThreadShouldExit();
    wakeAll();
    if (listener != nullptr) listener->close();
    stopThread (10000);   // las conexiones abiertas tienen hasta 5 s para terminar
    listening = false;
}

juce::String McpServer::statusText() const
{
    if (! listening.load())
        return U ("Servidor para Claude apagado: los ") + juce::String (kLastPort - kFirstPort + 1)
             + U (" puertos están ocupados (¿demasiados Rhythm AI abiertos?). Se reintenta solo.");
    return U ("Servidor activo en 127.0.0.1:") + juce::String (port.load()) + U (" como \"") + getInstanceName() + "\""
         + (isPrimary() ? U (" (principal: Claude entra por aquí)") : U (" (Claude llega a través del principal)"));
}

void McpServer::setInstanceName (const juce::String& custom) { const juce::ScopedLock sl (infoLock); customName = custom.trim(); }
void McpServer::setHostName (const juce::String& channel)    { const juce::ScopedLock sl (infoLock); hostName = channel.trim(); }
juce::String McpServer::getCustomName() const                { const juce::ScopedLock sl (infoLock); return customName; }

juce::String McpServer::getInstanceName() const
{
    const juce::ScopedLock sl (infoLock);
    if (customName.isNotEmpty()) return customName;
    if (hostName.isNotEmpty()) return hostName;
    const int p = port.load();
    return "Rhythm AI " + juce::String (p >= kFirstPort ? p - kFirstPort + 1 : 1);
}

McpServer::Activity McpServer::getActivity() const
{
    const juce::ScopedLock sl (infoLock);
    return activity;
}

juce::var McpServer::activityToVar (const Activity& a)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("cliente", a.client);
    o->setProperty ("cliente_ms", a.clientTime.toMilliseconds());
    o->setProperty ("contacto_ms", a.lastContact.toMilliseconds());
    o->setProperty ("herramienta", a.tool);
    o->setProperty ("herramienta_ms", a.toolTime.toMilliseconds());
    o->setProperty ("llamadas", a.calls);
    return juce::var (o);
}

juce::var McpServer::infoVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("nombre", getInstanceName());
    o->setProperty ("puerto", port.load());
    o->setProperty ("principal", isPrimary());
    o->setProperty ("version", JucePlugin_VersionString);
    o->setProperty ("actividad", activityToVar (getActivity()));
    return juce::var (o);
}

juce::var McpServer::infoRequest()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("jsonrpc", "2.0");
    o->setProperty ("id", 1);
    o->setProperty ("method", "rhythm/info");
    return juce::var (o);
}

juce::var McpServer::postLocal (int toPort, const juce::var& message, int timeoutMs)
{
    juce::StreamingSocket s;
    if (! s.connect ("127.0.0.1", toPort, juce::jmin (timeoutMs, 1000))) return {};
    const auto body = juce::JSON::toString (message, true);
    const auto bodyUtf8 = body.toUTF8();
    const int bodyLen = (int) bodyUtf8.sizeInBytes() - 1;
    juce::String head;
    head << "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: " << bodyLen
         << "\r\nConnection: close\r\n\r\n";
    const auto headUtf8 = head.toUTF8();
    if (s.write (headUtf8.getAddress(), (int) headUtf8.sizeInBytes() - 1) < 0 || s.write (bodyUtf8.getAddress(), bodyLen) < 0) return {};

    juce::MemoryBlock data;
    char buf[4096];
    const auto deadline = juce::Time::currentTimeMillis() + timeoutMs;
    for (;;)
    {
        const auto left = deadline - juce::Time::currentTimeMillis();
        if (left <= 0) return {};
        const int ready = s.waitUntilReady (true, (int) left);
        if (ready == 0) return {};
        if (ready < 0) break;
        const int n = s.read (buf, (int) sizeof (buf), false);
        if (n <= 0) break;
        data.append (buf, (size_t) n);
    }
    const auto text = juce::String::fromUTF8 ((const char*) data.getData(), (int) data.getSize());
    const int split = text.indexOf ("\r\n\r\n");
    if (split < 0 || ! text.startsWith ("HTTP/1.1 200")) return {};
    return juce::JSON::parse (text.substring (split + 4));
}

juce::Array<juce::var> McpServer::findInstances (int timeoutMs, int skipPort)
{
    // Todos los puertos a la vez: en Windows, llamar a un puerto cerrado de 127.0.0.1 tarda lo que el
    // plazo entero, y en serie eran varios segundos (#27: ninguna respuesta de más de 1 s).
    std::vector<juce::var> results ((size_t) (kLastPort - kFirstPort + 1));
    std::vector<std::thread> probes;
    for (int p = kFirstPort; p <= kLastPort; ++p)
        if (p != skipPort)
            probes.emplace_back ([p, timeoutMs, &results] { results[(size_t) (p - kFirstPort)] = postLocal (p, infoRequest(), timeoutMs); });
    for (auto& t : probes) t.join();
    juce::Array<juce::var> found;
    for (auto& r : results)
        if (r["result"].isObject()) found.add (r["result"]);
    return found;
}

juce::var McpServer::forward (const juce::var& message, const juce::String& target)
{
    for (int p = kFirstPort; p <= kLastPort; ++p)
    {
        if (p == port.load()) continue;
        const auto info = postLocal (p, infoRequest(), 800);
        if (! info["result"].isObject() || ! info["result"]["nombre"].toString().equalsIgnoreCase (target)) continue;
        // Marca de reenviado: el destino no lo vuelve a reenviar aunque el nombre no le cuadre.
        auto copy = juce::JSON::parse (juce::JSON::toString (message, true));
        if (auto* params = copy["params"].getDynamicObject()) params->setProperty ("_reenviado", true);
        const auto reply = postLocal (p, copy, 25000);
        if (reply.isObject()) return reply;
        return rpcResult (message["id"], textResult (U ("El Rhythm AI \"") + target + U ("\" no respondió a tiempo."), true));
    }
    juce::StringArray names;
    names.add (getInstanceName());
    for (auto& i : findInstances (600, port.load())) names.add (i["nombre"].toString());
    return rpcResult (message["id"], textResult (U ("No hay ningún Rhythm AI abierto llamado \"") + target + U ("\". Abiertos: ")
                                                 + names.joinIntoString (", "), true));
}

void McpServer::run()
{
    refreshBridgeIfInstalled();
    // Cada Rhythm AI abierto toma el primer puerto libre del rango; si están todos, se reintenta.
    for (;;)
    {
        if (threadShouldExit()) return;
        bool bound = false;
        for (int p = kFirstPort; p <= kLastPort && ! bound; ++p)
        {
            listener = std::make_unique<juce::StreamingSocket>();
            if (listener->createListener (p, "127.0.0.1")) { port = p; bound = true; }
        }
        if (bound) break;
        listening = false;
        wait (3000);
    }
    listening = ! threadShouldExit();
    // Varias conexiones a la vez (#27, F7): cada una en un hilo del grupo. Así una orden que espera
    // (a FL o al plugin) no deja en cola a los demás clientes (Claude Desktop, Claude Code, otra instancia).
    juce::ThreadPool pool (juce::ThreadPoolOptions{}.withThreadName ("Rhythm AI MCP").withNumberOfThreads (kConnections));
    while (! threadShouldExit())
    {
        std::shared_ptr<juce::StreamingSocket> client (listener->waitForNextConnection());
        if (client == nullptr || threadShouldExit()) continue;
        if (pool.getNumJobs() >= kConnections * 4)
        {
            // Demasiadas a la vez (no debería pasar en un PC): se contesta ocupado en vez de encolar sin fin.
            const auto busy = httpResponse (503, "Service Unavailable", "{}");
            client->write (busy.toRawUTF8(), (int) busy.getNumBytesAsUTF8());
            continue;
        }
        pool.addJob ([this, client] { serve (*client); });
    }
    wakeAll();
    pool.removeAllJobs (true, 8000);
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
    if (message.isArray())
    {
        // F4: MCP 2025-06-18 quitó los lotes JSON-RPC: error -32600 (petición no válida).
        send (httpResponse (200, "OK", juce::JSON::toString (rpcError ({}, -32600, U ("Los lotes JSON-RPC no se admiten: manda un mensaje cada vez")), true)));
        return;
    }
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

    {
        const juce::ScopedLock sl (infoLock);
        if (method != "rhythm/info") activity.lastContact = juce::Time::getCurrentTime();
        if (method == "initialize")
        {
            const auto ci = msg["params"]["clientInfo"];
            activity.client = (ci["name"].toString() + " " + ci["version"].toString()).trim();
            if (activity.client.isEmpty()) activity.client = "cliente MCP";
            activity.clientTime = juce::Time::getCurrentTime();
        }
    }
    if (method.startsWith ("notifications/") || ! isRequest) return {};
    if (method == "rhythm/info") return rpcResult (id, infoVar());
    if (method == "initialize")
    {
        auto* r = new juce::DynamicObject();
        // F3: se contesta con una versión que este servidor soporta (la pedida si está en la lista,
        // si no la más nueva); el cliente decide si sigue.
        r->setProperty ("protocolVersion", negotiateVersion (msg["params"]["protocolVersion"].toString()));
        auto* caps = new juce::DynamicObject();
        caps->setProperty ("tools", juce::var (new juce::DynamicObject()));
        r->setProperty ("capabilities", juce::var (caps));
        auto* info = new juce::DynamicObject();
        info->setProperty ("name", rai::kMcpName);
        info->setProperty ("version", JucePlugin_VersionString);
        r->setProperty ("serverInfo", juce::var (info));
        r->setProperty ("instructions", serverInstructions());
        return rpcResult (id, juce::var (r));
    }
    if (method == "ping") return rpcResult (id, juce::var (new juce::DynamicObject()));
    if (method == "tools/list") return rpcResult (id, toolList());
    if (method != "tools/call") return rpcError (id, -32601, "Método no soportado: " + method);

    const auto tool = msg["params"]["name"].toString();
    const auto args = msg["params"]["arguments"];
    {
        const juce::ScopedLock sl (infoLock);
        activity.tool = tool;
        activity.toolTime = juce::Time::getCurrentTime();
        ++activity.calls;
    }
    if (tool == "instancias")
    {
        auto* r = new juce::DynamicObject();
        r->setProperty ("ok", true);
        r->setProperty ("esta", getInstanceName());
        auto list = findInstances (600, port.load());   // este hilo atiende la petición: no puede preguntarse a sí mismo
        list.insert (0, infoVar());
        r->setProperty ("instancias", list);
        return rpcResult (id, textResult (juce::JSON::toString (juce::var (r), true), false));
    }
    // ¿Es para otro Rhythm AI abierto? Se le reenvía (una sola vez).
    const auto target = args["instancia"].toString().trim();
    if (target.isNotEmpty() && ! target.equalsIgnoreCase (getInstanceName()) && ! (bool) msg["params"].getProperty ("_reenviado", false))
        return forward (msg, target);
    DirectHandler directCopy;
    {
        const juce::ScopedLock sl (infoLock);
        directCopy = direct;
    }
    if (directCopy)
    {
        const auto reply = directCopy (tool, args);
        if (reply.isObject())
            return rpcResult (id, textResult (juce::JSON::toString (reply, true), ! (bool) reply.getProperty ("ok", true)));
    }
    const auto cmd = commandFor (tool, args);
    if (cmd.isVoid()) return rpcResult (id, textResult (U ("Herramienta desconocida: ") + tool, true));

    // La orden se ejecuta en el hilo de mensajes del plugin (donde vive todo lo demás).
    auto done = std::make_shared<juce::WaitableEvent>();
    auto reply = std::make_shared<juce::var>();
    auto aliveFlag = alive;
    auto run = handler;
    {
        const juce::ScopedLock sl (pendingLock);
        pending.push_back (done);
    }
    juce::MessageManager::callAsync ([done, reply, aliveFlag, run, cmd]
    {
        if (aliveFlag->load() && run) *reply = run (cmd);
        done->signal();
    });
    const bool finished = done->wait (20000);
    {
        const juce::ScopedLock sl (pendingLock);
        pending.erase (std::remove (pending.begin(), pending.end(), done), pending.end());
    }
    if (! finished || ! reply->isObject())
        return rpcResult (id, textResult (U ("Rhythm AI no respondió a tiempo. Vuelve a intentarlo."), true));
    const bool ok = (bool) reply->getProperty ("ok", true);
    return rpcResult (id, textResult (juce::JSON::toString (*reply, true), ! ok));
}

juce::var McpServer::toolList()
{
    auto* o = new juce::DynamicObject();
    // Copia profunda: se le añade "instancia" sin tocar la tabla.
    auto tools = juce::JSON::parse (juce::JSON::toString (toolTable().tools, true));
    if (auto* list = tools.getArray())
        // Todas aceptan "instancia" para elegir el Rhythm AI cuando hay varios abiertos.
        for (auto& t : *list)
        {
            if (t["name"].toString() == "instancias") continue;
            if (auto* props = t["inputSchema"]["properties"].getDynamicObject())
            {
                auto* inst = new juce::DynamicObject();
                inst->setProperty ("type", "string");
                inst->setProperty ("description", U ("Nombre del Rhythm AI (ver herramienta instancias). Vacío = el primero abierto."));
                props->setProperty ("instancia", juce::var (inst));
            }
        }
    o->setProperty ("tools", tools);
    return juce::var (o);
}

juce::String McpServer::serverInstructions()
{
    return U ("Controla el plugin Rhythm AI abierto en FL Studio. Lee primero estado_rhythm_ai; luego genera o envía variaciones MIDI. "
              "El usuario las escucha en el plugin y arrastra cada pista a su canal de FL. Para cambiar opciones de una pista usa "
              "describir_opciones y ajustes_de_pista; para retocar notas, editar_notas. Si hay varios Rhythm AI abiertos (instancias), "
              "pasa \"instancia\" con su nombre. Si estado_rhythm_ai trae peticion_pendiente (lo que el usuario escribió en la Descripción), "
              "atiéndela primero con peticion_pendiente. Responde en español.");
}

juce::String McpServer::claudeCodeCommand()
{
    return "claude mcp add --transport http " + juce::String (rai::kMcpName) + " http://127.0.0.1:" + juce::String (kPort) + "/mcp";
}

juce::File McpServer::bridgeFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (rai::kDataFolder).getChildFile ("mcp");
}

namespace
{
    // Puente stdio → HTTP para Claude Desktop. Solo ASCII: PowerShell 5.1 lee los .ps1 sin BOM como ANSI.
    const char* const kBridgeScript = R"ps1(# Rhythm AI: puente entre Claude Desktop (stdio) y el plugin (HTTP en 127.0.0.1).
# Lo instala el boton "Conectar con Claude" del plugin. No hace falta tocarlo.
$utf8 = New-Object System.Text.UTF8Encoding $false
# puente v3: prueba los puertos de Rhythm AI en orden (varias instancias abiertas)
$ports = @(@@PORTS@@)
$last = $ports[0]
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$in = New-Object System.IO.StreamReader ([Console]::OpenStandardInput(), $utf8)
$out = New-Object System.IO.StreamWriter ([Console]::OpenStandardOutput(), $utf8)
$out.AutoFlush = $true
function Reply($idJson, $resultJson) { $out.WriteLine('{"jsonrpc":"2.0","id":' + $idJson + ',"result":' + $resultJson + '}') }
while ($true) {
  $line = $in.ReadLine()
  if ($null -eq $line) { break }
  if ($line.Trim().Length -eq 0) { continue }
  $sent = $false
  foreach ($p in (@($last) + $ports)) {
    try {
      $wc = New-Object System.Net.WebClient
      $wc.Proxy = $null
      $wc.Encoding = $utf8
      $wc.Headers['Content-Type'] = 'application/json'
      $wc.Headers['Accept'] = 'application/json, text/event-stream'
      $answer = $wc.UploadString("http://127.0.0.1:$p/mcp", 'POST', $line)
      $last = $p
      $sent = $true
      if ($answer -and $answer.Trim().Length -gt 0) { $out.WriteLine($answer.Trim()) }
      break
    } catch [System.Net.WebException] {
      # Solo se prueba otro puerto si en este no hay nadie; si hubo respuesta de error, no se repite la orden.
      if ($_.Exception.Status -ne [System.Net.WebExceptionStatus]::ConnectFailure) {
        # F8: el plugin contesto con un error HTTP (JSON roto, 4xx...). Se pasa su respuesta a Claude
        # o, si no trae nada, un error JSON-RPC con el mismo id: Claude nunca se queda esperando.
        $sent = $true
        $body = ''
        try { $r = $_.Exception.Response; if ($r) { $sr = New-Object System.IO.StreamReader ($r.GetResponseStream(), $utf8); $body = $sr.ReadToEnd().Trim() } } catch { }
        $idJson = 'null'
        try { $m = $line | ConvertFrom-Json; if ($null -ne $m.id) { $idJson = ConvertTo-Json $m.id -Compress } else { $idJson = '' } } catch { }
        if ($body.StartsWith('{') -and $body.Contains('"jsonrpc"')) { $out.WriteLine($body) }
        elseif ($idJson -ne '') { $out.WriteLine('{"jsonrpc":"2.0","id":' + $idJson + ',"error":{"code":-32603,"message":"Rhythm AI respondio con un error: ' + ($_.Exception.Message -replace '["\\]', "'") + '"}}') }
        break
      }
    } catch { break }
  }
  if ($sent) { continue }
  # Plugin cerrado: respuestas propias para que Claude no de el servidor por roto.
  try { $msg = $line | ConvertFrom-Json } catch { continue }
  if ($null -eq $msg.id) { continue }
  $idJson = ConvertTo-Json $msg.id -Compress
  switch ($msg.method) {
    'initialize' {
      $v = '2026-07-28'
      if ($msg.params -and $msg.params.protocolVersion -and (@('2026-07-28','2025-11-25','2025-06-18','2025-03-26','2024-11-05') -contains [string]$msg.params.protocolVersion)) { $v = [string]$msg.params.protocolVersion }
      Reply $idJson ([IO.File]::ReadAllText((Join-Path $dir 'inicio.json'), $utf8).Replace('@@VERSION@@', $v))
    }
    'tools/list' { Reply $idJson ([IO.File]::ReadAllText((Join-Path $dir 'herramientas.json'), $utf8)) }
    'tools/call' { Reply $idJson '{"content":[{"type":"text","text":"Rhythm AI no esta abierto. Cargalo en un canal de FL Studio y vuelve a intentarlo."}],"isError":true}' }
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
            config.copyFileTo (config.getSiblingFile (config.getFileName() + ".antes-de-" + juce::String (rai::kMcpName)));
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
        servers.getDynamicObject()->setProperty (rai::kMcpName, entry);
        if (! config.replaceWithText (juce::JSON::toString (root, false)))
        {
            report << U ("No se pudo escribir ") << config.getFullPathName() << "\n";
            return false;
        }
        report << U ("Añadido a ") << config.getFullPathName() << "\n";
        return true;
    }
}

namespace
{
    // Instalación normal de Claude Desktop y la de la Microsoft Store (guarda la configuración en otra carpeta).
    juce::Array<juce::File> claudeConfigFiles()
    {
        juce::Array<juce::File> configs { juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                              .getChildFile ("Claude").getChildFile ("claude_desktop_config.json") };
        juce::File packages (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", "") + "\\Packages");
        if (packages.isDirectory())
            for (auto& p : packages.findChildFiles (juce::File::findDirectories, false, "Claude_*"))
                configs.add (p.getChildFile ("LocalCache").getChildFile ("Roaming").getChildFile ("Claude").getChildFile ("claude_desktop_config.json"));
        return configs;
    }

    juce::String portList()
    {
        juce::StringArray ports;
        for (int p = McpServer::kFirstPort; p <= McpServer::kLastPort; ++p) ports.add (juce::String (p));
        return ports.joinIntoString (",");
    }

    bool writeBridge (const juce::File& dir)
    {
        dir.createDirectory();
        return dir.getChildFile (rai::kMcpScript).replaceWithText (juce::String (kBridgeScript).replace ("@@PORTS@@", portList()))
            && dir.getChildFile ("herramientas.json").replaceWithText (juce::JSON::toString (McpServer::toolList(), true))
            && dir.getChildFile ("inicio.json").replaceWithText (
                   U ("{\"protocolVersion\":\"@@VERSION@@\",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"rhythm-ai\",\"version\":\"") + juce::String (JucePlugin_VersionString) + U ("\"},\"instructions\":")
                   + juce::JSON::toString (McpServer::serverInstructions()) + "}");
    }
}

void McpServer::refreshBridgeIfInstalled()
{
    // Si ya se instaló, el puente y la lista de herramientas se ponen al día con esta versión del plugin.
    const auto dir = bridgeFolder();
    const auto script = dir.getChildFile (rai::kMcpScript);
    if (! script.existsAsFile()) return;
    const auto tools = dir.getChildFile ("herramientas.json");
    if (script.loadFileAsString().contains ("puente v3") && tools.loadFileAsString().contains ("\"fl_estado\"")) return;
    writeBridge (dir);
}

McpServer::ConfigCheck McpServer::checkClaudeDesktop()
{
    ConfigCheck r;
   #if JUCE_WINDOWS
    const auto script = bridgeFolder().getChildFile (rai::kMcpScript);
    juce::StringArray found;
    bool anyConfig = false;
    for (auto& c : claudeConfigFiles())
    {
        if (! c.existsAsFile()) continue;
        anyConfig = true;
        const auto root = juce::JSON::parse (c.loadFileAsString());
        const auto entry = root["mcpServers"][rai::kMcpName];
        if (! entry.isObject()) continue;
        r.configured = true;
        found.add (c.getFullPathName());
        if (auto* args = entry["args"].getArray())
            for (auto& a : *args)
                if (juce::File::isAbsolutePath (a.toString()) && juce::File (a.toString()) == script) r.bridgeOk = script.existsAsFile();
    }
    if (! anyConfig)
        r.detail = U ("No encuentro Claude Desktop en este PC (ni su configuración). Instálalo y pulsa Conectar.");
    else if (! r.configured)
        r.detail = U ("Claude Desktop está instalado, pero Rhythm AI no está en su configuración. Pulsa Conectar.");
    else if (! r.bridgeOk)
        r.detail = U ("Rhythm AI está en la configuración, pero falta el puente o apunta a otra ruta. Pulsa Conectar otra vez.");
    else
        r.detail = U ("Configurado en ") + found.joinIntoString (", ");
   #else
    r.detail = U ("La comprobación automática es para Claude Desktop en Windows. Con Claude Code: ") + claudeCodeCommand();
   #endif
    return r;
}

bool McpServer::installForClaudeDesktop (juce::String& report)
{
   #if JUCE_WINDOWS
    auto dir = bridgeFolder();
    auto script = dir.getChildFile (rai::kMcpScript);
    if (! writeBridge (dir))
    {
        report << U ("No se pudo escribir el puente en ") << dir.getFullPathName() << "\n";
        return false;
    }

    auto* e = new juce::DynamicObject();
    juce::var entry (e);
    e->setProperty ("command", "powershell.exe");
    e->setProperty ("args", juce::StringArray { "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script.getFullPathName() });

    bool any = false;
    for (auto& c : claudeConfigFiles()) any |= addToClaudeConfig (c, entry, report);
    if (any) report << U ("Cierra Claude Desktop del todo (también desde la bandeja, junto al reloj) y vuelve a abrirlo. "
                          "En el chat, el botón de herramientas mostrará \"rhythm-ai\".");
    return any;
   #else
    report << U ("La instalación automática es para Claude Desktop en Windows. Con Claude Code usa: ") << claudeCodeCommand();
    return false;
   #endif
}
