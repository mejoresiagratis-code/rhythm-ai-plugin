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
        r.overBottom = (int) win.bottom - (int) mi.rcWork.bottom;
        const int ownW = (int) (own.right - own.left);
        r.pxPerUnit = ownW > 0 ? (double) ownW / (double) editorWidthUnits : 1.0;
        r.valid = true;
        return r;
    }
}
#else
namespace ScreenFit
{
    Result check (void*, int) { return {}; }
}
#endif
