#pragma once
// F1/F2/F3: Folder Report Card (F1), Organization Plan Preview (F2), and Background File Tasks Panel (F3).
// Uses Codex's eng_folder_inspect.h & eng_folder_organize_plan.h in the Presentation layer.
#include "ui.h"
#include "eng_folder_inspect.h"
#include "eng_folder_organize_plan.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace ak_ui {
using namespace ak;

enum class FolderUiTab { Report = 0, OrganizePlan = 1, Tasks = 2 };

struct FileTaskLogEntry {
    std::wstring timeStr;
    std::wstring text;
    bool ok = true;
};

struct FolderAssistantState {
    bool open = false;
    FolderUiTab tab = FolderUiTab::Report;
    std::wstring rootPath;
    std::mutex mx;
    std::atomic<bool> inspecting{false};
    std::atomic<bool> cancelInspect{false};
    bool hasReport = false;
    FolderInspectResult report;

    bool hasPlan = false;
    FolderOrganizePlan plan;

    std::atomic<bool> taskRunning{false};
    std::atomic<bool> taskCancel{false};
    std::atomic<int> taskDone{0};
    std::atomic<int> taskTotal{0};
    std::vector<FolderOrganizeMove> undoMoves;
    std::deque<FileTaskLogEntry> taskLog;
};

inline FolderAssistantState g_folderUi;

inline std::wstring FormatFileBytesShort(uint64_t b) {
    wchar_t buf[32]{};
    if (b >= (1ULL << 30)) swprintf_s(buf, L"%.2f GB", b / static_cast<double>(1ULL << 30));
    else if (b >= (1ULL << 20)) swprintf_s(buf, L"%.1f MB", b / static_cast<double>(1ULL << 20));
    else if (b >= (1ULL << 10)) swprintf_s(buf, L"%.1f KB", b / static_cast<double>(1ULL << 10));
    else swprintf_s(buf, L"%llu B", static_cast<unsigned long long>(b));
    return buf;
}

inline void StartFolderInspectAsync(const std::wstring& path, HWND wnd) {
    if (path.empty() || g_folderUi.inspecting.exchange(true)) return;
    g_folderUi.cancelInspect.store(false);
    g_folderUi.rootPath = path;
    std::thread([path, wnd] {
        FolderInspectResult res = FolderInspect(path, 6, &g_folderUi.cancelInspect);
        {
            std::lock_guard<std::mutex> lk(g_folderUi.mx);
            g_folderUi.report = std::move(res);
            g_folderUi.hasReport = true;
            g_folderUi.hasPlan = false;
        }
        g_folderUi.inspecting.store(false);
        if (wnd && IsWindow(wnd)) InvalidateRect(wnd, nullptr, FALSE);
    }).detach();
}

inline void BuildFolderOrganizePreview(const std::wstring& path) {
    if (path.empty()) return;
    FolderOrganizePlan p = FolderBuildOrganizePlan(path, nullptr);
    std::lock_guard<std::mutex> lk(g_folderUi.mx);
    g_folderUi.plan = std::move(p);
    g_folderUi.hasPlan = true;
    g_folderUi.tab = FolderUiTab::OrganizePlan;
}

inline void PushTaskLog(const std::wstring& msg, bool ok) {
    SYSTEMTIME st{}; GetLocalTime(&st);
    wchar_t tbuf[16]{}; swprintf_s(tbuf, L"%02u:%02u", st.wHour, st.wMinute);
    std::lock_guard<std::mutex> lk(g_folderUi.mx);
    g_folderUi.taskLog.push_front({tbuf, msg, ok});
    if (g_folderUi.taskLog.size() > 60) g_folderUi.taskLog.pop_back();
}

