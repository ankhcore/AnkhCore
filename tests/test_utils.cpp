// Tests for the 3.1 utility engines (src\util). Real files, only inside a fresh folder under %TEMP%.
// Build + run: tools\test_utils.cmd
#include "base.h"
#include "util/file_architect.h"
#include "util/bulk_renamer.h"
#include "util/duplicate_finder.h"
#include "util/folder_compare.h"
#include "util/storage_analyzer.h"
#include "util/file_unlocker.h"
#include "util/access_control.h"
#include "util/image_converter.h"
#include "util/metadata_inspector.h"
#include "util/archive_manager.h"
#include "util/autocare.h"
#include "util/registry_care.h"
#include "util/deep_scan.h"
#include "util/health_report.h"
#include <taskschd.h>
#pragma comment(lib, "taskschd.lib")
#include <cstdio>
using namespace ak;
using namespace ak::util;

static int fails = 0, passes = 0;
static void Check(bool ok, const char* name) { if (ok) ++passes; else { ++fails; std::printf("FAIL  %s\n", name); } }

static std::wstring g_root;
static std::wstring P(const std::wstring& rel) { return JoinPath(g_root, rel); }
static void Put(const std::wstring& rel, const std::string& text) {
    const std::wstring p = P(rel);
    MakeDirs(ParentOf(p), nullptr);
    WriteAll(Long(p), reinterpret_cast<const uint8_t*>(text.data()), text.size());
}
static std::string Get(const std::wstring& rel) {
    std::vector<uint8_t> v;
    return ReadAll(Long(P(rel)), v) ? std::string(v.begin(), v.end()) : std::string("<missing>");
}
static bool Has(const std::wstring& rel) { return PathTaken(P(rel)); }
static void Wipe(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(Long(JoinPath(dir, L"*")).c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            const std::wstring p = JoinPath(dir, n);
            SetFileAttributesW(Long(p).c_str(), FILE_ATTRIBUTE_NORMAL | (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY));
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { RemoveDirectoryW(Long(p).c_str()); DeleteFileW(Long(p).c_str()); }
            else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) Wipe(p);
            else DeleteFileW(Long(p).c_str());
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    RemoveDirectoryW(Long(dir).c_str());
}
static bool MakeJunction(const std::wstring& link, const std::wstring& target) {
    std::wstring cmd = L"cmd.exe /c mklink /J \"" + link + L"\" \"" + target + L"\" >nul";
    STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, 10000);
    DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code == 0;
}
static const RenItem* Item(const RenPlan& p, const wchar_t* name) {
    for (const auto& it : p.items) if (NameOf(it.from) == name) return &it;
    return nullptr;
}

static void CoreTests() {
    Check(ValidFileName(L"photo (2).jpg") && ValidFileName(L".gitignore"), "ordinary names are valid");
    Check(!ValidFileName(L"a\\b") && !ValidFileName(L"a:b") && !ValidFileName(L"..") && !ValidFileName(L"x.") && !ValidFileName(L"x ") &&
          !ValidFileName(L"CON.txt") && !ValidFileName(L"lpt1") && !ValidFileName(L""), "unsafe and reserved names are refused");
    ProtectedRoots r; r.trees = { L"C:\\Windows", L"C:\\Program Files" }; r.exact = { L"C:\\Users", L"C:\\Users\\me" };
    Check(!ProtectedReason(L"C:\\", r).empty() && !ProtectedReason(L"D:\\", r).empty(), "a drive root is protected");
    Check(!ProtectedReason(L"c:\\windows\\System32", r).empty() && !ProtectedReason(L"C:\\Program Files", r).empty(), "system trees are protected");
    Check(!ProtectedReason(L"C:\\Users\\me", r).empty() && ProtectedReason(L"C:\\Users\\me\\Downloads", r).empty(), "the profile root is protected, folders inside it are not");
    Check(ProtectedReason(L"C:\\Windows.old stuff", r).empty() && ProtectedReason(L"D:\\Photos", r).empty(), "a similar name is not a protected tree");
    Check(!ProtectedReason(FullPath(L"C:\\Photos\\..\\Windows"), r).empty(), "dot-dot cannot walk into a protected tree");
    FileStamp fat1; fat1.ok = true; fat1.size = 5; fat1.mtime = 9; FileStamp fat2 = fat1;
    Check(StableIdFileSystem(L"NTFS") && !StableIdFileSystem(L"exFAT") && !StableIdFileSystem(L"FAT32"), "which file systems keep file ids");
    Check(SameFileStamp(fat1, fat2) && !OneFileOnDisk(fat1, fat2), "without ids two equal-looking files are not taken for one file");
    const ProtectedRoots sys = SystemProtectedRoots();
    Check(!ProtectedReason(WinDir(), sys).empty() && !ProtectedReason(SysDir(), sys).empty() && !ProtectedReason(KnownFolder(FOLDERID_Profile), sys).empty(), "the real system folders are protected");
    Check(!CheckWorkFolder(P(L"does-not-exist"), {}).empty(), "a missing folder is refused");
}

