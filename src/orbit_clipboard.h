// AnkhCore Quick Orbit — the one clipboard action of its own: emptying the Windows clipboard. The history is the Lifetime Clipboard (eng_clipboard.h).
#pragma once
#include "base.h"

namespace ak {

inline bool OrbitClearClipboard(HWND wnd) {
    if (!OpenClipboard(wnd)) return false;
    const bool ok = EmptyClipboard() != FALSE;
    CloseClipboard();
    return ok;
}

}  // namespace ak