inline void StartFolderOrganizeTask(HWND wnd) {
    std::vector<FolderOrganizeMove> moves;
    {
        std::lock_guard<std::mutex> lk(g_folderUi.mx);
        if (!g_folderUi.hasPlan || !g_folderUi.plan.validRoot || g_folderUi.plan.moves.empty()) return;
        moves = g_folderUi.plan.moves;
    }
    if (TestGuard(L"Organize folder")) return;
    if (g_folderUi.taskRunning.exchange(true)) return;
    g_folderUi.taskCancel.store(false);
    g_folderUi.taskDone.store(0);
    g_folderUi.taskTotal.store(static_cast<int>(moves.size()));
    g_folderUi.tab = FolderUiTab::Tasks;
    std::thread([moves = std::move(moves), wnd] {
        std::vector<std::pair<std::wstring, std::wstring>> pairs;
        for (const auto& m : moves) pairs.push_back({m.from, m.to});
        int asked = 0;   // the engine asks before each file: that is the progress and the cancel point
        const ak::FileTaskResult f = ak::FileTaskRun(pairs, ak::DataDir() + L"\\file_task_last.txt", [&] {
            g_folderUi.taskDone.store(asked++);
            if (wnd && IsWindow(wnd)) InvalidateRect(wnd, nullptr, FALSE);
            return g_folderUi.taskCancel.load();
        });
        if (!f.cancelled) g_folderUi.taskDone.store(static_cast<int>(pairs.size()));
        {
            std::lock_guard<std::mutex> lk(g_folderUi.mx);
            g_folderUi.undoMoves = f.moved ? moves : std::vector<FolderOrganizeMove>();   // the journal is what undo really follows
            g_folderUi.hasPlan = false;
        }
        if (f.cancelled) PushTaskLog(L"Canceled by user.", false);
        if (f.journalFailed) PushTaskLog(L"Stopped: the undo record could not be written.", false);
        if (f.failed) PushTaskLog(L"Skipped " + std::to_wstring(f.failed) + L" file(s).", false);
        PushTaskLog(L"Organized " + std::to_wstring(f.moved) + L" file(s).", f.moved > 0);
        g_folderUi.taskRunning.store(false);
        if (wnd && IsWindow(wnd)) InvalidateRect(wnd, nullptr, FALSE);
    }).detach();
}

inline void UndoLastFolderOrganizeTask(HWND wnd) {
    if (TestGuard(L"Undo folder organize")) return;
    {
        std::lock_guard<std::mutex> lk(g_folderUi.mx);
        if (g_folderUi.undoMoves.empty()) return;
        g_folderUi.undoMoves.clear();
    }
    if (g_folderUi.taskRunning.exchange(true)) return;
    std::thread([wnd] {
        const ak::FileTaskResult u = ak::FileTaskUndo(ak::DataDir() + L"\\file_task_last.txt");
        PushTaskLog(L"Undo restored " + std::to_wstring(u.moved) + L" file(s).", u.moved > 0);
        if (u.failed) PushTaskLog(L"Not restored: " + std::to_wstring(u.failed) + L" file(s).", false);
        g_folderUi.taskRunning.store(false);
        if (wnd && IsWindow(wnd)) InvalidateRect(wnd, nullptr, FALSE);
    }).detach();
}

