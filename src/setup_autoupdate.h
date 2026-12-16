// setup_autoupdate.h - 4.0.1.2 (owner): an update from inside AnkhCore needs no clicks. One small window shows the update
// animation and the progress; AnkhCore is closed, updated and opened again. If the update fails, or the new program stops
// before it reports that it started, the version that was there is put back and opened. Windows is not restarted.
// Included by setup.cpp after the install and rollback code.
#pragma once

struct AutoUpdateUi {
    std::mutex mu; std::wstring text = L"Updating AnkhCore..."; int pct = 0; bool done = false, ok = false, finished = false; std::wstring why;
    UpdateAnim anim; bool animOk = false; ULONGLONG start = 0; HWND wnd = nullptr; HFONT font = nullptr, small = nullptr; std::vector<uint32_t> frame; int side = 0;
};
inline AutoUpdateUi& Au() { static AutoUpdateUi u; return u; }
inline void AutoSay(const std::wstring& s, int pct) { LogI(s); std::lock_guard<std::mutex> lk(Au().mu); Au().text = s; if (pct >= 0) Au().pct = pct; }

// Starts the program just installed and waits until it says it started (it writes `mark`). 1: started; 0: it stopped first; 2: still running but silent.
inline int StartAndConfirm(const std::wstring& mark) {
    DeleteFileW(mark.c_str());
    SHELLEXECUTEINFOW se{sizeof(se)}; se.fMask = SEE_MASK_NOCLOSEPROCESS; se.lpVerb = L"open";
    const std::wstring exe = AppDir() + L"\\AnkhCore.exe", args = L"--after-update \"" + mark + L"\"", dir = AppDir();
    se.lpFile = exe.c_str(); se.lpParameters = args.c_str(); se.lpDirectory = dir.c_str(); se.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&se) || !se.hProcess) return 0;
    int result = 2;
    for (int i = 0; i < 300; ++i) {   // up to a minute
        if (FileExists(mark)) { result = 1; break; }
        if (WaitForSingleObject(se.hProcess, 200) == WAIT_OBJECT_0) {
            DWORD code = 0; GetExitCodeProcess(se.hProcess, &code);
            result = FileExists(mark) ? 1 : (code == 0 ? 2 : 0);   // a clean exit (for example: already running) is not a crash
            break;
        }
    }
    CloseHandle(se.hProcess);
    DeleteFileW(mark.c_str());
    return result;
}

inline void AutoUpdateWork() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    SetUserToken(ShellUserToken()); SecureDataDir();
    g_opt.holdModsRecord = true;
    const Outcome o = InstallCore(g_entries, g_opt, [](const std::wstring& s, int p) { AutoSay(s, p); });
    bool ok = o.ok; std::wstring why = o.message;
    if (!ok) {
        LogE(L"Setup (update): " + o.message);
        if (!kTestBuild) LaunchInstalledApp();   // InstallCore leaves the previous version in place when it fails
    } else if (!kTestBuild) {
        AutoSay(L"Opening AnkhCore " + std::wstring(kVersionLabel) + L"...", 100);
        wchar_t tmp[MAX_PATH]{}; GetTempPathW(MAX_PATH, tmp);
        const int started = StartAndConfirm(std::wstring(tmp) + L"ankhcore-started-" + std::to_wstring(GetCurrentProcessId()) + L".txt");
        if (started == 0) {
            ok = false;
            AutoSay(L"The new version stopped while starting. Putting the previous version back...", -1);
            const Outcome back = RollbackCore([](const std::wstring& s, int) { AutoSay(s, -1); });
            why = back.ok ? L"AnkhCore " + std::wstring(kVersionLabel) + L" did not start, so the previous version was put back." : L"AnkhCore did not start and the previous version could not be restored: " + back.message;
            if (!o.modsRecord.empty()) {   // the mods and settings go back with the program
                if (!kTestBuild) StopWindhawk();
                why += RestoreModsState(o.modsRecord);
                if (!kTestBuild) StartWindhawk();
            }
            LogE(L"Setup (update): " + why);
            if (back.ok) { MarkUpdate(L"rolledback"); LaunchInstalledApp(); }
        } else if (started == 2) LogW(L"Setup (update): the new version is running but did not report that it started.");
        if (started != 0) MarkUpdate(started == 1 ? L"done" : L"confirm");
        if (started != 0 && !o.modsRecord.empty()) UpdateTxn::Discard(o.modsRecord);
    }
    std::lock_guard<std::mutex> lk(Au().mu);
    Au().ok = ok; Au().why = why; Au().done = true;
}

