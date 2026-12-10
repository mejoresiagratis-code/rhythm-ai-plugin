#include "WinMidi.h"

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <mmsystem.h>
 #include <vector>
 #pragma comment(lib, "winmm.lib")

namespace
{
    std::string narrow (const wchar_t* w)
    {
        std::string s;
        for (; *w != 0; ++w)
            s += (*w < 0x80) ? (char) *w : '?';
        return s;
    }

    int findOut (const std::string& name)
    {
        const UINT n = midiOutGetNumDevs();
        int partial = -1;
        for (UINT i = 0; i < n; ++i)
        {
            MIDIOUTCAPSW caps {};
            if (midiOutGetDevCapsW (i, &caps, sizeof (caps)) != MMSYSERR_NOERROR)
                continue;
            auto pname = narrow (caps.szPname);
            if (_stricmp (pname.c_str(), name.c_str()) == 0)
                return (int) i;
            if (partial < 0 && pname.find (name) != std::string::npos)
                partial = (int) i;
        }
        return partial;
    }

    std::string errText (MMRESULT r)
    {
        char buf[256] = {};
        midiOutGetErrorTextA (r, buf, sizeof (buf));
        return "error " + std::to_string ((unsigned) r) + " (" + buf + ")";
    }
}

bool raiWinmmSendSysex (const std::string& portName, const unsigned char* data, size_t size, std::string& error)
{
    const int id = findOut (portName);
    if (id < 0) { error = "no hay salida '" + portName + "'"; return false; }
    HMIDIOUT h = nullptr;
    MMRESULT r = midiOutOpen (&h, (UINT) id, 0, 0, CALLBACK_NULL);
    if (r != MMSYSERR_NOERROR) { error = "midiOutOpen: " + errText (r); return false; }
    std::vector<char> buf (data, data + size);
    MIDIHDR hdr {};
    hdr.lpData = buf.data();
    hdr.dwBufferLength = (DWORD) buf.size();
    bool ok = false;
    r = midiOutPrepareHeader (h, &hdr, sizeof (hdr));
    if (r == MMSYSERR_NOERROR)
    {
        r = midiOutLongMsg (h, &hdr, sizeof (hdr));
        if (r == MMSYSERR_NOERROR)
        {
            for (int i = 0; i < 500 && (hdr.dwFlags & MHDR_DONE) == 0; ++i)
                Sleep (2);
            ok = (hdr.dwFlags & MHDR_DONE) != 0;
            if (! ok) error = "midiOutLongMsg no terminó en 1 s";
        }
        else
            error = "midiOutLongMsg: " + errText (r);
        midiOutUnprepareHeader (h, &hdr, sizeof (hdr));
    }
    else
        error = "midiOutPrepareHeader: " + errText (r);
    midiOutClose (h);
    return ok;
}

std::string raiWinmmProbe (const std::string& portName)
{
    const int id = findOut (portName);
    if (id < 0) return "winmm: no hay salida '" + portName + "'";
    HMIDIOUT h = nullptr;
    MMRESULT r = midiOutOpen (&h, (UINT) id, 0, 0, CALLBACK_NULL);
    if (r != MMSYSERR_NOERROR) return "winmm: midiOutOpen('" + portName + "') " + errText (r);
    midiOutClose (h);
    return "winmm: '" + portName + "' se abre y se cierra bien";
}

#else

bool raiWinmmSendSysex (const std::string&, const unsigned char*, size_t, std::string& error)
{
    error = "solo en Windows";
    return false;
}

std::string raiWinmmProbe (const std::string&) { return "winmm: solo en Windows"; }

#endif
