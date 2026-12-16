// test_swpack_live.cpp - runs the REAL backend (Windows' zip engine and reg.exe) of eng_swpack.h on a throw-away tree under %TEMP% and one throw-away HKCU key.
// Not part of test_base (that build refuses to start programs). Touches nothing outside %TEMP%\ak_swpack_live and HKCU\Software\AnkhCoreSwpLiveTest.
#include "eng_swpack.h"
#include <chrono>
#include <clocale>
#include <cstdio>
#include <map>
using namespace ak;

static int g_fail = 0, g_pass = 0;
static void Check(bool ok, const char* what) { if (ok) ++g_pass; else { ++g_fail; std::printf("FAIL  %s\n", what); } }
static void Put(const std::wstring& p, const std::string& t) { EnsureDir(DirOf(p)); WriteAll(p, reinterpret_cast<const uint8_t*>(t.data()), t.size()); }

// Names outside the system code page: Arabic, Japanese, an emoji (surrogate pair) and French, in file names, folder names, the program's own folder
// name and the backup folder. Everything goes through SwpLiveBackend, and every file must come back under its exact name with its exact content.
static void UnicodeRoundTrip(const std::wstring& base) {
    const SwpRoots src{base + L"\\u\\PF", base + L"\\u\\PF86", base + L"\\u\\PD", base + L"\\u\\Roam", base + L"\\u\\Local"};
    const SwpRoots dst{base + L"\\ud\\PF", base + L"\\ud\\PF86", base + L"\\ud\\PD", base + L"\\ud\\Roam", base + L"\\ud\\Local"};
    const std::wstring app = L"أداة تجربة";
    const std::vector<std::wstring> rels = { L"tool.exe", L"ملف عربي.txt", L"مجلد فرعي\\إعدادات المستخدم.ini", L"日本語\\設定.cfg", L"emoji \U0001F600.dat", L"Éléphant français.txt", L"percent %TEMP% & (x) 'q'.txt" };
    const auto body = [](size_t i) { return "content-" + std::to_string(i) + std::string(i * 1000, 'z'); };
    const std::wstring prog = src.programFiles + L"\\" + app;
    for (size_t i = 0; i < rels.size(); ++i) Put(prog + L"\\" + rels[i], body(i));
    Put(prog + L"\\Logs\\سجل.log", "log"); Put(prog + L"\\مفتاح.key", "PRIVATE"); Put(prog + L"\\كلمة password.txt", "PRIVATE");
    Put(src.roaming + L"\\" + app + L"\\تفضيلات.json", "{}");

    const SwpBackend be = SwpLiveBackend();
    SwpInput in; in.name = app; in.publisher = L"ناشر"; in.version = L"1"; in.installLocation = prog;
    const SwpApp a = SwpPlanApp(in, src, be);
    Check(a.method == SwpMethod::Capture && a.targets.size() == 2, "unicode: plan finds the program folder and the settings folder");
    const SwpBackupReport br = SwpBackup({a}, base + L"\\نسخ احتياطية", L"unicode", be, "2026-11-28T00:00:00Z", "3.0.4.0", false);
    if (!br.ok) std::printf("unicode backup error: %s\n", WToUtf8(br.error).c_str());
    for (const auto& r : br.apps) if (!r.ok) std::printf("unicode backup: %s\n", WToUtf8(r.message).c_str());
    Check(br.ok && br.apps.size() == 1 && br.apps[0].ok && !br.apps[0].partial && br.apps[0].parts == 2, "unicode: both folders were compressed and verified");
    SwpManifest man; std::wstring er;
    if (!SwpParseManifest(ReadText(br.setDir + L"\\manifest.json"), man, er) || man.apps.size() != 1) { Check(false, "unicode: the manifest holds the program"); return; }
    std::vector<std::string> all; bool listed = true;
    for (const auto& ar : man.apps[0].arts) { std::vector<std::string> names; listed = be.list(br.setDir + L"\\" + ar.file, names) && listed; all.insert(all.end(), names.begin(), names.end()); }
    const auto has = [&](std::wstring w) { for (auto& c : w) if (c == L'\\') c = L'/'; const std::string u = WToUtf8(w); for (const auto& n : all) if (n == u || n == "./" + u) return true; return false; };
    bool exact = true; for (const auto& r : rels) exact = has(r) && exact;
    Check(listed && exact && has(L"تفضيلات.json"), "unicode: list returns every name exactly (UTF-8), so the safety audit sees the real names");
    const SwpRestoreReport rr = SwpRestoreApp(br.setDir, man.apps[0], dst, be, {});
    if (!rr.ok) std::printf("unicode restore error: %s\n", WToUtf8(rr.error).c_str());
    const int want = static_cast<int>(rels.size()) + 1;
    Check(rr.ok && rr.filesRestored == want, "unicode: restore put every file back");
    bool same = true;
    for (size_t i = 0; i < rels.size(); ++i) if (ReadText(dst.programFiles + L"\\" + app + L"\\" + rels[i]) != body(i)) { same = false; std::printf("unicode missing or different: %s\n", WToUtf8(rels[i]).c_str()); }
    Check(same && ReadText(dst.roaming + L"\\" + app + L"\\تفضيلات.json") == "{}", "unicode: restored files have the exact names and content");
    Check(!FileExists(dst.programFiles + L"\\" + app + L"\\مفتاح.key") && !FileExists(dst.programFiles + L"\\" + app + L"\\كلمة password.txt") && !DirExists(dst.programFiles + L"\\" + app + L"\\Logs"), "unicode: excluded files with Arabic names stay out");
    const SwpRestoreReport rr2 = SwpRestoreApp(br.setDir, man.apps[0], dst, be, {});
    Check(rr2.ok && rr2.filesRestored == 0 && rr2.filesSame == want, "unicode: a second restore finds everything identical");
}

