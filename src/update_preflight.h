#pragma once
// What is checked before an update writes anything, the record of an update that did not finish, and the words shown
// before an update or a repair. Shared by Setup and AnkhCore.
#include "base.h"
#include "install.h"

namespace ak {

// Free bytes on the drive that holds dir (dir may not exist yet). false: unknown.
inline bool FreeBytes(std::wstring dir, uint64_t& out) {
    while (!dir.empty()) {
        ULARGE_INTEGER n{};
        if (GetDiskFreeSpaceExW(dir.c_str(), &n, nullptr, nullptr)) { out = n.QuadPart; return true; }
        const size_t p = dir.find_last_of(L'\\');
        if (p == std::wstring::npos) break;
        dir.resize(p);
    }
    return false;
}
// Held by another program in a way that stops it being moved or replaced.
inline bool FileBusy(const std::wstring& path) {
    const HANDLE h = CreateFileW(path.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return false; }
    const DWORD e = GetLastError();
    return e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION;
}
// The first busy file or folder at or under path; empty when none.
inline std::wstring FirstBusy(const std::wstring& path) {
    if (FileBusy(path)) return path;
    if (!DirExists(path)) return {};
    for (const auto& d : ListDir(path, true)) if (const auto r = FirstBusy(path + L"\\" + d); !r.empty()) return r;
    for (const auto& f : ListDir(path, false)) if (FileBusy(path + L"\\" + f)) return path + L"\\" + f;
    return {};
}
// Bytes of the program's own items: what an update moves aside and keeps for going back. 0: none found.
inline uint64_t ProgramBytes(const std::wstring& appDir) {
    uint64_t total = 0;
    for (const auto& item : ReplacedItems()) {
        const std::wstring p = appDir + L"\\" + item;
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) continue;
        if (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) total += FolderSize(p);
        else total += (static_cast<uint64_t>(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
    }
    return total;
}

// ---- the record of an update. phase: backup (moving the old files aside), replace (writing the new ones),
// confirm (installed, waiting for the new version to say it started), done.
struct UpdateState {
    bool present = false;
    std::wstring phase, from, to, backup, repair, had, mods;
    bool Interrupted() const { return present && (phase == L"backup" || phase == L"replace"); }
};
constexpr wchar_t kUpdateStateFile[] = L"update-state.txt";
inline std::wstring UpdateStateDir() { return kTestBuild ? DataDir() + L"\\SetupSandbox\\ProgramData\\AnkhCore" : ProdDataDir(); }
inline bool WriteUpdateState(const std::wstring& dir, const UpdateState& s) {
    EnsureDir(dir);
    const std::string text = WToUtf8(L"phase=" + s.phase + L"\nfrom=" + s.from + L"\nto=" + s.to + L"\nbackup=" + s.backup +
                                     L"\nrepair=" + s.repair + L"\nhad=" + s.had + L"\nmods=" + s.mods + L"\nend\n");
    return WriteAtomic(dir + L"\\" + kUpdateStateFile, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}
// A missing or cut record reads as not present: nothing is restored from it.
inline UpdateState ReadUpdateState(const std::wstring& dir) {
    UpdateState s;
    const std::wstring text = Utf8ToW(ReadText(dir + L"\\" + kUpdateStateFile));
    if (text.size() < 5 || text.compare(text.size() - 5, 5, L"\nend\n") != 0) return s;
    for (const auto& line : Split(text, L'\n')) {
        const size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        const std::wstring k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == L"phase") s.phase = v; else if (k == L"from") s.from = v; else if (k == L"to") s.to = v;
        else if (k == L"backup") s.backup = v; else if (k == L"repair") s.repair = v; else if (k == L"had") s.had = v; else if (k == L"mods") s.mods = v;
    }
    s.present = !s.phase.empty();
    return s;
}
// One line for the Health Center. problem: the update did not finish.
inline std::wstring UpdateStateText(const UpdateState& s, const std::wstring& running, bool ar, bool& problem) {
    problem = s.Interrupted();
    if (!s.present) return ar ? L"لا يوجد سجل تحديث" : L"no update recorded";
    const std::wstring span = s.from + L" \x2192 " + s.to;
    if (problem) return ar ? L"تحديث لم يكتمل (" + span + L"). شغّل مثبّت عنخ كور: يرجّع النسخة السابقة ثم يكمل."
                           : L"an update did not finish (" + span + L"). Run the AnkhCore installer: it puts the previous version back, then continues.";
    if (s.phase == L"rolledback") return ar ? L"النسخة الجديدة ما اشتغلتش، ورجعت السابقة (" + span + L")" : L"the new version did not start; the previous one was put back (" + span + L")";
    if (s.phase == L"confirm" && s.to != running) return ar ? L"اتثبت (" + span + L") ولم يتأكد تشغيل النسخة الجديدة" : L"installed (" + span + L"); the new version's start was not confirmed";
    return ar ? L"اكتمل (" + span + L")" : L"completed (" + span + L")";
}

// ---- before an update: what changes, what is downloaded, what the disk needs. 0 bytes = not known.
struct UpdatePlan {
    std::wstring from, to;
    uint64_t installer = 0, pack = 0, program = 0, tempFree = 0, appFree = 0;
    bool tempKnown = false, appKnown = false;
};
inline std::wstring UpdatePlanText(const UpdatePlan& p, bool ar) {
    const auto bytes = [&](uint64_t n) { return n ? FormatBytes(n) : std::wstring(ar ? L"غير متاح" : L"not available"); };
    const std::wstring none = ar ? L"غير متاح" : L"not available";
    std::wstring t = (ar ? L"البرنامج: " : L"Program: ") + p.from + L" \x2192 " + p.to + L"\n";
    if (p.pack) t += (ar ? L"حزمة التعديلات والمكونات: ضمن التحديث، " : L"Mods and components pack: included, ") + FormatBytes(p.pack) +
                     (ar ? L". محتواها لا يُعرف قبل التنزيل.\n" : L". Its contents are not known before the download.\n");
    else t += ar ? L"حزمة التعديلات والمكونات: لا توجد في هذا الإصدار.\n" : L"Mods and components pack: none in this release.\n";
    t += (ar ? L"حجم التنزيل: " : L"Download: ") + bytes(p.installer + p.pack) + L"\n";
    t += (ar ? L"مساحة ملفات النسخة الجديدة (تقدير بحجم الحالية): " : L"Space for the new program files (estimate, same as now): ") + bytes(p.program) + L"\n";
    t += (ar ? L"مساحة نسخة الرجوع: " : L"Kept for going back: ") + bytes(p.program) + L"\n";
    t += (ar ? L"المتاح على قرص البرنامج: " : L"Free on the program drive: ") + (p.appKnown ? FormatBytes(p.appFree) : none) + L"\n";
    t += (ar ? L"المتاح على قرص الملفات المؤقتة: " : L"Free on the temporary drive: ") + (p.tempKnown ? FormatBytes(p.tempFree) : none);
    return t;
}
// The download itself must fit; the pack is also unpacked beside it (about three times its size). Unknown free space does not block.
inline uint64_t DownloadNeeds(const UpdatePlan& p) { return p.installer + p.pack * 4 + (64ull << 20); }

// ---- before a repair of the Thoth files.
inline std::wstring RepairPreviewText(const std::vector<std::wstring>& missing, const std::vector<std::wstring>& changed, size_t total, bool ar) {
    const auto names = [](const std::vector<std::wstring>& v) {
        std::wstring s;
        for (size_t i = 0; i < v.size() && i < 6; ++i) s += (i ? L", " : L"") + v[i];
        return v.size() > 6 ? s + L"..." : s;
    };
    std::wstring t = ar ? L"إصلاح ملفات تحوت؟\n\n" : L"Repair the Thoth files?\n\n";
    if (!missing.empty()) t += (ar ? L"ناقصة وهتتضاف: " : L"Missing, will be added: ") + names(missing) + L"\n";
    if (!changed.empty()) t += (ar ? L"مختلفة وهتتستبدل: " : L"Different, will be replaced: ") + names(changed) + L"\n";
    t += ar ? L"\nهتتكتب كل ملفات الإصدار (" + std::to_wstring(total) + L").\nهيفضل زي ما هو: إعدادات عنخ كور، والجلسات المحفوظة داخل المتصفح، وأي ملف إضافي في المجلد.\nنسخة من المجلد الحالي تتحفظ في Backups الأول. الإلغاء لا يكتب أي شيء."
            : L"\nAll " + std::to_wstring(total) + L" files of this build are written.\nKept as they are: AnkhCore settings, sessions saved inside the browser, and any other file in the folder.\nThe current folder is copied to Backups first. Cancel writes nothing.";
    return t;
}

}  // namespace ak
