#include "FlLink.h"
#include "Identity.h"
#include "WinMidi.h"

namespace
{
    const juce::uint8 hdr2[] = { 0x7D, 0x43, 0x32 }; // tras F0
    constexpr juce::uint8 kindAsk = 'Q', kindMore = 'M';
}

FlLink::FlLink()
{
    client = 1 + juce::Random::getSystemRandom().nextInt (126);
    nextId = juce::Random::getSystemRandom().nextInt (127);
}

FlLink::~FlLink()
{
    timeoutTimer.stopTimer();
    close();
}

juce::File FlLink::dataDir()
{
    // Compartida con el kit de la Fase 0 (y con Rhythm AI 1 si algún día lo usa): el bridge de FL
    // empareja un solo token por sesión, así que todos los clientes usan el mismo.
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("RhythmAI").getChildFile ("fl");
}

juce::String FlLink::readTokenFile()
{
    auto f = dataDir().getChildFile ("token.txt");
    return f.existsAsFile() ? f.loadFileAsString().trim() : juce::String();
}

juce::String FlLink::ensureTokenFile()
{
    auto existing = readTokenFile();
    if (existing.length() == 8 && existing.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"))
        return existing;
    const char* chars = "abcdefghijkmnpqrstuvwxyz23456789";
    juce::String tok;
    auto& rnd = juce::Random::getSystemRandom();
    for (int i = 0; i < 8; ++i)
        tok += juce::String::charToString ((juce::juce_wchar) (juce::uint8) chars[rnd.nextInt (32)]);
    auto dir = dataDir();
    if (! dir.createDirectory().wasOk() || ! dir.getChildFile ("token.txt").replaceWithText (tok))
        return {};
    return tok;
}

juce::File FlLink::defaultBridgeScript()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Image-Line").getChildFile ("FL Studio").getChildFile ("Settings")
        .getChildFile ("Hardware").getChildFile ("ClaudeBridge2").getChildFile ("device_ClaudeBridge2.py");
}

juce::String FlLink::writeTokenIntoScript (const juce::File& script, const juce::String& token)
{
    if (! script.existsAsFile())
        return "no existe " + script.getFullPathName();
    if (token.length() != 8)
        return "token sin 8 caracteres";
    juce::StringArray lines;
    lines.addLines (script.loadFileAsString());
    int found = 0;
    for (auto& l : lines)
        if (l.startsWith ("TOKEN_FIJO ="))
        {
            l = "TOKEN_FIJO = \"" + token + "\"";
            ++found;
        }
    if (found != 1)
        return juce::String::fromUTF8 ("el script no tiene una línea TOKEN_FIJO (¿es el bridge 2.0-fase0.5 o más nuevo?)");
    auto backup = script.withFileExtension (".py.bak");
    script.copyFileTo (backup);
    if (! script.replaceWithText (lines.joinIntoString ("\n") + "\n", false, false, "\n"))
        return "no se pudo escribir " + script.getFullPathName();
    return {};
}

static juce::String findDevice (const juce::Array<juce::MidiDeviceInfo>& list, const juce::String& name, juce::String& found)
{
    for (auto& d : list)
        if (d.name.equalsIgnoreCase (name)) { found = d.name; return d.identifier; }
    for (auto& d : list)
        if (d.name.containsIgnoreCase (name)) { found = d.name; return d.identifier; }
    return {};
}

juce::String FlLink::open (const juce::String& toFl, const juce::String& fromFl)
{
    close();
    juce::String outName, inName;
    auto outs = juce::MidiOutput::getAvailableDevices();
    auto ins = juce::MidiInput::getAvailableDevices();
    auto outId = findDevice (outs, toFl, outName);
    auto inId = findDevice (ins, fromFl, inName);

    juce::StringArray lines;
    juce::StringArray outNames, inNames;
    for (auto& d : outs) outNames.add (d.name);
    for (auto& d : ins) inNames.add (d.name);
    lines.add ("Salidas MIDI: " + outNames.joinIntoString (", "));
    lines.add ("Entradas MIDI: " + inNames.joinIntoString (", "));

    if (outId.isEmpty()) { lines.add ("NO: no hay salida '" + toFl + "'"); return lines.joinIntoString ("\n"); }
    if (inId.isEmpty()) { lines.add ("NO: no hay entrada '" + fromFl + "'"); return lines.joinIntoString ("\n"); }

    output = juce::MidiOutput::openDevice (outId);
    input = juce::MidiInput::openDevice (inId, this);
    if (output == nullptr || input == nullptr)
    {
        // Dentro de FL, Windows no deja abrir un puerto que FL ya tiene abierto (RX como salida):
        // ni con JUCE ni con winmm. Un programa aparte sí puede (como flbridge.ps1).
        if (output == nullptr)
            lines.add ("JUCE no pudo abrir la salida '" + outName + "'. " + juce::String (raiWinmmProbe (outName.toStdString())));
        if (input == nullptr)
            lines.add ("JUCE no pudo abrir la entrada '" + inName + "'.");
        output.reset();
        input.reset();
        lines.add (startHelper (outName, inName));
    }
    else
    {
        input->start();
    }

    if (isOpen())
    {
        lines.add (juce::String (helperReady ? "Abiertos por el puente MIDI" : "Abiertos") + ": salida '" + outName + "' y entrada '" + inName + "'. Cliente " + juce::String (client));
        timeoutTimer.startTimer (250);
    }
    else
    {
        close();
    }
    return lines.joinIntoString ("\n");
}