inline void AutoPaint(HWND h) {
    PAINTSTRUCT ps; HDC wdc = BeginPaint(h, &ps);
    RECT cr; GetClientRect(h, &cr);
    HDC dc = CreateCompatibleDC(wdc); HBITMAP bmp = CreateCompatibleBitmap(wdc, cr.right, cr.bottom); HGDIOBJ old = SelectObject(dc, bmp);
    AutoUpdateUi& u = Au();
    std::wstring text, why; int pct; bool done, ok;
    { std::lock_guard<std::mutex> lk(u.mu); text = u.text; why = u.why; pct = u.pct; done = u.done; ok = u.ok; }
    HBRUSH bg = CreateSolidBrush(col::bg); FillRect(dc, &cr, bg); DeleteObject(bg);
    const int w = cr.right;
    if (u.animOk) {
        u.anim.Frame(u.frame, (GetTickCount64() - u.start) / 1000.f);
        BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = u.side; bi.bmiHeader.biHeight = -u.side; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr; HDC adc = CreateCompatibleDC(wdc); HBITMAP abmp = CreateDIBSection(adc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (abmp) {
            HGDIOBJ ao = SelectObject(adc, abmp); memcpy(bits, u.frame.data(), u.frame.size() * 4);
            BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            AlphaBlend(dc, (w - u.side) / 2, 0, u.side, u.side, adc, 0, 0, u.side, u.side, bf);
            SelectObject(adc, ao); DeleteObject(abmp);
        }
        DeleteDC(adc);
    }
    SetBkMode(dc, TRANSPARENT);
    const int pad = w / 14, barY = cr.bottom - cr.bottom / 8;
    SelectObject(dc, u.font); SetTextColor(dc, done && !ok ? col::err : col::text);
    RECT t{pad, u.side, w - pad, barY - 8};
    const std::wstring shown = done && !ok ? why + L"\nClick to close." : text;
    DrawTextW(dc, shown.c_str(), -1, &t, DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS);
    if (!done || ok) {
        RECT bar{pad, barY, w - pad, barY + 8}; HBRUSH tr = CreateSolidBrush(col::track); FillRect(dc, &bar, tr); DeleteObject(tr);
        bar.right = bar.left + (w - 2 * pad) * std::min(100, std::max(0, pct)) / 100; HBRUSH ac = CreateSolidBrush(col::accent); FillRect(dc, &bar, ac); DeleteObject(ac);
        SelectObject(dc, u.small); SetTextColor(dc, col::sub);
        RECT v{pad, barY + 14, w - pad, cr.bottom}; const std::wstring ver = L"AnkhCore " + std::wstring(kVersionLabel) + L"  \x00B7  " + std::to_wstring(pct) + L"%";
        DrawTextW(dc, ver.c_str(), -1, &v, DT_CENTER | DT_SINGLELINE);
    }
    BitBlt(wdc, 0, 0, cr.right, cr.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); EndPaint(h, &ps);
}
inline LRESULT CALLBACK AutoProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER: {
        bool done, ok; { std::lock_guard<std::mutex> lk(Au().mu); done = Au().done; ok = Au().ok; }
        InvalidateRect(h, nullptr, FALSE);
        if (done && ok) DestroyWindow(h);
        return 0;
    }
    case WM_PAINT: AutoPaint(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONUP: { bool done; { std::lock_guard<std::mutex> lk(Au().mu); done = Au().done; } if (done) DestroyWindow(h); return 0; }
    case WM_CLOSE: { bool done; { std::lock_guard<std::mutex> lk(Au().mu); done = Au().done; } if (done) DestroyWindow(h); return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
inline int RunAutoUpdate(HINSTANCE inst) {
    g_ui.dpi = SystemDpi(); ApplyInstallerTheme();
    AutoUpdateUi& u = Au();
    const float k = g_ui.dpi / 96.f;
    const int w = static_cast<int>(520 * k), h = static_cast<int>(500 * k);
    u.side = static_cast<int>(360 * k);
    u.animOk = u.anim.Load(u.side, u.side, u.side / 540.f);
    u.font = CreateFontW(-static_cast<int>(16 * k), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    u.small = CreateFontW(-static_cast<int>(12 * k), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc = AutoProc; wc.hInstance = inst; wc.lpszClassName = L"AnkhCoreUpdateWindow";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    u.wnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"AnkhCore Update", WS_POPUP | WS_BORDER, wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    u.start = GetTickCount64();
    ShowWindow(u.wnd, SW_SHOW); UpdateWindow(u.wnd);
    SetTimer(u.wnd, 1, 33, nullptr);
    std::thread worker(AutoUpdateWork);
    MSG msg; while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    worker.join();
    DeleteObject(u.font); DeleteObject(u.small);
    return u.ok ? 0 : 1;
}