static void ArchitectTests() {
    Put(L"arch\\a.jpg", "A"); Put(L"arch\\b.PDF", "B"); Put(L"arch\\c.zip", "C"); Put(L"arch\\d.xyz", "D");
    Put(L"arch\\desktop.ini", "ini"); Put(L"arch\\e.crdownload", "half"); Put(L"arch\\Images\\a.jpg", "OLDER");
    Put(L"arch\\sub\\f.mp3", "F"); Put(L"arch\\skip\\g.jpg", "G"); Put(L"arch\\noext", "N");
    ArchOptions o;
    ArchPlan p = PlanOrganize(P(L"arch"), o, {});
    Check(p.error.empty() && p.items.size() == 5 && p.leftAlone == 2 && p.bytes == 5, "preview: five files, desktop.ini and a half download stay");
    Check(Has(L"arch\\a.jpg") && !Has(L"arch\\Documents"), "the preview changes nothing");
    const ArchResult run = ExecuteOrganize(p, P(L"hist"));
    Check(run.error.empty() && run.moved == 5 && run.skipped.empty(), "organize moves the five files");
    Check(Get(L"arch\\Images\\a.jpg") == "OLDER" && Get(L"arch\\Images\\a (2).jpg") == "A", "a name conflict never overwrites");
    Check(Has(L"arch\\Documents\\b.PDF") && Has(L"arch\\Archives\\c.zip") && Has(L"arch\\Other\\d.xyz") && Has(L"arch\\Other\\noext"), "files land in their categories");
    Check(Has(L"arch\\sub\\f.mp3"), "sub-folders are left alone unless asked");
    const UndoReport u = UndoJournal(run.journalPath);
    Check(u.journalOk && u.restored == 5 && u.skipped.empty(), "undo restores all five");
    Check(Get(L"arch\\a.jpg") == "A" && Get(L"arch\\Images\\a.jpg") == "OLDER" && !Has(L"arch\\Documents") && !Has(L"arch\\Other") && Has(L"arch\\Images"),
          "undo removes only the folders it created");
    Check(UndoJournal(run.journalPath).restored == 0, "a second undo does nothing");

    o.recursive = true; o.excludedFolders = { L"skip" };
    for (auto& c : o.categories) { if (c.id == L"documents") c.enabled = false; if (c.id == L"audio") c.folder = L"Music"; if (c.id == L"images") c.exts.insert(L"xyz"); }
    o.excludedExts = { L"zip" };
    p = PlanOrganize(P(L"arch"), o, {});
    bool pdf = false, zip = false, skipped = false, music = false, custom = false, resorted = false;
    for (const auto& it : p.items) {
        pdf |= EndsWithI(it.from, L"b.PDF"); zip |= EndsWithI(it.from, L"c.zip"); skipped |= EndsWithI(it.from, L"g.jpg");
        music |= EndsWithI(it.to, L"\\Music\\f.mp3"); custom |= EndsWithI(it.to, L"\\Images\\d.xyz"); resorted |= EndsWithI(it.from, L"Images\\a.jpg");
    }
    Check(p.error.empty() && !pdf && !zip && !skipped && !resorted, "switched-off category, excluded extension, excluded folder and sorted files stay");
    Check(music && custom, "a renamed category folder and a custom extension rule apply");

    ArchOptions bad; bad.categories[0].folder = L"..\\..\\escape";
    Check(!PlanOrganize(P(L"arch"), bad, {}).error.empty(), "a category folder cannot escape the chosen folder");

    Put(L"arch2\\one.jpg", "1"); Put(L"arch2\\two.jpg", "2"); Put(L"arch2\\three.jpg", "3");
    const ArchPlan p2 = PlanOrganize(P(L"arch2"), ArchOptions{}, {});
    Put(L"arch2\\two.jpg", "2 changed after preview");
    const ArchResult r2 = ExecuteOrganize(p2, P(L"hist"));
    Check(r2.moved == 2 && r2.skipped.size() == 1 && Has(L"arch2\\two.jpg"), "a file changed after the preview is not moved");
    Put(L"arch2\\Images\\one.jpg", "edited since");
    Put(L"arch2\\three.jpg", "new file with the old name");
    const UndoReport u2 = UndoJournal(r2.journalPath);
    Check(u2.restored == 0 && u2.skipped.size() == 2, "undo refuses a changed file and an occupied original name");
    Check(Get(L"arch2\\three.jpg") == "new file with the old name" && Get(L"arch2\\Images\\one.jpg") == "edited since", "undo overwrites nothing");

    Put(L"arch3\\x.jpg", "x"); Put(L"arch3\\y.jpg", "y"); Put(L"arch3\\z.jpg", "z");
    std::atomic<bool> stop{ false };
    const ArchResult r3 = ExecuteOrganize(PlanOrganize(P(L"arch3"), ArchOptions{}, {}), P(L"hist"), &stop, [&](size_t done, size_t) { if (done == 1) stop = true; });
    Check(r3.cancelled && r3.moved == 1 && UndoJournal(r3.journalPath).restored == 1 && Has(L"arch3\\x.jpg"), "cancel stops between files and the part done can be undone");
    std::atomic<bool> already{ true };
    Check(!PlanOrganize(P(L"arch3"), ArchOptions{}, {}, &already).error.empty(), "a cancelled preview gives no plan");

    Put(L"outside\\secret.jpg", "keep"); Put(L"arch4\\own.jpg", "own");
    if (MakeJunction(P(L"arch4\\link"), P(L"outside"))) {
        ArchOptions deep; deep.recursive = true;
        const ArchPlan p4 = PlanOrganize(P(L"arch4"), deep, {});
        Check(p4.items.size() == 1 && p4.walk.links == 1, "a junction is never followed");
        ProtectedRoots guard; guard.trees = { RealPath(P(L"outside")) };
        Check(!CheckWorkFolder(P(L"arch4\\link"), guard).empty(), "a junction cannot be used to reach a protected folder");
    } else Check(false, "the test junction could not be created");

    std::wstring deepDir = L"long";
    for (int i = 0; i < 7; ++i) deepDir += L"\\" + std::wstring(45, L'd');
    Put(deepDir + L"\\far.jpg", "far");
    const ArchPlan pl = PlanOrganize(P(deepDir), ArchOptions{}, {});
    const ArchResult rl = ExecuteOrganize(pl, P(L"hist"));
    Check(rl.moved == 1 && Has(deepDir + L"\\Images\\far.jpg") && UndoJournal(rl.journalPath).restored == 1, "paths longer than 260 characters work");
}

