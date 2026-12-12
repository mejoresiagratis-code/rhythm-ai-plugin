#include "FlProject.h"
#include "Text.h"

juce::String FlProject::stateId (State s)
{
    switch (s)
    {
        case State::Disconnected:    return "desconectado";
        case State::NoScript:        return "sin_script";
        case State::Busy:            return "ocupado";
        case State::Ready:           return "listo";
        case State::ReadyNoPyscript: return "listo_sin_pyscript";
    }
    return "desconectado";
}

juce::String FlProject::stateText (State s)
{
    switch (s)
    {
        case State::Disconnected:    return U ("Sin conectar con FL");
        case State::NoScript:        return U ("FL no responde: ¿está \"Claude Bridge v2\" en la entrada FLStudioMCP RX?");
        case State::Busy:            return U ("Hablando con FL...");
        case State::Ready:           return U ("Conectado con FL");
        case State::ReadyNoPyscript: return U ("Conectado con FL (lectura; el script del piano roll aún no está instalado)");
    }
    return {};
}

FlProject::FlProject() = default;

FlProject::~FlProject()
{
    stopTimer();
    flLink.close();
}

juce::File FlProject::pyscriptFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Image-Line").getChildFile ("FL Studio").getChildFile ("Settings")
        .getChildFile ("Piano roll scripts").getChildFile ("Rhythm AI");
}

FlProject::State FlProject::getState() const
{
    const juce::ScopedLock sl (lock);
    if (state == State::Ready || state == State::ReadyNoPyscript)
        if (flLink.isBusy()) return State::Busy;
    return state;
}

juce::String FlProject::getDetail() const
{
    const juce::ScopedLock sl (lock);
    return detail;
}

void FlProject::setState (State s, const juce::String& d)
{
    bool changed;
    {
        const juce::ScopedLock sl (lock);
        changed = state != s || detail != d;
        state = s;
        detail = d;
    }
    if (! changed) return;
    juce::WeakReference<FlProject> weak (this);
    juce::MessageManager::callAsync ([weak] { if (auto* self = weak.get()) if (self->onChange) self->onChange(); });
}

void FlProject::connect()
{
    const auto report = flLink.open();
    if (! flLink.isOpen())
    {
        setState (State::Disconnected, report.fromLastOccurrenceOf ("\n", false, false));
        return;
    }
    const auto token = FlLink::ensureTokenFile();
    if (token.isNotEmpty()) flLink.setToken (token);
    juce::WeakReference<FlProject> weak (this);
    flLink.hello ([weak] (const FlLink::Reply& r)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        if (! r.ok && ! r.text.containsIgnoreCase ("emparejado"))
        {
            self->setState (State::NoScript, r.text);
            return;
        }
        self->check();
    });
}

void FlProject::disconnect()
{
    flLink.close();
    setState (State::Disconnected, {});
}

void FlProject::startTestMode (std::function<void (const juce::MemoryBlock&)> sink, int timeoutMs)
{
    defaultTimeout = timeoutMs;
    flLink.startTestMode (std::move (sink));
    setState (State::NoScript, "FL de prueba");
}

void FlProject::check()
{
    if (! flLink.isOpen()) { setState (State::Disconnected, {}); return; }
    if (checking) return;
    checking = true;
    juce::WeakReference<FlProject> weak (this);
    flLink.send ("version", [weak] (const FlLink::Reply& r)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        self->checking = false;
        if (! r.ok) { self->setState (State::NoScript, r.text); return; }
        const bool pyscript = pyscriptFolder().isDirectory() && ! pyscriptFolder().findChildFiles (juce::File::findFiles, false, "*.pyscript").isEmpty();
        self->setState (pyscript ? State::Ready : State::ReadyNoPyscript, r.text);
    }, defaultTimeout);
}

void FlProject::setWatching (bool on)
{
    if (on) { check(); startTimer (3000); }
    else stopTimer();
}

void FlProject::timerCallback()
{
    if (flLink.isOpen() && ! flLink.isBusy()) check();
}

juce::String FlProject::bridgeCommand (const juce::String& what)
{
    if (what == "estado") return "dump state";
    if (what == "canales") return "dump channels";
    if (what == "mixer") return "dump mixer";
    if (what == "patrones") return "dump patterns";
    return {};
}

