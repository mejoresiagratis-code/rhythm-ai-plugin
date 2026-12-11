#include "WinKeys.h"

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <string>

namespace
{
    struct FindFl
    {
        DWORD pid = 0;
        HWND best = nullptr;
        std::string cls;
    };

    BOOL CALLBACK enumProc (HWND h, LPARAM lp)
    {
        auto* f = reinterpret_cast<FindFl*> (lp);
        DWORD pid = 0;
        GetWindowThreadProcessId (h, &pid);
        if (pid != f->pid || ! IsWindowVisible (h) || GetWindow (h, GW_OWNER) != nullptr)
            return TRUE;
        char cls[128] = {};
        GetClassNameA (h, cls, sizeof (cls));
        // La ventana principal de FL es de clase TFruityLoopsMainForm; si no, la primera visible.
        if (std::string (cls) == "TFruityLoopsMainForm" || f->best == nullptr)
        {
            f->best = h;
            f->cls = cls;
        }
        return TRUE;
    }

    void addKey (INPUT* in, int& n, WORD vk, bool up)
    {
        ZeroMemory (&in[n], sizeof (INPUT));
        in[n].type = INPUT_KEYBOARD;
        in[n].ki.wVk = vk;
        in[n].ki.wScan = (WORD) MapVirtualKeyW (vk, MAPVK_VK_TO_VSC);
        in[n].ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
        ++n;
    }
}

bool raiSendCtrlAltY (bool bringFlToFront, std::string& info)
{
    info.clear();
    if (bringFlToFront)
    {
        FindFl f;
        f.pid = GetCurrentProcessId();
        EnumWindows (enumProc, reinterpret_cast<LPARAM> (&f));
        if (f.best != nullptr)
        {
            const BOOL ok = SetForegroundWindow (f.best);
            info += "ventana de FL: " + f.cls + (ok ? " (delante)" : " (SetForegroundWindow falló)") + "; ";
        }
        else
        {
            info += "no encontré la ventana de FL; ";
        }
    }
    HWND fg = GetForegroundWindow();
    char title[256] = {};
    GetWindowTextA (fg, title, sizeof (title));
    DWORD fgPid = 0;
    GetWindowThreadProcessId (fg, &fgPid);
    info += std::string ("delante: '") + title + "'" + (fgPid == GetCurrentProcessId() ? " (FL)" : " (otro programa)") + "; ";

    INPUT in[6];
    int n = 0;
    addKey (in, n, VK_CONTROL, false);
    addKey (in, n, VK_MENU, false);
    addKey (in, n, 'Y', false);
    addKey (in, n, 'Y', true);
    addKey (in, n, VK_MENU, true);
    addKey (in, n, VK_CONTROL, true);
    const UINT sent = SendInput ((UINT) n, in, sizeof (INPUT));
    info += "SendInput: " + std::to_string (sent) + " de " + std::to_string (n) + " teclas";
    return sent == (UINT) n;
}

#else

bool raiSendCtrlAltY (bool, std::string& info)
{
    info = "solo en Windows";
    return false;
}

#endif