static void RenamerTests() {
    Put(L"ren\\file10.jpg", "ten"); Put(L"ren\\file2.jpg", "two"); Put(L"ren\\file1.jpg", "one"); Put(L"ren\\notes.txt", "n");
    const std::vector<std::wstring> jpgs{ P(L"ren\\file10.jpg"), P(L"ren\\file2.jpg"), P(L"ren\\file1.jpg"), P(L"ren\\notes.txt") };
    RenRules r; r.pattern = L"Project_{n:3}"; r.onlyExts = { L"jpg" };
    RenPlan p = PlanRename(jpgs, r, {});
    Check(p.CanRun() && p.items.size() == 3 && Item(p, L"file2.jpg") && Item(p, L"file2.jpg")->newName == L"Project_002.jpg" &&
          Item(p, L"file10.jpg")->newName == L"Project_003.jpg", "numbering follows the natural order and the extension filter");
    const RenResult run = ExecuteRename(p, P(L"hist"));
    Check(run.error.empty() && run.renamed == 3 && Get(L"ren\\Project_001.jpg") == "one" && Get(L"ren\\Project_003.jpg") == "ten", "rename runs");
    Check(UndoJournal(run.journalPath).skipped.empty() && Get(L"ren\\file1.jpg") == "one" && Get(L"ren\\file10.jpg") == "ten" && !Has(L"ren\\Project_001.jpg"), "rename undo");

    // A chain: 1 -> 2 and 2 -> 3, which only works through temporary names.
    Put(L"chain\\1.txt", "first"); Put(L"chain\\2.txt", "second");
    RenRules shift; shift.pattern = L"{n}"; shift.numberStart = 2;
    p = PlanRename({ P(L"chain\\1.txt"), P(L"chain\\2.txt") }, shift, {});
    const RenResult chained = ExecuteRename(p, P(L"hist"));
    Check(chained.renamed == 2 && Get(L"chain\\2.txt") == "first" && Get(L"chain\\3.txt") == "second" && !Has(L"chain\\1.txt"), "a chain of names renames correctly");
    Check(UndoJournal(chained.journalPath).skipped.empty() && Get(L"chain\\1.txt") == "first" && Get(L"chain\\2.txt") == "second", "a chain undoes correctly");

    RenRules same; same.pattern = L"same";
    p = PlanRename({ P(L"ren\\file1.jpg"), P(L"ren\\file2.jpg") }, same, {});
    Check(!p.CanRun() && p.problems == 2 && !ExecuteRename(p, P(L"hist")).error.empty() && Has(L"ren\\file1.jpg"), "two files with one new name are refused");
    RenRules taken; taken.find = L"file1"; taken.replaceWith = L"file2";
    p = PlanRename({ P(L"ren\\file1.jpg") }, taken, {});
    Check(p.items.size() == 1 && p.items[0].status == RenStatus::Collision, "an existing file's name is refused");
    RenRules invalid; invalid.prefix = L"a?";
    Check(PlanRename({ P(L"ren\\file1.jpg") }, invalid, {}).items[0].status == RenStatus::Invalid, "an invalid character is refused");
    RenRules escape; escape.prefix = L"..\\";
    Check(!PlanRename({ P(L"ren\\file1.jpg") }, escape, {}).CanRun(), "a new name cannot move a file elsewhere");
    RenRules badRe; badRe.regex = L"([";
    Check(!PlanRename({ P(L"ren\\file1.jpg") }, badRe, {}).error.empty(), "a bad regular expression is reported");
    RenRules badToken; badToken.pattern = L"{nope}";
    Check(!PlanRename({ P(L"ren\\file1.jpg") }, badToken, {}).error.empty(), "an unknown token is reported");
    RenRules re; re.regex = L"file(\\d+)"; re.regexWith = L"img-$1"; re.suffix = L"_v"; re.extCase = RenCase::Upper;
    Check(PlanRename({ P(L"ren\\file10.jpg") }, re, {}).items[0].newName == L"img-10_v.JPG", "regex, suffix and extension case");
    Check(ApplyCase(L"my holiday-photo_one", RenCase::Title) == L"My Holiday-Photo_One", "title case");
    RenRules dated; dated.pattern = L"{date:yyyyMMdd}_{name}";
    const std::wstring n = PlanRename({ P(L"ren\\file1.jpg") }, dated, {}).items[0].newName;
    Check(n.size() == std::wstring(L"20260101_file1.jpg").size() && n.substr(0, 2) == L"20", "date based naming");
    Put(L"case\\readme.TXT", "r");
    RenRules up; up.nameCase = RenCase::Upper; up.extCase = RenCase::Lower;
    const RenResult c = ExecuteRename(PlanRename({ P(L"case\\readme.TXT") }, up, {}), P(L"hist"));
    const auto names = ListDir(P(L"case"), false);
    Check(c.renamed == 1 && names.size() == 1 && names[0] == L"README.txt", "a change of letter case only");

    Put(L"stop\\a.txt", "a"); Put(L"stop\\b.txt", "b"); Put(L"stop\\c.txt", "c");
    RenRules pre; pre.prefix = L"new_";
    std::atomic<bool> stop{ false };
    const RenResult s = ExecuteRename(PlanRename({ P(L"stop\\a.txt"), P(L"stop\\b.txt"), P(L"stop\\c.txt") }, pre, {}), P(L"hist"), &stop,
                                      [&](size_t done, size_t) { if (done == 1) stop = true; });
    Check(s.cancelled && s.renamed == 0 && ListDir(P(L"stop"), false) == std::vector<std::wstring>({ L"a.txt", L"b.txt", L"c.txt" }), "cancel puts every name back");
    ProtectedRoots guard; guard.trees = { RealPath(P(L"stop")) };
    Check(!PlanRename({ P(L"stop\\a.txt") }, pre, guard).error.empty(), "files in a protected folder are not renamed");
}

