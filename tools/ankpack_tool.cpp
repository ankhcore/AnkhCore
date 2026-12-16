// Release helper (not part of the product): packs a folder into an AnkhCore .ankhcore component file, or unpacks one.
//   ankpack_tool pack   <folder> <out.ankhcore>
//   ankpack_tool unpack <in.ankhcore> <folder>
#include "ankpack.h"
#include <iostream>
int wmain(int argc, wchar_t** argv) {
    if (argc != 4) { std::wcerr << L"usage: ankpack_tool pack|unpack <src> <dst>\n"; return 2; }
    const std::wstring cmd = argv[1];
    if (cmd == L"pack") { int n = 0; const std::string e = ak::pack::PackFolder(argv[2], argv[3], &n); if (!e.empty()) { std::cerr << "pack failed: " << e << "\n"; return 1; } std::cout << "packed " << n << " files\n"; return 0; }
    if (cmd == L"unpack") { const std::string e = ak::pack::Unpack(argv[2], argv[3]); if (!e.empty()) { std::cerr << "unpack failed: " << e << "\n"; return 1; } std::cout << "unpacked\n"; return 0; }
    return 2;
}
