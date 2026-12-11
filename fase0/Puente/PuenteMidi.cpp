// RAIPuenteMidi.exe: programa auxiliar del plugin de prueba "RAI Fase 0".
//
// Por qué existe: el plugin corre dentro del proceso de FL. Si FL ya tiene abierto el puerto
// "FLStudioMCP RX" (como salida), Windows no deja abrirlo otra vez desde el mismo proceso
// (winmm: error 4, "ya se está usando"). flbridge.ps1 sí puede porque es otro proceso. Este
// programa hace lo mismo que flbridge.ps1, pero se queda abierto mientras viva el plugin:
//   - abre la salida hacia FL (RX) y la entrada desde FL (TX) con winmm;
//   - recibe del plugin, por un socket local (127.0.0.1), líneas "S <hex>" con SysEx completos
//     (F0 ... F7) y los manda a FL;
//   - cada SysEx que llega de FL lo manda al plugin como "R <hex>".
//   - "I <texto>" e "E <texto>" son avisos y errores para el registro del plugin.
// Se cierra solo cuando el plugin cierra el socket (o el proceso de FL termina).
//
// Uso: RAIPuenteMidi.exe <puerto_tcp> "<salida hacia FL>" "<entrada desde FL>"
// Solo Windows. Sin JUCE: winmm + winsock.

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")

namespace
{
    SOCKET sock = INVALID_SOCKET;
    CRITICAL_SECTION sendLock;   // escrituras en el socket
    CRITICAL_SECTION inLock;     // cola de buffers de entrada ya llenos
    HANDLE inEvent = nullptr;    // hay buffers de entrada que procesar
    HANDLE quitEvent = nullptr;  // el socket se cerró
    HMIDIOUT hOut = nullptr;
    HMIDIIN hIn = nullptr;

    constexpr int numBuffers = 8;
    constexpr DWORD bufferSize = 64 * 1024;
    MIDIHDR inHeaders[numBuffers];
    std::vector<char> inData[numBuffers];
    std::deque<MIDIHDR*> filled;

    std::string narrow (const wchar_t* w)
    {
        std::string s;
        for (; *w != 0; ++w)
            s += (*w < 0x80) ? (char) *w : '?';
        return s;
    }

    std::string lower (std::string s)
    {
        for (auto& c : s)
            if (c >= 'A' && c <= 'Z') c = (char) (c - 'A' + 'a');
        return s;
    }

    // Igual que el plugin: nombre exacto, o el primero que lo contenga.
    template <typename Caps, typename GetNum, typename GetCaps>
    int findDevice (const std::string& name, GetNum getNum, GetCaps getCaps)
    {
        const UINT n = getNum();
        int partial = -1;
        const auto want = lower (name);
        for (UINT i = 0; i < n; ++i)
        {
            Caps caps {};
            if (getCaps (i, &caps, sizeof (caps)) != MMSYSERR_NOERROR)
                continue;
            const auto pname = lower (narrow (caps.szPname));
            if (pname == want)
                return (int) i;
            if (partial < 0 && pname.find (want) != std::string::npos)
                partial = (int) i;
        }
        return partial;
    }

    std::string outErr (MMRESULT r)
    {
        char buf[256] = {};
        midiOutGetErrorTextA (r, buf, sizeof (buf));
        return "error " + std::to_string ((unsigned) r) + " (" + buf + ")";
    }

    std::string inErr (MMRESULT r)
    {
        char buf[256] = {};
        midiInGetErrorTextA (r, buf, sizeof (buf));
        return "error " + std::to_string ((unsigned) r) + " (" + buf + ")";
    }

    void sendLine (const std::string& line)
    {
        EnterCriticalSection (&sendLock);
        std::string s = line + "\n";
        const char* p = s.data();
        int left = (int) s.size();
        while (left > 0 && sock != INVALID_SOCKET)
        {
            const int n = send (sock, p, left, 0);
            if (n <= 0) break;
            p += n;
            left -= n;
        }
        LeaveCriticalSection (&sendLock);
    }

    const char* hexDigits = "0123456789ABCDEF";