// relative path -> content of every file under dir
static std::map<std::wstring, std::string> Tree(const std::wstring& dir) {
    std::map<std::wstring, std::string> t; std::error_code ec;
    for (const auto& e : std::filesystem::recursive_directory_iterator(dir, ec)) if (e.is_regular_file(ec)) t[e.path().wstring().substr(dir.size() + 1)] = ReadText(e.path().wstring());
    return t;
}
// Sets made by 3.0.4: the zip is written here by the exact command 3.0.4 ran (System32 tar.exe -a -c with its --exclude list). Such zips carry no UTF-8
// flag and hold OEM code page names. The new reader must give the same files, names, contents and times as 3.0.4's own `tar -x` did.
static void LegacyTarSet(const std::wstring& base) {
    const std::wstring src = base + L"\\old\\src", zip = base + L"\\old\\program-1.zip", viaTar = base + L"\\old\\viaTar", viaNew = base + L"\\old\\viaNew";
    const std::vector<std::wstring> rels = { L"plain.txt", L"café ü ñ.txt", L"Données\\réglages.ini", L"curly ’quote’ € ™.txt", L"big.dat" };
    for (size_t i = 0; i < rels.size(); ++i) Put(src + L"\\" + rels[i], i == 4 ? std::string(300000, 'q') : "old-" + std::to_string(i));
    std::wstring args = L"-a -c -f \"" + zip + L"\""; for (const auto& e : SwpTarExcludes()) args += L" --exclude=\"" + Utf8ToW(e) + L"\""; args += L" -C \"" + src + L"\" .";
    const DWORD made = Run(SwpSys32(L"tar.exe"), args, true, 600000);
    if (made != 0) { std::printf("note: tar.exe could not build the 3.0.4-style zip on this code page (exit %lu); legacy checks skipped\n", made); return; }
    EnsureDir(viaTar); EnsureDir(viaNew);
    const bool oldOk = Run(SwpSys32(L"tar.exe"), L"-x -f \"" + zip + L"\" -C \"" + viaTar + L"\"", true, 600000) == 0;
    const SwpBackend be = SwpLiveBackend(); std::vector<std::string> names;
    Check(be.list(zip, names) && SwpAuditNames(names) == 0, "3.0.4 set: its zip lists and passes the audit");
    Check(be.extract(zip, viaNew), "3.0.4 set: its zip extracts");
    const auto a = Tree(viaTar), b = Tree(viaNew);
    if (a != b) { for (const auto& [k, v] : a) std::printf("tar: %s\n", WToUtf8(k).c_str()); for (const auto& [k, v] : b) std::printf("new: %s\n", WToUtf8(k).c_str()); }
    Check(oldOk && a.size() == rels.size() && a == b, "3.0.4 set: same names and contents as 3.0.4's own tar -x");
    Check(a.count(L"café ü ñ.txt") && b.count(L"Données\\réglages.ini"), "3.0.4 set: accented names come back exactly");
    bool times = true; std::error_code ec;
    for (const auto& r : rels) { if (!a.count(r)) continue; const auto d = std::filesystem::last_write_time(viaNew + L"\\" + r, ec) - std::filesystem::last_write_time(src + L"\\" + r, ec);
        if (ec || std::chrono::abs(d) > std::chrono::seconds(2)) times = false; }
    Check(times, "3.0.4 set: file times survive (the restore keeps newer live files)");
}