void FlLink::close()
{
    testSink = nullptr;
    if (input != nullptr)
        input->stop();
    stopHelper();
    std::map<int, Pending> old;
    std::deque<Queued> oldQueue;
    {
        const juce::ScopedLock sl (lock);
        input.reset();
        output.reset();
        old.swap (pending);
        oldQueue.swap (queue);
        busy = false;
    }
    for (auto& p : old)
    {
        Reply r;
        r.text = "puertos cerrados";
        if (p.second.cb) p.second.cb (r);
    }
    for (auto& q : oldQueue)
    {
        Reply r;
        r.text = "puertos cerrados";
        if (q.cb) q.cb (r);
    }
}

juce::String FlLink::escape (const juce::String& s)
{
    juce::String out;
    for (auto c : s)
    {
        if (c == '\\') out << "\\\\";
        else if (c < 0x80) out << juce::String::charToString (c);
        else if (c <= 0xFFFF) out << "\\u" << juce::String::toHexString ((int) c).paddedLeft ('0', 4);
        else out << "\\U" << juce::String::toHexString ((int) c).paddedLeft ('0', 8);
    }
    return out;
}

juce::String FlLink::unescape (const juce::String& s)
{
    juce::String out;
    const int n = s.length();
    for (int i = 0; i < n; ++i)
    {
        auto c = s[i];
        if (c == '\\' && i + 1 < n)
        {
            auto d = s[i + 1];
            if (d == '\\') { out << "\\"; ++i; continue; }
            if (d == 'u' && i + 6 <= n && s.substring (i + 2, i + 6).containsOnly ("0123456789abcdefABCDEF"))
            {
                out << juce::String::charToString ((juce::juce_wchar) s.substring (i + 2, i + 6).getHexValue32());
                i += 5; continue;
            }
            if (d == 'U' && i + 10 <= n && s.substring (i + 2, i + 10).containsOnly ("0123456789abcdefABCDEF"))
            {
                out << juce::String::charToString ((juce::juce_wchar) s.substring (i + 2, i + 10).getHexValue32());
                i += 9; continue;
            }
        }
        out << juce::String::charToString (c);
    }
    return out;
}

juce::MemoryBlock FlLink::encodeRequest (int clientByte, int id, char kind, const juce::String& tok, const juce::String& text)
{
    juce::MemoryBlock mb;
    mb.append (hdr2, sizeof (hdr2));
    juce::uint8 head[] = { (juce::uint8) (clientByte & 0x7F), (juce::uint8) (id & 0x7F), (juce::uint8) kind };
    mb.append (head, sizeof (head));
    auto payload = tok.substring (0, 8).paddedRight ('-', 8);
    if (kind == kindAsk)
        payload << " " << escape (text);
    auto utf8 = payload.toStdString();
    for (auto ch : utf8)
    {
        auto b = (juce::uint8) (ch & 0x7F);
        mb.append (&b, 1);
    }
    return mb;
}

void FlLink::startTestMode (std::function<void (const juce::MemoryBlock&)> sink)
{
    close();
    testSink = std::move (sink);
    timeoutTimer.startTimer (50);
}

void FlLink::injectForTest (const juce::MemoryBlock& body)
{
    handleIncomingMidiMessage (nullptr, juce::MidiMessage::createSysExMessage (body.getData(), (int) body.getSize()));
}