static void DuplicateTests() {
    std::string big(200000, 'q');
    std::string bigOther = big; bigOther[150000] = 'z';   // same size and same first 64 KB
    Put(L"dup\\a\\big1.bin", big); Put(L"dup\\b\\big2.bin", big); Put(L"dup\\b\\big3.bin", bigOther);
    Put(L"dup\\a\\same-name.txt", "alpha"); Put(L"dup\\b\\same-name.txt", "bravo");
    Put(L"dup\\a\\s1.txt", "twin"); Put(L"dup\\b\\=s2.txt", "twin"); Put(L"dup\\b\\s3.txt", "twin");
    Put(L"dup\\a\\empty1", ""); Put(L"dup\\b\\empty2", "");
    DupReport r = FindDuplicates({ P(L"dup"), P(L"dup\\a") }, DupOptions{}, {});
    Check(r.error.empty() && r.groups.size() == 2, "two groups: contents decide, not names; empty files ignored");
    Check(r.groups.size() == 2 && r.groups[0].files.size() == 2 && r.groups[0].size == big.size() && r.groups[1].files.size() == 3,
          "large files differing after 64 KB are not duplicates; overlapping folders count once");
    Check(r.reclaimable == big.size() + 8, "reclaimable space");
    const std::string csv = DuplicateReportCsv(r);
    Check(csv.find("Group,Size in bytes,SHA-256,Path") != std::string::npos && csv.find("big1.bin") != std::string::npos, "report export");
    Check(CsvField(L"=cmd(1)") == L"\"'=cmd(1)\"" && CsvField(L"a\"b") == L"\"a\"\"b\"", "the report cannot inject a spreadsheet formula");

    if (CreateHardLinkW(P(L"dup\\a\\hard.bin").c_str(), P(L"dup\\a\\big1.bin").c_str(), nullptr)) {
        const DupReport h = FindDuplicates({ P(L"dup") }, DupOptions{}, {});
        Check(h.hardLinks == 1 && h.groups.size() == 2 && h.groups[0].files.size() == 2, "a hard link is not a duplicate");
        DeleteFileW(P(L"dup\\a\\hard.bin").c_str());
    }
    HANDLE busy = CreateFileW(P(L"dup\\a\\s1.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    const DupReport b = FindDuplicates({ P(L"dup") }, DupOptions{}, {});
    Check(b.inUse == 1 && b.groups.size() == 2 && b.groups[1].files.size() == 2, "a file being written is left out");
    CloseHandle(busy);
    DupOptions minimum; minimum.minSize = 1000;
    Check(FindDuplicates({ P(L"dup") }, minimum, {}).groups.size() == 1, "size filter");
    ProtectedRoots guard; guard.trees = { RealPath(P(L"dup\\b")) };
    Check(!FindDuplicates({ P(L"dup\\b") }, DupOptions{}, guard).error.empty() && FindDuplicates({ P(L"dup") }, DupOptions{}, guard).groups.empty(),
          "protected folders are not scanned");

    r = FindDuplicates({ P(L"dup") }, DupOptions{}, {});
    auto quarantine = [](const std::wstring&) { return P(L"quarantine"); };
    std::vector<std::set<size_t>> all(r.groups.size()); all[1] = { 0, 1, 2 };
    const QuarantineResult refused = QuarantineDuplicates(r.groups, all, P(L"hist"), quarantine, {});
    Check(!refused.error.empty() && refused.moved == 0 && Has(L"dup\\a\\s1.txt"), "selecting every copy is refused");
    std::vector<std::set<size_t>> some(r.groups.size()); some[0] = { 1 }; some[1] = { 1, 2 };
    const std::wstring big2 = r.groups[0].files[1].path;
    const QuarantineResult q = QuarantineDuplicates(r.groups, some, P(L"hist"), quarantine, {});
    Check(q.error.empty() && q.moved == 3 && !PathTaken(big2), "selected duplicates move to quarantine");
    const UndoReport u = UndoJournal(q.journalPath);
    Check(u.restored == 3 && u.skipped.empty() && PathTaken(big2) && !Has(L"quarantine"), "quarantine restores everything");

    // The kept copy changes after the scan: the other one must not move, or the only copy of that content would be gone.
    std::vector<std::set<size_t>> one(r.groups.size()); one[0] = { 1 };
    const std::wstring kept = r.groups[0].files[0].path;
    std::string changed = big; changed[0] = 'X';
    WriteAll(kept, reinterpret_cast<const uint8_t*>(changed.data()), changed.size());
    const QuarantineResult q2 = QuarantineDuplicates(r.groups, one, P(L"hist"), quarantine, {});
    Check(q2.moved == 0 && q2.skipped.size() == 1 && PathTaken(big2), "the last unchanged copy is never moved");
    std::atomic<bool> stop{ true };
    Check(FindDuplicates({ P(L"dup") }, DupOptions{}, {}, &stop).cancelled, "scan cancel");
}

static void CompareTests() {
    Put(L"cmp\\A\\same.txt", "same"); Put(L"cmp\\B\\same.txt", "same");
    Put(L"cmp\\A\\diff.txt", "aaaa"); Put(L"cmp\\B\\diff.txt", "bbbb");
    Put(L"cmp\\A\\deep\\only-a.txt", "A"); Put(L"cmp\\B\\only-b.txt", "B");
    CmpReport r = CompareFolders(P(L"cmp\\A"), P(L"cmp\\B"), CmpOptions{});
    Check(r.error.empty() && r.onlyA == 1 && r.onlyB == 1 && r.same == 1 && r.different == 1, "compare by content");
    Check(r.dirsOnlyA.size() == 1 && r.dirsOnlyA[0] == L"deep" && r.dirsOnlyB.empty(), "missing folders");
    Check(!CompareFolders(P(L"cmp"), P(L"cmp\\A"), CmpOptions{}).error.empty(), "nested folders are refused");
    const auto plan = PlanCopyMissing(r, true);
    Check(plan.size() == 1 && !Has(L"cmp\\B\\deep"), "the sync preview lists only missing files and changes nothing");
    const CopyResult c = ExecuteCopy(plan, {});
    Check(c.copied == 1 && Get(L"cmp\\B\\deep\\only-a.txt") == "A" && Get(L"cmp\\B\\diff.txt") == "bbbb", "copy missing never touches differing files");
    const CopyResult again = ExecuteCopy(plan, {});
    Check(again.copied == 0 && again.skipped.size() == 1, "copy never overwrites");
}

#include "test_utils_more.inl"
#include "test_utils_care.inl"
#include "test_utils_registry.inl"
#include "test_utils_deepscan.inl"
#include "test_utils_repair.inl"
#include "test_utils_report.inl"

// `--scan-registry`: the real Registry Care scan of this computer, printed. Reads only.
static int ScanThisComputer() {
    const RegScanReport r = ScanRegistry(LiveRegEnv());
    std::printf("checked %zu, findings %zu, installer-managed %zu, cannot be verified %zu\n", r.checked, r.findings.size(), r.installerManaged, r.unverifiable);
    for (const auto& f : r.findings)
        std::printf("%-6ls | %ls | %ls\n         %ls\n         %ls\n", f.Confidence().c_str(), RegKindName(f.kind), f.Path().c_str(), f.currentValue.c_str(), f.reason.c_str());
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    // Child mode for the unlocker test: hold a file open until ended (30 s at most).
    if (argc == 4 && wcscmp(argv[1], L"--hold") == 0) {
        HANDLE f = CreateFileW(argv[2], GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, argv[3]);
        if (f != INVALID_HANDLE_VALUE && ready) SetEvent(ready);
        Sleep(30000);
        return 0;
    }
    if (argc == 2 && wcscmp(argv[1], L"--scan-registry") == 0) { SetConsoleOutputCP(CP_UTF8); return ScanThisComputer(); }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (argc == 2 && wcscmp(argv[1], L"--deepscan") == 0) { SetConsoleOutputCP(CP_UTF8); _wsetlocale(LC_ALL, L".UTF-8"); return DeepScanThisComputer(); }
    if (argc == 2 && wcscmp(argv[1], L"--repair-checks") == 0) { SetConsoleOutputCP(CP_UTF8); _wsetlocale(LC_ALL, L".UTF-8"); return RepairChecksThisComputer(); }
    if (argc == 3 && wcscmp(argv[1], L"--report") == 0) { SetConsoleOutputCP(CP_UTF8); _wsetlocale(LC_ALL, L".UTF-8"); return ReportThisComputer(argv[2]); }
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    wchar_t longTemp[MAX_PATH];
    if (!GetLongPathNameW(temp, longTemp, MAX_PATH)) wcscpy_s(longTemp, temp);
    g_root = FullPath(std::wstring(longTemp) + L"ankh-util-tests-" + std::to_wstring(GetCurrentProcessId()));
    Wipe(g_root);
    if (!MakeDirs(g_root, nullptr)) { std::printf("cannot create the test folder\n"); return 1; }
    g_root = RealPath(g_root);
    CoreTests();
    ArchitectTests();
    RenamerTests();
    DuplicateTests();
    CompareTests();
    StorageTests();
    UnlockerTests();
    AccessTests();
    ImageTests();
    MetadataTests();
    ArchiveTests();
    CleanerTests();
    AutoCareTests();
    RegistryTests();
    DeepScanTests();
    RepairTests();
    ReportTests();
    Wipe(g_root);
    std::printf("%s (%d passed, %d failed)\n", fails ? "FAILED" : "ALL PASSED", passes, fails);
    return fails ? 1 : 0;
}