// Hostile and damaged archives, and a file that cannot be read.
static void ArchiveSafety(const std::wstring& base) {
    const SwpBackend be = SwpLiveBackend();
    const std::wstring dir = base + L"\\safe", dest = dir + L"\\a\\b\\dest"; EnsureDir(dest);
    const auto make = [&](const std::string& name) {
        std::vector<ZipItem> items(2); items[0].name = "good.txt"; items[0].data = {'o', 'k'}; items[1].name = name; items[1].data = {'e', 'v', 'i', 'l'};
        std::vector<uint8_t> raw; ZipWrite(items, 0, 0x21, raw); const std::wstring z = dir + L"\\bad.zip"; WriteAll(z, raw.data(), raw.size()); return z; };
    const std::string abs = WToUtf8(Slashes(dir + L"\\abs-evil.txt"));
    for (const std::string& bad : {std::string("../evil.txt"), std::string("sub/../../evil.txt"), std::string("..\\..\\evil.txt"), std::string(".. /evil.txt"), std::string("sub/.. . /evil.txt"), abs, std::string("evil.txt:stream"),
                                   std::string("secret.key"), std::string("Logs/evil.txt"), std::string("مجلد/../../evil.txt")}) {
        const std::wstring z = make(bad); std::vector<std::string> names;
        const bool listed = be.list(z, names); const bool refused = !be.extract(z, dest);
        bool clean = !FileExists(dir + L"\\evil.txt") && !FileExists(dir + L"\\a\\evil.txt") && !FileExists(dir + L"\\a\\b\\evil.txt") && !FileExists(dir + L"\\abs-evil.txt") && !FileExists(dest + L"\\evil.txt") && !FileExists(dest + L"\\secret.key") && !FileExists(dest + L"\\evil.txt");
        const bool ok = listed && SwpAuditNames(names) > 0 && refused && clean;
        if (!ok) std::printf("hostile name not handled: %s (listed %d, refused %d, clean %d)\n", bad.c_str(), listed, refused, clean);
        Check(ok, "safety: a hostile or excluded name fails the audit and the extraction, and nothing is written for it");
    }
    {   // one flipped content byte: the checksum inside the zip must stop the extraction
        const std::wstring z = make("second.txt"); std::vector<uint8_t> raw; ReadAll(z, raw);
        for (size_t i = 0; i + 4 <= raw.size(); ++i) if (memcmp(&raw[i], "evil", 4) == 0) { raw[i] ^= 1; break; }
        WriteAll(z, raw.data(), raw.size()); Check(!be.extract(z, dest), "safety: a damaged entry fails the extraction");
        WriteAll(z, raw.data(), raw.size() / 2); std::vector<std::string> names; Check(!be.list(z, names) || !be.extract(z, dest), "safety: a cut-off zip is refused");
    }
    {   // a file another program holds exclusively is left out and reported as partial, like tar's exit code 1
        const std::wstring s = dir + L"\\locked", z = dir + L"\\locked.zip"; Put(s + L"\\free.txt", "f"); Put(s + L"\\مقفول.dat", "l");
        const HANDLE h = CreateFileW((s + L"\\مقفول.dat").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        const int rc = be.archive(s, z, SwpTarExcludes()); CloseHandle(h);
        std::vector<std::string> names; be.list(z, names);
        Check(rc == 1 && names.size() == 1 && names[0] == "free.txt", "safety: a locked file gives a partial archive without it");
        Check(be.archive(dir + L"\\does-not-exist", z, {}) == 99 && !FileExists(z), "safety: a missing source folder is a failure, not an empty archive");
    }
    {   // a junction inside the source is not followed
        const std::wstring s = dir + L"\\junc", out = dir + L"\\outside", z = dir + L"\\junc.zip"; Put(s + L"\\in.txt", "i"); Put(out + L"\\other.txt", "o");
        Run(SwpSys32(L"cmd.exe"), L"/c mklink /J \"" + s + L"\\link\" \"" + out + L"\"", true, 60000);
        std::vector<std::string> names; const int rc = be.archive(s, z, {}); be.list(z, names);
        Check(DirExists(s + L"\\link") && rc == 0 && names.size() == 1 && names[0] == "in.txt", "safety: a junction is not followed");
        RemoveDirectoryW((s + L"\\link").c_str());
    }
    { const std::string before = setlocale(LC_CTYPE, nullptr); std::vector<std::string> n; be.list(dir + L"\\junc.zip", n);
      Check(before == setlocale(LC_CTYPE, nullptr), "safety: the app's own C locale is not changed"); }
}

int main() {
    wchar_t tmp[MAX_PATH]{}; GetTempPathW(MAX_PATH, tmp);
    const std::wstring base = std::wstring(tmp) + L"ak_swpack_live";
    { std::error_code ec; std::filesystem::remove_all(base, ec); }
    const SwpRoots src{base + L"\\s\\PF", base + L"\\s\\PF86", base + L"\\s\\PD", base + L"\\s\\Roam", base + L"\\s\\Local"};
    const SwpRoots dst{base + L"\\d\\PF", base + L"\\d\\PF86", base + L"\\d\\PD", base + L"\\d\\Roam", base + L"\\d\\Local"};
    Put(src.programFiles + L"\\Live Tool\\livetool.exe", "MZ-live"); Put(src.programFiles + L"\\Live Tool\\sub dir\\data file.dat", std::string(200000, 'x'));
    Put(src.programFiles + L"\\Live Tool\\Logs\\a.log", "log"); Put(src.programFiles + L"\\Live Tool\\my.key", "PRIVATE");
    Put(src.roaming + L"\\Live Tool\\settings.ini", "[s]\r\na=1"); Put(src.roaming + L"\\Live Tool\\Cache\\c.bin", "cache"); Put(src.roaming + L"\\Live Tool\\Login Data", "pwd");
    Put(src.programData + L"\\Live Tool\\config.cfg", "cfg"); Put(src.local + L"\\Live Tool\\state.json", "{}");
    const wchar_t* regPath = L"Software\\AnkhCoreSwpLiveTest";
    RegDeleteTreeW(HKEY_CURRENT_USER, regPath);
    HKEY hk{}; RegCreateKeyExW(HKEY_CURRENT_USER, regPath, 0, nullptr, 0, KEY_WRITE, nullptr, &hk, nullptr); const wchar_t* val = L"hello"; RegSetValueExW(hk, L"v", 0, REG_SZ, reinterpret_cast<const BYTE*>(val), 12); RegCloseKey(hk);

    const SwpBackend be = SwpLiveBackend();
    // an app whose registry key is the throw-away key: name "AnkhCoreSwpLiveTest" would not match the folder, so plan with the real name and add the key by hand
    SwpInput in; in.name = L"Live Tool"; in.publisher = L"Live Inc"; in.version = L"1"; in.installLocation = src.programFiles + L"\\Live Tool";
    SwpApp a = SwpPlanApp(in, src, be);
    Check(a.method == SwpMethod::Capture && a.targets.size() == 4, "live: plan finds the program folder and three settings folders");
    a.regKeys.push_back(L"HKEY_CURRENT_USER\\Software\\AnkhCoreSwpLiveTest");
    const SwpBackupReport br = SwpBackup({a}, base + L"\\out", L"live", be, "2026-11-24T00:00:00Z", "3.0.1.0", false);
    if (!br.ok) std::printf("backup error: %ls\n", br.error.c_str());
    Check(br.ok && br.apps.size() == 1 && br.apps[0].ok && br.apps[0].parts == 5, "live: tar and reg produced five verified parts");
    for (const auto& n : br.notes) std::printf("note: %ls\n", n.c_str());
    SwpManifest man; std::wstring er;
    Check(SwpParseManifest(ReadText(br.setDir + L"\\manifest.json"), man, er) && man.apps.size() == 1, "live: manifest is readable");
    if (man.apps.empty()) { std::printf("%s\n", "no manifest, stopping"); return 1; }
    { std::vector<std::string> names; bool leak = false;
      for (auto& ar : man.apps[0].arts) if (ar.type == "files") { be.list(br.setDir + L"\\" + ar.file, names); for (auto& n : names) if (n.find("Logs") != std::string::npos || n.find("Cache") != std::string::npos || n.find("Login") != std::string::npos || n.find(".key") != std::string::npos) leak = true; }
      Check(!leak && SwpAuditNames(names) == 0, "live: tar's --exclude kept caches, logs, credentials and keys out (audited)"); }
    RegDeleteTreeW(HKEY_CURRENT_USER, regPath);
    const SwpRestoreReport rr = SwpRestoreApp(br.setDir, man.apps[0], dst, be, {});
    if (!rr.ok) std::printf("restore error: %ls\n", rr.error.c_str());
    Check(rr.ok && rr.filesRestored == 5 && rr.regImported == 1, "live: restore extracted and merged every file and imported the key");
    Check(ReadText(dst.programFiles + L"\\Live Tool\\livetool.exe") == "MZ-live" && ReadText(dst.programFiles + L"\\Live Tool\\sub dir\\data file.dat") == std::string(200000, 'x') && ReadText(dst.roaming + L"\\Live Tool\\settings.ini") == "[s]\r\na=1", "live: restored files are identical, including a folder name with a space");
    Check(!FileExists(dst.programFiles + L"\\Live Tool\\my.key") && !FileExists(dst.roaming + L"\\Live Tool\\Login Data"), "live: excluded files were not restored");
    wchar_t buf[32]{}; DWORD sz = sizeof(buf); const LONG gv = RegGetValueW(HKEY_CURRENT_USER, regPath, L"v", RRF_RT_REG_SZ, nullptr, buf, &sz);
    Check(gv == ERROR_SUCCESS && std::wstring(buf) == L"hello", "live: the registry value came back after reg import");
    const SwpRestoreReport rr2 = SwpRestoreApp(br.setDir, man.apps[0], dst, be, {});
    Check(rr2.ok && rr2.filesSame == 5 && rr2.filesRestored == 0, "live: a second restore finds everything identical (tar kept the timestamps and content)");
    RegDeleteTreeW(HKEY_CURRENT_USER, regPath);
    UnicodeRoundTrip(base);
    LegacyTarSet(base);
    ArchiveSafety(base);
    { std::error_code ec; std::filesystem::remove_all(base, ec); }
    std::printf("%s (%d passed)\n", g_fail ? "FAILED" : "ALL PASSED", g_pass);
    return g_fail ? 1 : 0;
}