juce::MemoryBlock FlLink::encodeReply (int clientByte, int id, char kind, const juce::String& text)
{
    juce::MemoryBlock mb;
    mb.append (hdr2, sizeof (hdr2));
    juce::uint8 head[] = { (juce::uint8) (clientByte & 0x7F), (juce::uint8) (id & 0x7F), (juce::uint8) kind };
    mb.append (head, sizeof (head));
    for (auto ch : escape (text).toStdString())
    {
        auto b = (juce::uint8) (ch & 0x7F);
        mb.append (&b, 1);
    }
    return mb;
}

bool FlLink::decodeRequest (const juce::MemoryBlock& body, int& clientByte, int& id, char& kind, juce::String& tok, juce::String& text)
{
    auto* d = (const juce::uint8*) body.getData();
    const int n = (int) body.getSize();
    if (n < 6 || d[0] != hdr2[0] || d[1] != hdr2[1] || d[2] != hdr2[2]) return false;
    clientByte = d[3]; id = d[4]; kind = (char) d[5];
    const juce::String payload (juce::CharPointer_ASCII ((const char*) d + 6), (size_t) (n - 6));
    tok = payload.substring (0, 8);
    text = unescape (payload.substring (9));
    return true;
}

void FlLink::sendRaw (const juce::MemoryBlock& body)
{
    if (testSink != nullptr) { testSink (body); return; }
    if (helperReady)
    {
        // SysEx completo (F0 ... F7) en hexadecimal para RAIPuenteMidi.exe.
        juce::String line ("S F0");
        line << juce::String::toHexString (body.getData(), (int) body.getSize(), 0).toUpperCase() << "F7";
        helperWrite (line);
        return;
    }
    const juce::ScopedLock sl (lock);
    if (output != nullptr)
        output->sendMessageNow (juce::MidiMessage::createSysExMessage (body.getData(), (int) body.getSize()));
}

juce::File FlLink::helperExe()
{
    // En un plugin, currentApplicationFile es el propio .vst3 (la DLL).
    auto dll = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
    auto f = dll.getSiblingFile ("RAIPuenteMidi.exe");
    if (f.existsAsFile())
        return f;
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile (rai::kDataFolder).getChildFile ("fase0").getChildFile ("RAIPuenteMidi.exe");
}

juce::String FlLink::startHelper (const juce::String& outName, const juce::String& inName)
{
   #if JUCE_WINDOWS
    stopHelper();
    auto exe = helperExe();
    if (! exe.existsAsFile())
        return "NO: falta RAIPuenteMidi.exe junto al plugin (" + exe.getFullPathName() + ")";

    helperListen = std::make_unique<juce::StreamingSocket>();
    if (! helperListen->createListener (0, "127.0.0.1"))
    {
        helperListen.reset();
        return "NO: el puente MIDI no pudo abrir un socket local";
    }
    juce::StringArray args { exe.getFullPathName(), juce::String (helperListen->getBoundPort()), outName, inName };
    if (! helperProc.start (args, 0))
    {
        helperListen.reset();
        return "NO: no se pudo arrancar " + exe.getFullPathName();
    }
    // Esperar a que se conecte (no depende de FL, así que no lo cuelga).
    std::unique_ptr<juce::StreamingSocket> conn;
    for (int i = 0; i < 30 && conn == nullptr; ++i)
    {
        if (helperListen->waitUntilReady (true, 100) == 1)
            conn.reset (helperListen->waitForNextConnection());
        if (! helperProc.isRunning())
            break;
    }
    if (conn == nullptr)
    {
        stopHelper();
        return "NO: el puente MIDI no se conectó (" + exe.getFileName() + ")";
    }
    helperConn = std::move (conn);
    {
        const juce::ScopedLock sl (helperInfoLock);
        helperInfo.clear();
        helperLastError.clear();
    }
    helperReader.startThread();
    // Esperar su primer aviso: "I LISTO ..." o los errores al abrir los puertos.
    juce::StringArray got;
    for (int i = 0; i < 30; ++i)
    {
        juce::Thread::sleep (100);
        const juce::ScopedLock sl (helperInfoLock);
        if (helperInfo.size() > 0 && (helperInfo.joinIntoString ("\n").contains ("LISTO") || ! helperLastError.isEmpty()))
        {
            juce::Thread::sleep (50);
            got = helperInfo;
            break;
        }
    }
    if (got.isEmpty())
    {
        const juce::ScopedLock sl (helperInfoLock);
        got = helperInfo;
    }
    const bool listo = got.joinIntoString ("\n").contains ("LISTO");
    juce::String text = "Puente MIDI (" + exe.getFileName() + "): " + (got.isEmpty() ? juce::String ("sin respuesta") : got.joinIntoString (" | "));
    if (! listo)
    {
        stopHelper();
        return "NO: " + text;
    }
    helperReady = true;
    return text;
   #else
    juce::ignoreUnused (outName, inName);
    return "NO: el puente MIDI solo existe en Windows";
   #endif
}

