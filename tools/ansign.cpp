// ansign - the owner's update signer (release helper, not part of the product).
//   ansign keygen <private-key-file> <public-key-header>      refuses to overwrite an existing private key
//   ansign sign   <private-key-file> <tag> <installer> <pack-or-dash> <out.sig>
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>
#include <fstream>
#include "../src/eng_ausig.h"

static bool ReadFileBytes(const std::wstring& p, std::vector<uint8_t>& out) {
    std::ifstream f(p.c_str(), std::ios::binary); if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); return true;
}
static bool Sha256OfFile(const std::wstring& p, std::string& hex) {
    std::ifstream f(p.c_str(), std::ios::binary); if (!f) return false;
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE h = nullptr; uint8_t d[32]; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
    if (BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        std::vector<char> buf(1 << 20); ok = true;
        while (ok && f) { f.read(buf.data(), buf.size()); const auto n = f.gcount(); if (n > 0) ok = BCryptHashData(h, reinterpret_cast<PUCHAR>(buf.data()), static_cast<ULONG>(n), 0) == 0; }
        ok = ok && BCryptFinishHash(h, d, 32, 0) == 0;
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(a, 0);
    if (ok) hex = ak::AuHex(d, 32);
    return ok;
}
static std::string Narrow(const wchar_t* w) { std::string s; for (; *w; ++w) s.push_back(static_cast<char>(*w)); return s; }

int wmain(int argc, wchar_t** argv) {
    if (argc == 4 && std::wstring(argv[1]) == L"keygen") {
        if (GetFileAttributesW(argv[2]) != INVALID_FILE_ATTRIBUTES) { std::puts("the private key already exists; it is not overwritten"); return 2; }
        std::vector<uint8_t> priv, pub;
        if (!ak::AuKeyGen(priv, pub)) { std::puts("key generation failed"); return 1; }
        std::ofstream k(argv[2], std::ios::binary); k.write(reinterpret_cast<const char*>(priv.data()), priv.size()); if (!k) { std::puts("could not write the private key"); return 1; }
        std::ofstream h(argv[3], std::ios::binary);
        h << "// au_pubkey.h - the public half of the owner's update signing key (made by tools/ansign.cpp). Public by design.\r\n#pragma once\r\n#include <cstdint>\r\nnamespace ak {\r\ninline constexpr uint8_t kAuPublicKey[64] = {";
        for (size_t i = 0; i < pub.size(); ++i) { char b[8]; std::snprintf(b, sizeof(b), "0x%02x", pub[i]); h << (i % 16 ? " " : "\r\n    ") << b << (i + 1 < pub.size() ? "," : ""); }
        h << "};\r\n}\r\n";
        std::puts("key made"); return h ? 0 : 1;
    }
    if (argc == 7 && std::wstring(argv[1]) == L"sign") {
        std::vector<uint8_t> priv; if (!ReadFileBytes(argv[2], priv) || priv.size() != ak::kAuPrivBytes) { std::puts("the private key could not be read"); return 1; }
        std::string inst, pack, sig;
        if (!Sha256OfFile(argv[4], inst)) { std::puts("the installer could not be read"); return 1; }
        if (std::wstring(argv[5]) != L"-" && !Sha256OfFile(argv[5], pack)) { std::puts("the update pack could not be read"); return 1; }
        const std::string text = ak::AuSigText(Narrow(argv[3]), inst, pack);
        if (!ak::AuSign(priv, text, sig) || !ak::AuVerify(priv.data(), text, sig)) { std::puts("signing failed"); return 1; }
        std::ofstream o(argv[6], std::ios::binary); o << sig << "\n";
        std::puts("signed"); return o ? 0 : 1;
    }
    std::puts("usage: ansign keygen <key> <pubheader> | sign <key> <tag> <installer> <pack|-> <out.sig>");
    return 2;
}
