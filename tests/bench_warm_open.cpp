// Run beside an isolated test build. Measure tray Open through synchronous repaint and DWM flush.
#include <windows.h>
#include <dwmapi.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return 2;
    const DWORD pid = wcstoul(argv[1], nullptr, 10);
    const std::wstring tag = argv[2];
    if (!pid || tag.size() < 2 || tag.front() != L'.') return 2;
    HWND h = FindWindowW((L"AnkhCoreWindow" + tag).c_str(), nullptr);
    DWORD owner = 0;
    if (!h || !GetWindowThreadProcessId(h, &owner) || owner != pid) return 3;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    wchar_t exe[32768]{};
    DWORD n = 32768;
    if (!proc || !QueryFullProcessImageNameW(proc,0,exe,&n)) return 4;
    CloseHandle(proc);
    if (!std::wstring(exe).ends_with(L"\\AnkhCore_TEST.exe") || IsWindowVisible(h)) return 5;
    std::vector<double> samples;
    using Clock = std::chrono::steady_clock;
    for (int i=0; i<=20; ++i) {
        DWORD_PTR result = 0;
        auto start = Clock::now();
        if (!SendMessageTimeoutW(h,WM_COMMAND,100,0,SMTO_ABORTIFHUNG,5000,&result) ||
            !IsWindowVisible(h) || IsIconic(h) ||
            !RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW) || FAILED(DwmFlush())) return 6;
        const double ms = std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        if (i) samples.push_back(ms);
        Sleep(350);
        if (!ShowWindow(h,SW_HIDE)) return 7;
        Sleep(300);
    }
    std::sort(samples.begin(),samples.end());
    printf("Warm tray Open, 20 samples, median %.2f ms, p95 %.2f ms, max %.2f ms\n",
           (samples[9]+samples[10])/2,samples[18],samples[19]);
    return samples.back() < 1000 ? 0 : 1;
}