void FlLink::stopHelper()
{
    helperReady = false;
    if (helperReader.isThreadRunning())
        helperReader.signalThreadShouldExit();
    {
        const juce::ScopedLock sl (helperWriteLock);
        if (helperConn != nullptr)
            helperConn->close();
    }
    if (helperListen != nullptr)
        helperListen->close();
    helperReader.stopThread (2000);
    {
        const juce::ScopedLock sl (helperWriteLock);
        helperConn.reset();
    }
    helperListen.reset();
    if (helperProc.isRunning())
    {
        // Al cerrarse el socket sale solo; si no, se termina.
        if (! helperProc.waitForProcessToFinish (1500))
            helperProc.kill();
    }
}

void FlLink::helperWrite (const juce::String& line)
{
    const juce::ScopedLock sl (helperWriteLock);
    if (helperConn == nullptr)
        return;
    auto s = line + "\n";
    auto utf8 = s.toRawUTF8();
    const int total = (int) s.getNumBytesAsUTF8();
    int done = 0;
    while (done < total)
    {
        const int n = helperConn->write (utf8 + done, total - done);
        if (n <= 0)
        {
            const juce::ScopedLock sl2 (helperInfoLock);
            helperLastError = "no se pudo escribir al puente MIDI";
            return;
        }
        done += n;
    }
}

void FlLink::HelperReader::run()
{
    juce::MemoryBlock acc;
    char buf[16384];
    while (! threadShouldExit())
    {
        juce::StreamingSocket* c = owner.helperConn.get();
        if (c == nullptr)
            break;
        const int ready = c->waitUntilReady (true, 200);
        if (ready < 0)
            break;
        if (ready == 0)
            continue;
        const int n = c->read (buf, (int) sizeof (buf), false);
        if (n <= 0)
            break;
        acc.append (buf, (size_t) n);
        for (;;)
        {
            auto* d = (const char*) acc.getData();
            const auto size = acc.getSize();
            size_t pos = 0;
            while (pos < size && d[pos] != '\n')
                ++pos;
            if (pos >= size)
                break;
            juce::String line (juce::CharPointer_UTF8 (d), juce::CharPointer_UTF8 (d + pos));
            acc.removeSection (0, pos + 1);
            owner.helperLine (line.trimEnd());
        }
    }
    if (! threadShouldExit())
    {
        owner.helperReady = false;
        const juce::ScopedLock sl (owner.helperInfoLock);
        owner.helperLastError = "el puente MIDI se cerró";
    }
}

void FlLink::helperLine (const juce::String& line)
{
    if (line.startsWith ("R "))
    {
        juce::MemoryBlock mb;
        mb.loadFromHexString (line.substring (2));
        auto* d = (const juce::uint8*) mb.getData();
        const int n = (int) mb.getSize();
        if (n >= 3 && d[0] == 0xF0 && d[n - 1] == 0xF7)
            handleIncomingMidiMessage (nullptr, juce::MidiMessage::createSysExMessage (d + 1, n - 2));
        return;
    }
    const juce::ScopedLock sl (helperInfoLock);
    if (line.startsWith ("E "))
        helperLastError = line.substring (2);
    if (helperInfo.size() < 50)
        helperInfo.add (line);
}

void FlLink::send (const juce::String& command, Callback cb, int timeoutMs)
{
    sendInternal (command, std::move (cb), timeoutMs, false);
}

void FlLink::sendInternal (const juce::String& command, Callback cb, int timeoutMs, bool retried, bool front)
{
    if (! isOpen())
    {
        Reply r;
        r.text = "puertos sin abrir";
        if (cb) cb (r);
        return;
    }
    {
        const juce::ScopedLock sl (lock);
        Queued q { command, std::move (cb), timeoutMs, retried };
        if (front) queue.push_front (std::move (q));
        else queue.push_back (std::move (q));
    }
    pump();
}

