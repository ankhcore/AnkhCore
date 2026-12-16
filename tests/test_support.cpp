#include "compat.h"
#include "component_health.h"
#include "install_check.h"
#include "redact.h"
#include <cassert>
#include <cstdio>
#include <fstream>
int main() {
    using namespace ak;
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / (L"ankh-support-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    assert(fs::create_directory(dir));
    const std::wstring root = dir.wstring();

    // states: unknown is its own state, and neither unknown nor off can be restarted
    assert(std::wstring(CompStateText(CompState::Unknown)) == L"Unknown");
    assert(std::wstring(CompStateText(CompState::Missing)) == L"Not installed (optional)" && std::wstring(CompStateText(CompState::Off)) == L"Off");
    assert(!CanRestart(CompState::Missing));
    assert(CanRestart(CompState::Ok) && CanRestart(CompState::Problem) && !CanRestart(CompState::Off) && !CanRestart(CompState::Unknown));
    const auto line = ComponentLine({L"Part", CompState::Unknown, L"", L"", L""});
    assert(line == L"Part  |  Unknown  |  source: none  |  checked never");

    // processor share: only two samples of the same process compare, and the duration is stated
    const UsageSample a{7, 100, 1000, 0}, b{7, 100, 11000, 20000000};
    double seconds = 0;
    assert(std::abs(UsageCpu(a, b, 4, seconds) - 5.0) < 1e-9 && seconds == 10);
    assert(UsageCpu({}, b, 4, seconds) < 0 && UsageCpu({7, 101, 1000, 0}, b, 4, seconds) < 0);
    assert(UsageText(a, b, 4, 5 * 1048576, 9 * 1048576) == L"CPU 5.00% over 10 s  |  private 5 MiB  |  working set 9 MiB (includes shared pages)");
    assert(UsageText({}, b, 4, 0, 0).find(L"check again") != std::wstring::npos);

    // installed files: no list is unknown; missing, changed and another version are reported; nothing is written
    assert(!CheckInstalled(root, L"1.0").known);
    auto put = [](const std::wstring& p, const char* v) { std::ofstream(p.c_str(), std::ios::binary) << v; };
    auto read = [](const std::wstring& p) { std::ifstream in(p.c_str(), std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); };
    assert(fs::create_directory(dir / L"app") && fs::create_directory(dir / L"app" / L"sub"));
    const std::wstring app = root + L"\\app";
    put(app + L"\\a.bin", "alpha"); put(app + L"\\sub\\b.bin", "beta");
    assert(WriteInstalledList(app, L"1.0", {{L"a.bin", Sha256File(app + L"\\a.bin")}, {L"sub\\b.bin", Sha256File(app + L"\\sub\\b.bin")}}));
    assert(CheckInstalled(app, L"1.0").Clean() && CheckInstalled(app, L"1.0").total == 2);
    auto other = CheckInstalled(app, L"2.0");
    assert(other.known && !other.versionMatches && !other.Clean());
    put(app + L"\\a.bin", "damaged"); assert(fs::remove(dir / L"app" / L"sub" / L"b.bin"));
    const auto c = CheckInstalled(app, L"1.0");
    assert(c.changed == std::vector<std::wstring>{L"a.bin"} && c.missing == std::vector<std::wstring>{L"sub\\b.bin"});
    assert(read(app + L"\\a.bin") == "damaged" && !fs::exists(dir / L"app" / L"sub" / L"b.bin"));
    const std::string list = read(app + L"\\installed-files.sha256");
    put(app + L"\\installed-files.sha256", list.substr(0, list.size() - 4).c_str());   // cut off
    assert(!CheckInstalled(app, L"1.0").known);
    put(app + L"\\installed-files.sha256", ("version=1.0\n" + std::string(64, '0') + "  ..\\outside\n").c_str());
    assert(!CheckInstalled(app, L"1.0").known);

    // backup before repair: verified copy, never into an earlier backup, nothing to keep is fine
    put(app + L"\\sub\\b.bin", "beta");
    assert(BackupFolderVerified(app, root + L"\\backup") && read(root + L"\\backup\\sub\\b.bin") == "beta");
    assert(!BackupFolderVerified(app, root + L"\\backup"));
    assert(BackupFolderVerified(root + L"\\absent", root + L"\\backup2"));
    HANDLE lock = CreateFileW((app + L"\\a.bin").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(lock != INVALID_HANDLE_VALUE && !BackupFolderVerified(app, root + L"\\backup3"));
    CloseHandle(lock);

    // the report: secrets, names, personal paths, addresses
    const RedactIdentity id{"C:\\Users\\Sample Person", "Sample Person", "SAMPLEPC"};
    const std::string dirty =
        "log C:\\Users\\Sample Person\\Desktop\\x.txt on samplepc\r\n"
        "  \"anubis.geminiKey.dp\": \"AQAAANCMnd8BFdERjHoAwE\",\r\n"
        "  \"path\": \"C:\\\\Users\\\\Sample Person\\\\AppData\",\r\n"
        "key AIzaSyA1234567890abcdefghijklmnopqrstu and Bearer abcdefghijklmnop\n"
        "mail someone@example.com url https://example.com/a?token=123#frag\n"
        "  \"anubis.userName\": \"Someone\",\n"
        "CPU 12% stays\n";
    const std::string clean = RedactText(dirty, id);
    for (const char* gone : {"Sample Person", "samplepc", "AQAAANCM", "AIzaSy", "abcdefghijklmnop", "someone@", "token=123", "\"Someone\""})
        assert(clean.find(gone) == std::string::npos);
    assert(clean.find("%USERPROFILE%\\Desktop\\x.txt") != std::string::npos && clean.find("CPU 12% stays") != std::string::npos);
    assert(clean.find("\"anubis.geminiKey.dp\": \"[removed]\"") != std::string::npos);
    assert(clean.find("https://example.com/a?[removed]") != std::string::npos);
    assert(RedactText(std::string(5000, 'x') + "\nnext\n", id) == "[long line removed]\r\nnext\n");

    // compatibility: an alternative is named for every part that is not available
    for (const DWORD build : {17134u, 19045u, 26100u}) {
        CompatFacts f; f.build = build;
        for (const auto& r : Compatibility(f)) assert(r.supported || (!r.instead.empty() && CompatLine(r).find(r.instead) != std::wstring::npos));
    }
    CompatFacts w11; w11.build = 26100; w11.ptah = w11.fullWindhawk = true;
    for (const auto& r : Compatibility(w11)) {
        if (r.name.rfind(L"Windows effects", 0) == 0) assert(!r.supported);
        if (r.name.rfind(L"Taskbar", 0) == 0) assert(r.supported);
    }
    std::error_code ec; fs::remove_all(dir, ec);
    puts("Support checks passed");
}
