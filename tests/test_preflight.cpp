#include "update_preflight.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
int main() {
    using namespace ak;
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / (L"ankh-preflight-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    assert(fs::create_directories(dir / L"app" / L"Sensors"));
    const auto write = [](const fs::path& p, const std::string& v) { std::ofstream(p.c_str(), std::ios::binary) << v; };
    const std::wstring app = (dir / L"app").wstring(), exe = app + L"\\AnkhCore.exe", sensor = app + L"\\Sensors\\a.dll";
    write(exe, std::string(100, 'x')); write(sensor, std::string(50, 'y')); write(app + L"\\user.txt", std::string(1000, 'z'));

    // free space: a folder that does not exist yet still answers for its drive
    uint64_t free = 0;
    assert(FreeBytes(app + L"\\not\\yet", free) && free > 0);
    assert(ProgramBytes(app) == 150);   // only the program's own items
    assert(ProgramBytes(app + L"\\nothing") == 0);

    // busy: shared like a scanner reading is fine, held without delete sharing is not
    assert(!FileBusy(exe) && FirstBusy(app).empty());
    HANDLE h = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(h != INVALID_HANDLE_VALUE && !FileBusy(exe));
    CloseHandle(h);
    h = CreateFileW(sensor.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(h != INVALID_HANDLE_VALUE && FirstBusy(app + L"\\Sensors") == sensor);
    CloseHandle(h);
    assert(!FileBusy(app + L"\\nothing"));

    // the record of an update
    const std::wstring store = (dir / L"state").wstring();
    assert(!ReadUpdateState(store).present);
    UpdateState s; s.phase = L"replace"; s.from = L"4.3.0.7"; s.to = L"4.3.7.9"; s.backup = L"C:\\b\\AnkhCore-4.3.0.7"; s.had = L"AnkhCore.exe;Sensors;";
    assert(WriteUpdateState(store, s));
    UpdateState r = ReadUpdateState(store);
    assert(r.present && r.Interrupted() && r.from == s.from && r.to == s.to && r.backup == s.backup && r.had == s.had && r.repair.empty() && r.mods.empty());
    bool problem = false;
    assert(UpdateStateText(r, L"4.3.0.7", false, problem).find(L"did not finish") != std::wstring::npos && problem);
    r.phase = L"confirm";
    assert(!r.Interrupted() && UpdateStateText(r, L"4.3.7.9", false, problem).rfind(L"completed", 0) == 0 && !problem);
    assert(UpdateStateText(r, L"4.3.0.7", false, problem).find(L"not confirmed") != std::wstring::npos && !problem);
    r.phase = L"rolledback";
    assert(UpdateStateText(r, L"4.3.0.7", false, problem).find(L"previous one was put back") != std::wstring::npos);
    write(fs::path(store) / kUpdateStateFile, "phase=replace\nfrom=1\n");   // cut off: never acted on
    assert(!ReadUpdateState(store).present);

    // the words before an update: unknown values are said to be unknown, in both languages
    UpdatePlan p; p.from = L"4.3.0.7"; p.to = L"v4.3.7.9"; p.installer = 70ull << 20;
    std::wstring t = UpdatePlanText(p, false);
    assert(t.find(L"none in this release") != std::wstring::npos && t.find(L"Kept for going back: not available") != std::wstring::npos &&
           t.find(L"Free on the program drive: not available") != std::wstring::npos && t.find(L"4.3.0.7") != std::wstring::npos);
    p.pack = 10ull << 20; p.program = 200ull << 20; p.appKnown = p.tempKnown = true; p.appFree = p.tempFree = 0;
    t = UpdatePlanText(p, false);
    assert(t.find(L"included") != std::wstring::npos && t.find(L"not available") == std::wstring::npos);
    assert(UpdatePlanText(p, true).find(L"مساحة نسخة الرجوع") != std::wstring::npos);
    assert(DownloadNeeds(p) == (70ull << 20) + (40ull << 20) + (64ull << 20));

    // the words before a repair
    t = RepairPreviewText({L"a.js"}, {L"b.js", L"c.js"}, 9, false);
    assert(t.find(L"Missing, will be added: a.js") != std::wstring::npos && t.find(L"Different, will be replaced: b.js, c.js") != std::wstring::npos &&
           t.find(L"All 9 files") != std::wstring::npos && t.find(L"Cancel writes nothing") != std::wstring::npos);
    assert(RepairPreviewText({}, {L"1", L"2", L"3", L"4", L"5", L"6", L"7"}, 9, true).find(L"6...") != std::wstring::npos);

    std::error_code ec; fs::remove_all(dir, ec);
    puts("Update preflight passed");
}