void FlLink::pump()
{
    int id;
    juce::String command;
    {
        const juce::ScopedLock sl (lock);
        if (busy || queue.empty() || ! isOpen())
            return;
        auto q = std::move (queue.front());
        queue.pop_front();
        busy = true;
        id = nextId;
        nextId = (nextId + 1) & 0x7F;
        pending.erase (id);
        Pending p;
        p.cb = std::move (q.cb);
        p.start = juce::Time::getMillisecondCounterHiRes(); // el plazo cuenta desde que se manda
        p.timeoutMs = q.timeoutMs;
        p.command = q.command;
        p.retried = q.retried;
        pending[id] = std::move (p);
        command = q.command;
    }
    sendRaw (encodeRequest (client, id, kindAsk, token, command));
}

void FlLink::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    // Hilo de MIDI: solo se copia, se pide el siguiente trozo y se pasa al hilo de mensajes.
    if (! m.isSysEx())
        return;
    auto* d = m.getSysExData();
    const int n = m.getSysExDataSize();
    if (n < 6 || d[0] != hdr2[0] || d[1] != hdr2[1] || d[2] != hdr2[2])
        return;
    const int cl = d[3], id = d[4];
    const char kind = (char) d[5];
    if (cl != client || (kind != 'O' && kind != 'E' && kind != 'P'))
        return; // otro cliente, o nuestra propia petición que vuelve
    juce::String text (juce::CharPointer_ASCII ((const char*) d + 6), (size_t) (n - 6));

    bool done = false;
    Reply r;
    {
        const juce::ScopedLock sl (lock);
        auto it = pending.find (id);
        if (it == pending.end())
            return; // respuesta tardía de algo ya caducado
        it->second.acc << text;
        it->second.chunks++;
        if (kind == 'P')
        {
            it->second.start = juce::Time::getMillisecondCounterHiRes();
        }
        else
        {
            done = true;
            r.ok = kind == 'O';
            r.text = unescape (it->second.acc);
            r.chunks = it->second.chunks;
            r.ms = juce::Time::getMillisecondCounterHiRes() - it->second.start;
        }
    }
    if (! done)
    {
        sendRaw (encodeRequest (client, id, kindMore, token, {}));
        return;
    }
    juce::WeakReference<FlLink> weak (this);
    juce::MessageManager::callAsync ([weak, id, r]
    {
        if (auto* self = weak.get())
            self->finish (id, r);
    });
}

void FlLink::finish (int id, Reply r)
{
    Callback cb;
    juce::String command;
    bool retried = true;
    int timeoutMs = 4000;
    {
        const juce::ScopedLock sl (lock);
        auto it = pending.find (id);
        if (it == pending.end())
            return;
        cb = std::move (it->second.cb);
        command = it->second.command;
        retried = it->second.retried;
        timeoutMs = it->second.timeoutMs;
        pending.erase (it);
        busy = false;
    }
    // FL reinició el script y olvidó el token: "hola" y repetir la orden una vez.
    if (! r.ok && autoHello && ! retried && command != "hola" && r.text.contains ("token incorrecto"))
    {
        juce::WeakReference<FlLink> weak (this);
        auto first = r;
        sendInternal ("hola", [weak, command, cb, timeoutMs, first] (const Reply& h)
        {
            auto* self = weak.get();
            if (self == nullptr || ! h.ok)
            {
                if (cb) cb (first);
                return;
            }
            self->sendInternal (command, cb, timeoutMs, true, true);
        }, timeoutMs, true, true);
        return;
    }
    if (cb) cb (r);
    pump();
}

void FlLink::checkTimeouts()
{
    std::vector<std::pair<int, Callback>> expired;
    {
        const juce::ScopedLock sl (lock);
        const double now = juce::Time::getMillisecondCounterHiRes();
        for (auto it = pending.begin(); it != pending.end();)
        {
            if (now - it->second.start > it->second.timeoutMs)
            {
                expired.emplace_back (it->first, std::move (it->second.cb));
                it = pending.erase (it);
                busy = false;
            }
            else
                ++it;
        }
    }
    for (auto& e : expired)
    {
        Reply r;
        r.timeout = true;
        juce::String werr;
        {
            const juce::ScopedLock sl (helperInfoLock);
            werr = helperLastError;
        }
        r.text = (werr.isNotEmpty() ? "puente MIDI: " + werr + ". " : juce::String()) + juce::String::fromUTF8 ("sin respuesta de FL (¿'Claude Bridge v2' en Input RX, TX en Output con el mismo número, y RX de salida en otro número?)");
        if (e.second) e.second (r);
    }
    pump();
}
