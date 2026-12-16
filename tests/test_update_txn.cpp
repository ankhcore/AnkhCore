#include "update_txn.h"
#include <cassert>
#include <cstdio>
#include <fstream>
int main() {
    using namespace ak;
    namespace fs = std::filesystem;
    const auto tag = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    const auto dir = fs::temp_directory_path() / (L"ankh-txn-" + tag);
    assert(fs::create_directory(dir));
    const std::wstring base = L"Software\\AnkhCoreTxnTest-" + tag, live = base + L"\\Mods", gone = base + L"\\Marks", store = base + L"\\Store";
    auto read = [](const std::wstring& p) { std::ifstream in(p.c_str(), std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); };
    auto write = [](const std::wstring& p, const char* v) { std::ofstream(p.c_str(), std::ios::binary) << v; };
    auto put = [](const std::wstring& key, const wchar_t* name, DWORD v) {
        HKEY h = nullptr;
        assert(!RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &h, nullptr));
        assert(!RegSetValueExW(h, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v)));
        RegCloseKey(h);
    };
    auto get = [](const std::wstring& key, const wchar_t* name) {
        DWORD v = 999, n = sizeof(v);
        return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_DWORD, nullptr, &v, &n) == ERROR_SUCCESS ? v : 999u;
    };
    const auto dll = (dir / L"mod.dll").wstring(), settings = (dir / L"settings.json").wstring(), added = (dir / L"added.dll").wstring();
    write(dll, "old-dll"); write(settings, "old-settings");
    put(live, L"A", 1); put(live + L"\\m\\Settings", L"B", 2);

    UpdateTxn txn;
    const auto record = (dir / L"record").wstring();
    assert(txn.Begin(record) && !txn.Begin(record));
    UpdateTxn t;
    const auto rec = (dir / L"record2").wstring();
    assert(t.Begin(rec) && t.SaveFile(dll) && t.SaveFile(settings) && t.SaveFile(added));
    assert(t.SaveKey(HKEY_CURRENT_USER, live, store) && t.SaveKey(HKEY_CURRENT_USER, gone, store + L"2"));
    // the update changes everything
    write(dll, "new-dll"); write(settings, "new-settings"); write(added, "extra");
    put(live, L"A", 10); put(live, L"Added", 3); put(live + L"\\m\\Settings", L"B", 20); put(gone, L"x", 1);
    assert(UpdateTxn::Restore(rec));   // from disk only, as a later process would
    assert(read(dll) == "old-dll" && read(settings) == "old-settings" && !fs::exists(added));
    assert(get(live, L"A") == 1 && get(live, L"Added") == 999 && get(live + L"\\m\\Settings", L"B") == 2 && get(gone, L"x") == 999);

    // one locked file: reported, and the rest still comes back
    write(dll, "new-dll"); write(settings, "new-settings");
    HANDLE lock = CreateFileW(dll.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(lock != INVALID_HANDLE_VALUE);
    assert(!UpdateTxn::Restore(rec));
    CloseHandle(lock);
    assert(read(dll) == "new-dll" && read(settings) == "old-settings");

    // a lost registry copy never empties the live key
    put(live, L"A", 5);
    assert(!RegDeleteTreeW(HKEY_CURRENT_USER, store.c_str()));
    assert(!UpdateTxn::Restore(rec) && get(live, L"A") == 5);
    assert(!UpdateTxn::Restore((dir / L"nothing").wstring()));

    UpdateTxn::Discard(rec); UpdateTxn::Discard(record);
    assert(!RegDeleteTreeW(HKEY_CURRENT_USER, base.c_str()));
    fs::remove(dll); fs::remove(settings); assert(fs::remove(dir));
    puts("Update transaction passed");
}