juce::var FlProject::parse (const juce::String& what, const juce::String& text)
{
    // Filas "campo|campo|clave=valor|..." (bridge/device_ClaudeBridge2.py, _dump).
    auto value = [] (const juce::String& v) -> juce::var
    {
        if (v == "True") return true;
        if (v == "False") return false;
        if (v.containsOnly ("-0123456789.") && v.containsAnyOf ("0123456789"))
            return v.containsChar ('.') ? juce::var (v.getDoubleValue()) : juce::var (v.getIntValue());
        return v;
    };
    juce::Array<juce::var> rows;
    for (auto& line : juce::StringArray::fromLines (text))
    {
        if (line.trim().isEmpty()) continue;
        const auto f = juce::StringArray::fromTokens (line, "|", "");
        auto* o = new juce::DynamicObject();
        int plain = 0;
        static const char* const names[][3] = { { "indice", "nombre", "tipo" }, { "indice", "nombre", "" }, { "indice", "nombre", "" } };
        const int kind = what == "canales" ? 0 : what == "mixer" ? 1 : 2;
        for (auto& field : f)
        {
            if (field.containsChar ('='))
            {
                // "canales" es una lista ("0,9", "1" o "-"): siempre texto, para que no cambie de tipo.
                const auto key = field.upToFirstOccurrenceOf ("=", false, false);
                const auto raw = field.fromFirstOccurrenceOf ("=", false, false);
                o->setProperty (key, key == "canales" ? juce::var (raw) : value (raw));
            }
            else if (what != "estado" && plain < 3 && juce::String (names[kind][plain]).isNotEmpty())
            {
                // indice es número; nombre y tipo siempre texto (un canal puede llamarse "808").
                const auto v = plain == 0 ? value (field) : juce::var (field);
                o->setProperty (names[kind][plain], v);
                ++plain;
            }
        }
        if (what == "estado") return juce::var (o);
        rows.add (juce::var (o));
    }
    return rows;
}

void FlProject::read (const juce::String& what, ReadCallback cb, int timeoutMs)
{
    const auto command = bridgeCommand (what);
    if (command.isEmpty()) { if (cb) cb (false, {}, U ("no sé leer \"") + what + "\" (estado, canales, mixer, patrones)"); return; }
    // Leer es una petición del usuario (botón o Claude): si no hay conexión, se intenta una vez.
    // Nunca se conecta solo al cargar el plugin, porque FL puede estar abriendo el proyecto (ADR 0008).
    if (! flLink.isOpen()) connect();
    if (! flLink.isOpen()) { if (cb) cb (false, {}, stateText (State::Disconnected) + (getDetail().isNotEmpty() ? ": " + getDetail() : juce::String())); return; }
    juce::WeakReference<FlProject> weak (this);
    flLink.send (command, [weak, what, cb] (const FlLink::Reply& r)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        if (! r.ok)
        {
            if (r.timeout) self->setState (State::NoScript, r.text);
            if (cb) cb (false, {}, r.text);
            return;
        }
        const auto data = parse (what, r.text);
        {
            const juce::ScopedLock sl (self->lock);
            self->cache[what] = data;
        }
        if (cb) cb (true, data, {});
    }, timeoutMs);
}

juce::var FlProject::readBlocking (const juce::String& what, int timeoutMs)
{
    jassert (! juce::MessageManager::getInstance()->isThisTheMessageThread());   // ADR 0003
    struct Result { juce::WaitableEvent done; bool ok = false; juce::var data; juce::String error; };
    auto res = std::make_shared<Result>();
    juce::WeakReference<FlProject> weak (this);
    // La orden se manda desde el hilo de mensajes (como todas): este hilo solo espera.
    juce::MessageManager::callAsync ([weak, what, res, timeoutMs]
    {
        auto* self = weak.get();
        if (self == nullptr) { res->error = "plugin cerrado"; res->done.signal(); return; }
        self->read (what, [res] (bool ok, const juce::var& data, const juce::String& error)
        {
            res->ok = ok; res->data = data; res->error = error;
            res->done.signal();
        }, timeoutMs);
    });
    auto* o = new juce::DynamicObject();
    if (! res->done.wait (timeoutMs + 1000))
    {
        o->setProperty ("ok", false);
        o->setProperty ("error", U ("FL no respondió a tiempo"));
    }
    else
    {
        o->setProperty ("ok", res->ok);
        if (res->ok) o->setProperty (what, res->data);
        else o->setProperty ("error", res->error);
    }
    o->setProperty ("fl", stateId (getState()));
    return juce::var (o);
}

juce::var FlProject::lastRead (const juce::String& what) const
{
    const juce::ScopedLock sl (lock);
    auto it = cache.find (what);
    return it != cache.end() ? it->second : juce::var();
}