    std::string toHex (const unsigned char* d, size_t n)
    {
        std::string s;
        s.reserve (n * 2);
        for (size_t i = 0; i < n; ++i)
        {
            s += hexDigits[d[i] >> 4];
            s += hexDigits[d[i] & 15];
        }
        return s;
    }

    int hexVal (char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    bool fromHex (const std::string& s, size_t start, std::vector<char>& out)
    {
        out.clear();
        for (size_t i = start; i + 1 < s.size(); i += 2)
        {
            const int a = hexVal (s[i]), b = hexVal (s[i + 1]);
            if (a < 0 || b < 0) return false;
            out.push_back ((char) ((a << 4) | b));
        }
        return ! out.empty();
    }

    void sendSysex (std::vector<char>& data)
    {
        if (hOut == nullptr) { sendLine ("E salida hacia FL sin abrir"); return; }
        MIDIHDR hdr {};
        hdr.lpData = data.data();
        hdr.dwBufferLength = (DWORD) data.size();
        MMRESULT r = midiOutPrepareHeader (hOut, &hdr, sizeof (hdr));
        if (r != MMSYSERR_NOERROR) { sendLine ("E midiOutPrepareHeader: " + outErr (r)); return; }
        r = midiOutLongMsg (hOut, &hdr, sizeof (hdr));
        if (r != MMSYSERR_NOERROR)
            sendLine ("E midiOutLongMsg: " + outErr (r));
        else
        {
            for (int i = 0; i < 2500 && (hdr.dwFlags & MHDR_DONE) == 0; ++i)
                Sleep (2);
            if ((hdr.dwFlags & MHDR_DONE) == 0)
                sendLine ("E midiOutLongMsg no terminó en 5 s");
        }
        midiOutUnprepareHeader (hOut, &hdr, sizeof (hdr));
    }

    void CALLBACK inCallback (HMIDIIN, UINT msg, DWORD_PTR, DWORD_PTR p1, DWORD_PTR)
    {
        // Hilo de winmm: aquí no se llama a funciones de midiIn; solo se encola.
        if (msg != MIM_LONGDATA && msg != MIM_LONGERROR)
            return;
        EnterCriticalSection (&inLock);
        filled.push_back (reinterpret_cast<MIDIHDR*> (p1));
        LeaveCriticalSection (&inLock);
        SetEvent (inEvent);
    }

    // Hilo que lee las órdenes del plugin.
    DWORD WINAPI readerThread (LPVOID)
    {
        std::string acc;
        std::vector<char> data;
        char buf[16384];
        for (;;)
        {
            const int n = recv (sock, buf, (int) sizeof (buf), 0);
            if (n <= 0) break;
            acc.append (buf, (size_t) n);
            size_t pos;
            while ((pos = acc.find ('\n')) != std::string::npos)
            {
                std::string line = acc.substr (0, pos);
                acc.erase (0, pos + 1);
                if (! line.empty() && line.back() == '\r') line.pop_back();
                if (line.size() > 2 && line[0] == 'S' && line[1] == ' ')
                {
                    if (fromHex (line, 2, data))
                        sendSysex (data);
                    else
                        sendLine ("E línea S con hex no válido");
                }
                else if (line == "PING")
                    sendLine ("I PONG");
            }
        }
        SetEvent (quitEvent);
        return 0;
    }
}

int WINAPI WinMain (HINSTANCE, HINSTANCE, LPSTR, int)
{
    if (__argc < 4)
        return 2;
    const int port = std::atoi (__argv[1]);
    const std::string outName = __argv[2];
    const std::string inName = __argv[3];

    WSADATA wsa;
    if (WSAStartup (MAKEWORD (2, 2), &wsa) != 0)
        return 3;
    sock = socket (AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET)
        return 4;
    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons ((u_short) port);
    addr.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
    if (connect (sock, (sockaddr*) &addr, sizeof (addr)) != 0)
        return 5;
    BOOL noDelay = TRUE;
    setsockopt (sock, IPPROTO_TCP, TCP_NODELAY, (const char*) &noDelay, sizeof (noDelay));

    InitializeCriticalSection (&sendLock);
    InitializeCriticalSection (&inLock);
    inEvent = CreateEventW (nullptr, FALSE, FALSE, nullptr);
    quitEvent = CreateEventW (nullptr, TRUE, FALSE, nullptr);

    bool ok = true;
    const int outId = findDevice<MIDIOUTCAPSW> (outName, midiOutGetNumDevs,
        [] (UINT i, MIDIOUTCAPSW* c, UINT s) { return midiOutGetDevCapsW (i, c, s); });
    if (outId < 0) { sendLine ("E no hay salida '" + outName + "'"); ok = false; }
    else
    {
        const MMRESULT r = midiOutOpen (&hOut, (UINT) outId, 0, 0, CALLBACK_NULL);
        if (r != MMSYSERR_NOERROR) { hOut = nullptr; sendLine ("E midiOutOpen('" + outName + "'): " + outErr (r)); ok = false; }
    }

    const int inId = findDevice<MIDIINCAPSW> (inName, midiInGetNumDevs,
        [] (UINT i, MIDIINCAPSW* c, UINT s) { return midiInGetDevCapsW (i, c, s); });
    if (inId < 0) { sendLine ("E no hay entrada '" + inName + "'"); ok = false; }
    else
    {
        MMRESULT r = midiInOpen (&hIn, (UINT) inId, (DWORD_PTR) &inCallback, 0, CALLBACK_FUNCTION);
        if (r != MMSYSERR_NOERROR) { hIn = nullptr; sendLine ("E midiInOpen('" + inName + "'): " + inErr (r)); ok = false; }
        else
        {
            for (int i = 0; i < numBuffers; ++i)
            {
                inData[i].assign (bufferSize, 0);
                inHeaders[i] = MIDIHDR {};
                inHeaders[i].lpData = inData[i].data();
                inHeaders[i].dwBufferLength = bufferSize;
                midiInPrepareHeader (hIn, &inHeaders[i], sizeof (MIDIHDR));
                midiInAddBuffer (hIn, &inHeaders[i], sizeof (MIDIHDR));
            }
            midiInStart (hIn);
        }
    }

    if (ok)
        sendLine ("I LISTO salida '" + outName + "', entrada '" + inName + "'");

    HANDLE reader = CreateThread (nullptr, 0, readerThread, nullptr, 0, nullptr);

    // Bucle principal: pasar al plugin lo que llega de FL. Un SysEx puede venir en varios
    // buffers si es más largo que uno; se junta hasta ver F7.
    std::vector<unsigned char> msg;
    HANDLE waits[2] = { inEvent, quitEvent };
    for (;;)
    {
        const DWORD w = WaitForMultipleObjects (2, waits, FALSE, INFINITE);
        if (w != WAIT_OBJECT_0)
            break;
        for (;;)
        {
            MIDIHDR* h = nullptr;
            EnterCriticalSection (&inLock);
            if (! filled.empty()) { h = filled.front(); filled.pop_front(); }
            LeaveCriticalSection (&inLock);
            if (h == nullptr) break;
            const auto* d = (const unsigned char*) h->lpData;
            for (DWORD i = 0; i < h->dwBytesRecorded; ++i)
            {
                if (d[i] == 0xF0) msg.clear();
                msg.push_back (d[i]);
                if (d[i] == 0xF7)
                {
                    if (msg.size() > 2 && msg[0] == 0xF0)
                        sendLine ("R " + toHex (msg.data(), msg.size()));
                    msg.clear();
                }
            }
            h->dwBytesRecorded = 0;
            midiInAddBuffer (hIn, h, sizeof (MIDIHDR));
        }
    }

    if (hIn != nullptr)
    {
        midiInStop (hIn);
        midiInReset (hIn);
        for (int i = 0; i < numBuffers; ++i)
            midiInUnprepareHeader (hIn, &inHeaders[i], sizeof (MIDIHDR));
        midiInClose (hIn);
    }
    if (hOut != nullptr)
    {
        midiOutReset (hOut);
        midiOutClose (hOut);
    }
    closesocket (sock);
    sock = INVALID_SOCKET;
    if (reader != nullptr)
    {
        WaitForSingleObject (reader, 2000);
        CloseHandle (reader);
    }
    WSACleanup();
    return 0;
}
