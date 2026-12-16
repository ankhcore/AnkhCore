#pragma once
// What works on this PC, what does not, and what to use instead. Facts gathered by the caller.
#include <windows.h>
#include <string>
#include <vector>

namespace ak {

struct CompatFacts { DWORD build = 0; bool pawnIo = false, ptah = false, fullWindhawk = false, chrome = false, edge = false, brave = false; };
struct CompatRow { std::wstring name; bool supported = false; std::wstring limit, instead; };

inline std::vector<CompatRow> Compatibility(const CompatFacts& f) {
    const bool win11 = f.build >= 22000;
    std::vector<CompatRow> r;
    r.push_back({L"Windows 11 theme (As3aD.theme)", win11, L"Windows 11 only", L"Windows 10: the After Dark pack in Setup (1809 or newer)"});
    r.push_back({L"After Dark theme", !win11 && f.build >= 17763, L"Windows 10 1809 or newer", L"Windows 11: the As3aD theme"});
    r.push_back({L"Taskbar profile", win11, L"Windows 11 only", L"Use the Windows taskbar settings"});
    r.push_back({L"Temperatures and low-level sensors", f.pawnIo, L"Needs the PawnIO driver; which sensors exist depends on the hardware",
                 L"Run Setup again and tick the driver; load and memory readings work without it"});
    r.push_back({L"Windows effects (Ptah mods)", f.ptah && !f.fullWindhawk, f.fullWindhawk ? L"Full Windhawk is installed and conflicts with Ptah" : L"Needs AnkhCore Ptah",
                 f.fullWindhawk ? L"Remove Windhawk, then run Setup again" : L"Run Setup again with the mods ticked"});
    r.push_back({L"Thoth browser extension", f.chrome || f.edge || f.brave, L"Edge, Chrome or Brave; the browser must load it by hand once",
                 L"Install Edge, Chrome or Brave"});
    r.push_back({L"Thoth for one session from AnkhCore", f.edge || f.brave, L"Chrome ignores the command-line load since version 137",
                 L"Chrome: Load unpacked in chrome://extensions"});
    return r;
}

inline std::wstring CompatLine(const CompatRow& r) {
    return r.name + (r.supported ? L"  |  supported  |  " + r.limit : L"  |  not available  |  " + r.limit + L"  |  " + r.instead);
}

}  // namespace ak