inline void DrawFolderAssistantOverlay(Dc dc, const RECT& cr, bool arabicUi, Ui& ui, HWND wnd, std::function<void()> onPickFolder) {
    if (!g_folderUi.open) return;
    ui.hits.clear(); ui.alts.clear();
    FillGlass(dc, cr, col::bg, .54f);
    const int pw = std::min<int>(ui.S(640), static_cast<int>(cr.right - cr.left) - ui.S(48));
    const int ph = std::min<int>(ui.S(540), static_cast<int>(cr.bottom - cr.top) - ui.S(64));
    const int px0 = (static_cast<int>(cr.right) - pw) / 2;
    const int py0 = (static_cast<int>(cr.bottom) - ph) / 2;
    const RECT panel{px0, py0, px0 + pw, py0 + ph};
    ui.Add(cr, [wnd] { g_folderUi.open = false; InvalidateRect(wnd, nullptr, FALSE); });
    ui.Add(panel, [] {});
    Round(dc, panel, ui.S(26), col::overlay, ActiveTheme().isHud ? col::borderHi : col::border);

    // Header
    Text(dc, L"\xE8B7", RECT{px0 + ui.S(16), py0 + ui.S(14), px0 + ui.S(44), py0 + ui.S(42)}, ui.f.iconBig, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    Text(dc, arabicUi ? L"مساعد الملفات والمجلدات" : L"Folder Report & Organize", RECT{px0 + ui.S(48), py0 + ui.S(14), px0 + pw - ui.S(190), py0 + ui.S(42)}, ui.f.h2, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    const RECT pickBtn{px0 + pw - ui.S(182), py0 + ui.S(16), px0 + pw - ui.S(68), py0 + ui.S(40)};
    const bool hovPick = PtInRect(&pickBtn, ui.mouse) != 0;
    Round(dc, pickBtn, ui.S(12), hovPick ? col::accentDeep : col::panel2, col::accent);
    Text(dc, arabicUi ? L"اختر مجلد…" : L"Pick folder…", pickBtn, ui.f.tiny, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    ui.Add(pickBtn, [onPickFolder] { if (onPickFolder) onPickFolder(); });

    const RECT closeBtn{px0 + pw - ui.S(60), py0 + ui.S(16), px0 + pw - ui.S(16), py0 + ui.S(40)};
    const bool hovClose = PtInRect(&closeBtn, ui.mouse) != 0;
    Round(dc, closeBtn, ui.S(12), hovClose ? col::panel2 : col::panel, hovClose ? col::accent : col::border);
    Text(dc, L"ESC", closeBtn, ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    ui.Add(closeBtn, [wnd] { g_folderUi.open = false; InvalidateRect(wnd, nullptr, FALSE); });

    // Tabs: F1 Report, F2 Organize Plan, F3 Tasks
    int tx = px0 + ui.S(16), ty = py0 + ui.S(52);
    const struct { FolderUiTab id; const wchar_t* en; const wchar_t* ar; } tabs[3] = {
        {FolderUiTab::Report, L"F1 · Folder Report", L"F1 · تقرير المجلد"},
        {FolderUiTab::OrganizePlan, L"F2 · Organize Preview", L"F2 · معاينة التنظيم"},
        {FolderUiTab::Tasks, L"F3 · Background Tasks", L"F3 · المهام الخلفية"}
    };
    for (const auto& tb : tabs) {
        const wchar_t* lbl = arabicUi ? tb.ar : tb.en;
        const int tw = TextWidth(dc, lbl, ui.f.tiny) + ui.S(22);
        const RECT tr{tx, ty, tx + tw, ty + ui.S(26)};
        const bool sel = g_folderUi.tab == tb.id, hov = PtInRect(&tr, ui.mouse) != 0;
        Round(dc, tr, ui.S(12), sel ? col::accentDeep : hov ? col::panel2 : col::panel, sel || hov ? col::accent : col::border);
        Text(dc, lbl, tr, ui.f.tiny, sel ? col::accent : col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        ui.Add(tr, [id = tb.id, wnd] { g_folderUi.tab = id; InvalidateRect(wnd, nullptr, FALSE); });
        tx += tw + ui.S(8);
    }

    int y = ty + ui.S(36);
    Line(dc, px0 + ui.S(16), y, px0 + pw - ui.S(16), y, col::border);
    y += ui.S(10);

    if (g_folderUi.tab == FolderUiTab::Report) {
        if (g_folderUi.inspecting.load()) {
            Text(dc, arabicUi ? L"جاري فحص المجلد…" : L"Inspecting folder metadata…", RECT{px0 + ui.S(20), y + ui.S(24), px0 + pw - ui.S(20), y + ui.S(50)}, ui.f.text, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return;
        }
        FolderInspectResult res; bool has = false;
        {
            std::lock_guard<std::mutex> lk(g_folderUi.mx);
            res = g_folderUi.report; has = g_folderUi.hasReport;
        }
        if (!has) {
            Text(dc, arabicUi ? L"اضغط «اختر مجلد…» لعرض الأعداد والأحجام وأكبر الملفات." : L"Click \"Pick folder…\" to view counts, sizes, and largest files.",
                 RECT{px0 + ui.S(20), y + ui.S(24), px0 + pw - ui.S(20), y + ui.S(60)}, ui.f.small, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return;
        }
        const RECT sumR{px0 + ui.S(16), y, px0 + pw - ui.S(16), y + ui.S(54)};
        Round(dc, sumR, ui.S(12), col::panel2, col::border);
        Text(dc, g_folderUi.rootPath, RECT{sumR.left + ui.S(12), sumR.top + ui.S(6), sumR.right - ui.S(150), sumR.top + ui.S(26)}, ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        Text(dc, (arabicUi ? L"الملفات: " : L"Files: ") + std::to_wstring(res.files) + L"  ·  " + FormatFileBytesShort(res.bytes),
             RECT{sumR.left + ui.S(12), sumR.top + ui.S(28), sumR.right - ui.S(150), sumR.bottom - ui.S(6)}, ui.f.tiny, col::accent, DT_VCENTER | DT_SINGLELINE);
        const RECT planBtn{sumR.right - ui.S(138), sumR.top + ui.S(11), sumR.right - ui.S(10), sumR.bottom - ui.S(11)};
        const bool hovPl = PtInRect(&planBtn, ui.mouse) != 0;
        Round(dc, planBtn, ui.S(10), hovPl ? col::accentDeep : col::panel, col::accent);
        Text(dc, arabicUi ? L"معاينة التنظيم" : L"Preview Organize", planBtn, ui.f.tiny, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        ui.Add(planBtn, [wnd] { BuildFolderOrganizePreview(g_folderUi.rootPath); InvalidateRect(wnd, nullptr, FALSE); });
        y += ui.S(64);

        Text(dc, arabicUi ? L"أكبر الملفات:" : L"Largest files:", RECT{px0 + ui.S(18), y, px0 + pw - ui.S(18), y + ui.S(20)}, ui.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE);
        y += ui.S(22);
        for (size_t i = 0; i < res.largest.size() && y + ui.S(34) <= py0 + ph - ui.S(14); ++i) {
            const RECT rr{px0 + ui.S(16), y, px0 + pw - ui.S(16), y + ui.S(32)};
            Round(dc, rr, ui.S(10), col::panel2, col::border);
            Text(dc, res.largest[i].path, RECT{rr.left + ui.S(10), rr.top, rr.right - ui.S(95), rr.bottom}, ui.f.tiny, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(dc, FormatFileBytesShort(res.largest[i].bytes), RECT{rr.right - ui.S(90), rr.top, rr.right - ui.S(10), rr.bottom}, ui.f.tiny, col::accent, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            y += ui.S(36);
        }
    } else if (g_folderUi.tab == FolderUiTab::OrganizePlan) {
        FolderOrganizePlan plan; bool has = false;
        {
            std::lock_guard<std::mutex> lk(g_folderUi.mx);
            plan = g_folderUi.plan; has = g_folderUi.hasPlan;
        }
        if (!has) {
            Text(dc, arabicUi ? L"افتح تبويب تقرير المجلد واضغط «معاينة التنظيم»." : L"Open Folder Report and click \"Preview Organize\".",
                 RECT{px0 + ui.S(20), y + ui.S(24), px0 + pw - ui.S(20), y + ui.S(60)}, ui.f.small, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return;
        }
        if (!plan.validRoot) {
            Text(dc, plan.refusal.empty() ? L"Cannot organize this folder." : plan.refusal,
                 RECT{px0 + ui.S(20), y + ui.S(24), px0 + pw - ui.S(20), y + ui.S(60)}, ui.f.small, col::warn, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            return;
        }
        Text(dc, (arabicUi ? L"معاينة النقل (" : L"Preview moves (") + std::to_wstring(plan.moves.size()) + (arabicUi ? L" ملف):" : L" file(s)):"),
             RECT{px0 + ui.S(18), y, px0 + pw - ui.S(230), y + ui.S(28)}, ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE);
        const RECT appBtn{px0 + pw - ui.S(216), y, px0 + pw - ui.S(112), y + ui.S(28)};
        const RECT canBtn{px0 + pw - ui.S(104), y, px0 + pw - ui.S(16), y + ui.S(28)};
        Round(dc, appBtn, ui.S(10), PtInRect(&appBtn, ui.mouse) ? col::ok : Mix(col::ok, col::panel2, .65), col::ok);
        Text(dc, arabicUi ? L"موافقة" : L"Approve", appBtn, ui.f.tiny, col::text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        Round(dc, canBtn, ui.S(10), PtInRect(&canBtn, ui.mouse) ? col::panel2 : col::panel, col::border);
        Text(dc, arabicUi ? L"إلغاء" : L"Cancel", canBtn, ui.f.tiny, col::sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (!plan.moves.empty()) ui.Add(appBtn, [wnd] { StartFolderOrganizeTask(wnd); });
        ui.Add(canBtn, [wnd] { std::lock_guard<std::mutex> lk(g_folderUi.mx); g_folderUi.hasPlan = false; g_folderUi.tab = FolderUiTab::Report; InvalidateRect(wnd, nullptr, FALSE); });
        y += ui.S(36);
        for (size_t i = 0; i < plan.moves.size() && y + ui.S(40) <= py0 + ph - ui.S(14); ++i) {
            const RECT rr{px0 + ui.S(16), y, px0 + pw - ui.S(16), y + ui.S(38)};
            Round(dc, rr, ui.S(10), col::panel2, col::border);
            const auto& mv = plan.moves[i];
            Text(dc, L"[" + mv.extension + L"] " + mv.from, RECT{rr.left + ui.S(10), rr.top + ui.S(3), rr.right - ui.S(10), rr.top + ui.S(19)}, ui.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            Text(dc, L"-> " + mv.to, RECT{rr.left + ui.S(10), rr.top + ui.S(19), rr.right - ui.S(10), rr.bottom - ui.S(3)}, ui.f.tiny, col::accent, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            y += ui.S(42);
        }
    } else {
        // F3: Background Tasks Panel (Progress, Cancel, Log, Undo)
        const bool running = g_folderUi.taskRunning.load();
        const int done = g_folderUi.taskDone.load(), total = g_folderUi.taskTotal.load();
        bool canUndo = false;
        std::deque<FileTaskLogEntry> logs;
        {
            std::lock_guard<std::mutex> lk(g_folderUi.mx);
            canUndo = !running && !g_folderUi.undoMoves.empty();
            logs = g_folderUi.taskLog;
        }
        const RECT progR{px0 + ui.S(16), y, px0 + pw - ui.S(16), y + ui.S(52)};
        Round(dc, progR, ui.S(12), col::panel2, col::border);
        const std::wstring stTxt = running
            ? ((arabicUi ? L"جاري التنفيذ: " : L"Running: ") + std::to_wstring(done) + L" / " + std::to_wstring(total))
            : (total > 0 ? ((arabicUi ? L"مكتمل: " : L"Completed: ") + std::to_wstring(done) + L" / " + std::to_wstring(total)) : (arabicUi ? L"لا توجد مهام نشطة" : L"No active background tasks"));
        Text(dc, stTxt, RECT{progR.left + ui.S(12), progR.top + ui.S(6), progR.right - ui.S(190), progR.top + ui.S(26)}, ui.f.small, col::text, DT_VCENTER | DT_SINGLELINE);
        if (running) {
            const RECT cBtn{progR.right - ui.S(96), progR.top + ui.S(10), progR.right - ui.S(10), progR.bottom - ui.S(10)};
            Round(dc, cBtn, ui.S(10), col::panel, col::err);
            Text(dc, arabicUi ? L"إلغاء" : L"Cancel", cBtn, ui.f.tiny, col::err, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            ui.Add(cBtn, [wnd] { g_folderUi.taskCancel.store(true); InvalidateRect(wnd, nullptr, FALSE); });
        } else if (canUndo) {
            const RECT uBtn{progR.right - ui.S(110), progR.top + ui.S(10), progR.right - ui.S(10), progR.bottom - ui.S(10)};
            Round(dc, uBtn, ui.S(10), PtInRect(&uBtn, ui.mouse) ? col::accentDeep : col::panel, col::accent);
            Text(dc, arabicUi ? L"تراجع (Undo)" : L"Undo moves", uBtn, ui.f.tiny, col::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            ui.Add(uBtn, [wnd] { UndoLastFolderOrganizeTask(wnd); });
        }
        const RECT barBg{progR.left + ui.S(12), progR.top + ui.S(34), progR.right - ui.S(190), progR.top + ui.S(42)};
        Round(dc, barBg, ui.S(4), col::track, col::track);
        if (total > 0 && done > 0) {
            const int fw = std::max(ui.S(8), static_cast<int>((barBg.right - barBg.left) * std::min(done, total) / total));
            BarFill(dc, RECT{barBg.left, barBg.top, barBg.left + fw, barBg.bottom}, ui.S(4), col::accentDim, col::accent);
        }
        y += ui.S(62);
        Text(dc, arabicUi ? L"سجل المهام:" : L"Task log:", RECT{px0 + ui.S(18), y, px0 + pw - ui.S(18), y + ui.S(20)}, ui.f.tiny, col::sub, DT_VCENTER | DT_SINGLELINE);
        y += ui.S(22);
        for (const auto& lg : logs) {
            if (y + ui.S(34) > py0 + ph - ui.S(14)) break;
            const RECT rr{px0 + ui.S(16), y, px0 + pw - ui.S(16), y + ui.S(32)};
            Round(dc, rr, ui.S(10), col::panel2, col::border);
            DrawDot(dc, rr.left + ui.S(10), (rr.top + rr.bottom) / 2 - ui.S(3), ui.S(6), lg.ok ? col::ok : col::err);
            Text(dc, lg.timeStr + L" · " + lg.text, RECT{rr.left + ui.S(24), rr.top, rr.right - ui.S(10), rr.bottom}, ui.f.tiny, col::text, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            y += ui.S(36);
        }
    }
}

}  // namespace ak_ui
