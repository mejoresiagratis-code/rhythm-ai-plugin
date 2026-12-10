#include "FlLink.h"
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
    if (output == nullptr)
    {
        // Como flbridge.ps1: abrir y cerrar con winmm en cada envío (desde un hilo propio).
        lines.add ("JUCE no pudo dejar abierta la salida '" + outName + "'. " + juce::String (raiWinmmProbe (outName.toStdString())));
       #if JUCE_WINDOWS
        winmmOut = true;
        winmm.port = outName;
        winmm.startThread();
        lines.add ("Se usa winmm (abrir y cerrar en cada orden) para '" + outName + "'.");
       #else
        lines.add ("NO: no se pudo abrir la salida '" + outName + "'");
       #endif
    }
    input = juce::MidiInput::openDevice (inId, this);
    if (input == nullptr)
        lines.add ("NO: no se pudo abrir la entrada '" + inName + juce::String::fromUTF8 ("' (¿ocupada por otro programa?)"));
    else
        input->start();

    if (isOpen())
    {
        lines.add ("Abiertos: salida '" + outName + "' y entrada '" + inName + "'. Cliente " + juce::String (client));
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
    if (input != nullptr)
        input->stop();
    if (winmm.isThreadRunning())
    {
        winmm.signalThreadShouldExit();
        winmm.wake.signal();
        winmm.stopThread (2000);
    }
    winmmOut = false;
    std::map<int, Pending> old;
    {
        const juce::ScopedLock sl (lock);
        input.reset();
        output.reset();
        old.swap (pending);
    }
    for (auto& p : old)
    {
        Reply r;
        r.text = "puertos cerrados";
        if (p.second.cb) p.second.cb (r);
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

void FlLink::sendRaw (const juce::MemoryBlock& body)
{
    if (winmmOut)
    {
        // SysEx completo (F0 ... F7) para winmm.
        juce::MemoryBlock full;
        const juce::uint8 f0 = 0xF0, f7 = 0xF7;
        full.append (&f0, 1);
        full.append (body.getData(), body.getSize());
        full.append (&f7, 1);
        winmm.push (std::move (full));
        return;
    }
    const juce::ScopedLock sl (lock);
    if (output != nullptr)
        output->sendMessageNow (juce::MidiMessage::createSysExMessage (body.getData(), (int) body.getSize()));
}

void FlLink::WinmmSender::push (juce::MemoryBlock mb)
{
    {
        const juce::ScopedLock sl (qlock);
        queue.push_back (std::move (mb));
    }
    wake.signal();
}

void FlLink::WinmmSender::run()
{
    while (! threadShouldExit())
    {
        wake.wait (500);
        std::vector<juce::MemoryBlock> batch;
        {
            const juce::ScopedLock sl (qlock);
            batch.swap (queue);
        }
        for (auto& mb : batch)
        {
            std::string err;
            if (! raiWinmmSendSysex (port.toStdString(), (const unsigned char*) mb.getData(), mb.getSize(), err))
            {
                const juce::ScopedLock sl (qlock);
                lastError = juce::String (err);
            }
        }
    }
}

void FlLink::send (const juce::String& command, Callback cb, int timeoutMs)
{
    sendInternal (command, std::move (cb), timeoutMs, false);
}

void FlLink::sendInternal (const juce::String& command, Callback cb, int timeoutMs, bool retried)
{
    if (! isOpen())
    {
        Reply r;
        r.text = "puertos sin abrir";
        if (cb) cb (r);
        return;
    }
    int id;
    {
        const juce::ScopedLock sl (lock);
        id = nextId;
        nextId = (nextId + 1) & 0x7F;
        if (pending.count (id) != 0)
        {
            // Más de 128 órdenes sin respuesta: se da la vieja por perdida.
            auto old = std::move (pending[id]);
            pending.erase (id);
            Reply r;
            r.text = "sustituida por una orden nueva";
            if (old.cb) juce::MessageManager::callAsync ([cb2 = old.cb, r] { cb2 (r); });
        }
        Pending p;
        p.cb = std::move (cb);
        p.start = juce::Time::getMillisecondCounterHiRes();
        p.timeoutMs = timeoutMs;
        p.command = command;
        p.retried = retried;
        pending[id] = std::move (p);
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
            self->sendInternal (command, cb, timeoutMs, true);
        }, timeoutMs, true);
        return;
    }
    if (cb) cb (r);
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
        if (winmmOut)
        {
            const juce::ScopedLock sl (winmm.qlock);
            werr = winmm.lastError;
        }
        r.text = (werr.isNotEmpty() ? "winmm: " + werr + ". " : juce::String()) + juce::String::fromUTF8 ("sin respuesta de FL (¿'Claude Bridge v2' en Input RX, TX en Output con el mismo número, y RX de salida en otro número?)");
        if (e.second) e.second (r);
    }
}
