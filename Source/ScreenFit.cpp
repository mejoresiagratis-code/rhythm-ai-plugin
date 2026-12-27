#include "ScreenFit.h"

#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>

namespace ScreenFit
{
    Result check (void* nativeHandle, int editorWidthUnits)
    {
        Result r;
        HWND hwnd = (HWND) nativeHandle;
        if (hwnd == nullptr || editorWidthUnits <= 0) return r;

        HWND root = GetAncestor (hwnd, GA_ROOT);
        if (root == nullptr) root = hwnd;

        RECT win {}, own {};
        if (! GetWindowRect (root, &win) || ! GetWindowRect (hwnd, &own)) return r;

        MONITORINFO mi {};
        mi.cbSize = sizeof (mi);
        HMONITOR mon = MonitorFromWindow (root, MONITOR_DEFAULTTONEAREST);
        if (mon == nullptr || ! GetMonitorInfo (mon, &mi)) return r;

        r.overRight  = (int) win.right  - (int) mi.rcWork.right;
        r.overBottom = (int) win.bottom + 40 - (int) mi.rcWork.bottom;   // +40: aire que la barra de Windows se come
        const int ownW = (int) (own.right - own.left);
        r.pxPerUnit = ownW > 0 ? (double) ownW / (double) editorWidthUnits : 1.0;
        r.valid = true;
        return r;
    }

    bool moveIntoWorkArea (void* nativeHandle)
    {
        HWND hwnd = (HWND) nativeHandle;
        if (hwnd == nullptr) return false;
        HWND root = GetAncestor (hwnd, GA_ROOT);
        if (root == nullptr || root == hwnd) return false;

        RECT win {}, own {};
        if (! GetWindowRect (root, &win) || ! GetWindowRect (hwnd, &own)) return false;
        // Solo si es la ventana propia del plugin (marco y título de poco tamaño); nunca la ventana principal de FL.
        if ((win.right - win.left) - (own.right - own.left) > 120 || (win.bottom - win.top) - (own.bottom - own.top) > 160) return false;

        MONITORINFO mi {};
        mi.cbSize = sizeof (mi);
        HMONITOR mon = MonitorFromWindow (root, MONITOR_DEFAULTTONEAREST);
        if (mon == nullptr || ! GetMonitorInfo (mon, &mi)) return false;

        const int w = (int) (win.right - win.left), h = (int) (win.bottom - win.top);
        int x = (int) win.left, y = (int) win.top;
        const int margin = 8, bottomMargin = 48;   // abajo más aire: la barra de Windows y la sombra de la ventana
        if (y + h > mi.rcWork.bottom - bottomMargin) y = (int) mi.rcWork.bottom - bottomMargin - h;
        if (y < mi.rcWork.top) y = (int) mi.rcWork.top;
        if (x + w > mi.rcWork.right - margin) x = (int) mi.rcWork.right - margin - w;
        if (x < mi.rcWork.left) x = (int) mi.rcWork.left;
        if (x == win.left && y == win.top) return false;
        return SetWindowPos (root, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) != 0;
    }
}
#else
namespace ScreenFit
{
    Result check (void*, int) { return {}; }
    bool moveIntoWorkArea (void*) { return false; }
}
#endif
