#include "file_batch.h"
#include <cassert>
#include <fstream>
#include <filesystem>
int main() {
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / (L"ankh-resources-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    assert(fs::create_directory(dir));
    const auto a = (dir/L"resource").wstring(), b = (dir/L"new").wstring(), m = (dir/L"manifest").wstring();
    std::ofstream(a.c_str()) << "old";
    std::ofstream(m.c_str()) << "v1";
    auto read = [](const std::wstring& path) { std::string v; std::ifstream(path.c_str()) >> v; return v; };
    for (int i=0; i<3; ++i) {
        ResourceBatch batch;
        assert(batch.Stage(a,"new",3) && batch.Stage(b,"ok",2) && batch.Stage(m,"v2",2));
        HANDLE lock = INVALID_HANDLE_VALUE;
        if (!i) {
            lock = CreateFileW(m.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            assert(lock != INVALID_HANDLE_VALUE);
        }
        bool failed = false;
        const bool ok = batch.Commit([&]{return i==2;},[&](const auto&){failed=true;});
        if (!i) CloseHandle(lock);
        assert(ok == (i==2) && !failed);
        assert(read(a)==(ok?"new":"old") && read(m)==(ok?"v2":"v1") && fs::exists(b)==ok);
    }
    fs::remove(a); fs::remove(b); fs::remove(m); assert(fs::remove(dir));
}
