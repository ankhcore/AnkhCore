// AnkhCore 3.0.4: the ".ankhcore" component container.
//
// The folders that used to sit beside the installer (IconThemes, Windhawk, PowerToys, WindowsAssets, ...) are packed into
// files with the extension .ankhcore: the files of a folder are put in one stream, cut into 1 MB blocks, each block is
// compressed (Windows Compression API, XPRESS+Huffman) and then encrypted and authenticated (AES-256-GCM, Windows CNG).
// The installer holds the key. This hides the files from anyone who opens the folder or a file with a normal tool and
// detects any change to a block; it is NOT strong protection against someone who takes the key out of the installer.
// Used by the installer (Unpack) and by tools/ankpack_tool.cpp (Pack); one file, so both always agree on the format.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <compressapi.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>
#include <algorithm>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "cabinet.lib")

namespace ak::pack {

namespace fs = std::filesystem;
constexpr char kMagic[8] = {'A', 'N', 'K', 'H', 'C', 'O', 'R', '1'};
constexpr uint32_t kBlock = 1u << 20;      // plain bytes per block
constexpr uint32_t kMaxPath = 1024;

// The key is never stored as one string: it is built from two parts at run time.
inline void Key(uint8_t out[32]) {
    static const uint8_t a[32] = {0x41,0x6e,0x6b,0x68,0xc3,0x11,0x5d,0x9a,0x07,0xe2,0x6b,0x33,0xf1,0x84,0x2c,0x58,0xb9,0x0e,0x71,0xd4,0x3a,0xa6,0x19,0xcf,0x62,0x95,0x4b,0x08,0xde,0x27,0x80,0x1c};
    static const uint8_t b[32] = {0x9d,0x30,0xa2,0x57,0x14,0xee,0x68,0x01,0xb5,0x7c,0x2a,0xd9,0x46,0x03,0xf7,0x8b,0x5e,0x12,0xc0,0x3d,0x70,0xab,0x94,0x26,0xe8,0x4f,0x1a,0x65,0xbd,0x09,0x72,0xc4};
    for (int i = 0; i < 32; ++i) out[i] = static_cast<uint8_t>(a[i] ^ b[i] ^ static_cast<uint8_t>(0x5a + i));
}

struct Aes {
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_KEY_HANDLE key = nullptr;
    Aes() {
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, nullptr, 0) != 0) { alg = nullptr; return; }
        BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
        uint8_t k[32]; Key(k);
        if (BCryptGenerateSymmetricKey(alg, &key, nullptr, 0, k, 32, 0) != 0) key = nullptr;
        SecureZeroMemory(k, sizeof(k));
    }
    ~Aes() { if (key) BCryptDestroyKey(key); if (alg) BCryptCloseAlgorithmProvider(alg, 0); }
    bool ok() const { return key != nullptr; }
    static void Nonce(uint64_t n, uint8_t out[12]) { std::memset(out, 0, 12); std::memcpy(out, &n, 8); out[8] = 0xAC; }
    // plain -> cipher (same length) + 16-byte tag
    bool Seal(uint64_t n, const uint8_t* in, ULONG len, uint8_t* out, uint8_t tag[16]) const {
        uint8_t nonce[12]; Nonce(n, nonce);
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO ai; BCRYPT_INIT_AUTH_MODE_INFO(ai);
        ai.pbNonce = nonce; ai.cbNonce = 12; ai.pbTag = tag; ai.cbTag = 16;
        ULONG got = 0;
        return BCryptEncrypt(key, const_cast<PUCHAR>(in), len, &ai, nullptr, 0, out, len, &got, 0) == 0;
    }
    bool Open(uint64_t n, const uint8_t* in, ULONG len, const uint8_t tag[16], uint8_t* out) const {
        uint8_t nonce[12]; Nonce(n, nonce);
        uint8_t t[16]; std::memcpy(t, tag, 16);
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO ai; BCRYPT_INIT_AUTH_MODE_INFO(ai);
        ai.pbNonce = nonce; ai.cbNonce = 12; ai.pbTag = t; ai.cbTag = 16;
        ULONG got = 0;
        return BCryptDecrypt(key, const_cast<PUCHAR>(in), len, &ai, nullptr, 0, out, len, &got, 0) == 0;
    }
};

// ------------------------------------------------------------------------------------------------ writer (packer)
class Writer {
public:
    explicit Writer(const fs::path& outFile) : f_(outFile, std::ios::binary | std::ios::trunc) {
        if (!aes_.ok() || !f_) return;
        if (!CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &comp_)) comp_ = nullptr;
        f_.write(kMagic, 8);
        buf_.reserve(kBlock);
        ok_ = comp_ != nullptr;
    }
    ~Writer() { if (comp_) CloseCompressor(comp_); }
    bool ok() const { return ok_; }
    bool AddFile(const std::string& relUtf8, const fs::path& file) {
        std::error_code ec; const uint64_t size = fs::file_size(file, ec); if (ec) return ok_ = false;
        const uint32_t pl = static_cast<uint32_t>(relUtf8.size());
        Put(&pl, 4); Put(relUtf8.data(), pl); Put(&size, 8);
        std::ifstream in(file, std::ios::binary); if (!in) return ok_ = false;
        std::vector<char> tmp(1 << 20);
        uint64_t left = size;
        while (left) { const size_t n = static_cast<size_t>(std::min<uint64_t>(left, tmp.size())); in.read(tmp.data(), n); if (static_cast<size_t>(in.gcount()) != n) return ok_ = false; Put(tmp.data(), n); left -= n; }
        return ok_;
    }
    bool Finish() { if (!buf_.empty()) Flush(); const uint32_t end[2] = {0, 0}; f_.write(reinterpret_cast<const char*>(end), 8); f_.flush(); return ok_ && f_.good(); }
private:
    void Put(const void* p, size_t n) {
        const uint8_t* s = static_cast<const uint8_t*>(p);
        while (n && ok_) { const size_t room = kBlock - buf_.size(); const size_t k = std::min(room, n); buf_.insert(buf_.end(), s, s + k); s += k; n -= k; if (buf_.size() == kBlock) Flush(); }
    }
    void Flush() {
        SIZE_T need = 0;
        Compress(comp_, buf_.data(), buf_.size(), nullptr, 0, &need);
        std::vector<uint8_t> c(need ? need : 16);
        SIZE_T got = 0;
        if (!Compress(comp_, buf_.data(), buf_.size(), c.data(), c.size(), &got)) { ok_ = false; return; }
        std::vector<uint8_t> e(got); uint8_t tag[16];
        if (!aes_.Seal(n_++, c.data(), static_cast<ULONG>(got), e.data(), tag)) { ok_ = false; return; }
        const uint32_t hdr[2] = {static_cast<uint32_t>(buf_.size()), static_cast<uint32_t>(got)};
        f_.write(reinterpret_cast<const char*>(hdr), 8); f_.write(reinterpret_cast<const char*>(tag), 16); f_.write(reinterpret_cast<const char*>(e.data()), static_cast<std::streamsize>(got));
        buf_.clear();
    }
    std::ofstream f_; Aes aes_; COMPRESSOR_HANDLE comp_ = nullptr; std::vector<uint8_t> buf_; uint64_t n_ = 0; bool ok_ = false;
};

// Packs every file under `srcDir` (recursively, relative paths) into `outFile`. Returns "" or the problem.
inline std::string PackFolder(const fs::path& srcDir, const fs::path& outFile, int* filesOut = nullptr) {
    Writer w(outFile); if (!w.ok()) return "cannot create the output file or the crypto/compression providers";
    int n = 0; std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(srcDir, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) return "cannot read the folder";
        if (!it->is_regular_file()) continue;
        const fs::path rel = fs::relative(it->path(), srcDir);
        const std::u8string u = rel.generic_u8string();
        if (u.size() > kMaxPath) return "a path is too long";
        if (!w.AddFile(std::string(u.begin(), u.end()), it->path())) return "cannot add " + it->path().string();
        ++n;
    }
    if (!w.Finish()) return "cannot finish the file";
    if (filesOut) *filesOut = n;
    return {};
}

// ---------------------------------------------------------------------------------------------- reader (installer)
// Unpacks `pack` into `destDir` (created). A path that is absolute or leaves the folder is refused. `progress` gets the
// plain bytes written so far. Returns "" or the problem.
inline std::string Unpack(const fs::path& pack, const fs::path& destDir, const std::function<void(uint64_t)>& progress = {}) {
    Aes aes; if (!aes.ok()) return "the crypto provider is not available";
    std::ifstream f(pack, std::ios::binary); if (!f) return "cannot open the file";
    char mg[8]; f.read(mg, 8); if (!f || std::memcmp(mg, kMagic, 8) != 0) return "not an AnkhCore component file";
    DECOMPRESSOR_HANDLE dec = nullptr; if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &dec)) return "no decompressor";
    struct Close { DECOMPRESSOR_HANDLE h; ~Close() { CloseDecompressor(h); } } closer{dec};
    std::error_code ec; fs::create_directories(destDir, ec);
    const fs::path base = fs::weakly_canonical(destDir, ec);

    enum class St { PathLen, Path, Size, Data } st = St::PathLen;
    uint32_t need = 4; std::vector<uint8_t> acc; uint32_t plen = 0; uint64_t fsize = 0; std::ofstream out; fs::path cur;
    uint64_t written = 0;
    auto openOut = [&](const std::string& rel) -> std::string {
        const fs::path rp = fs::path(std::u8string(rel.begin(), rel.end()));
        if (rp.empty() || rp.is_absolute() || rp.has_root_name() || rp.has_root_directory()) return "unsafe path";
        for (const auto& part : rp) if (part == "..") return "unsafe path";
        cur = base / rp; std::error_code e2; fs::create_directories(cur.parent_path(), e2);
        out.open(cur, std::ios::binary | std::ios::trunc); return out ? std::string() : "cannot write " + cur.string();
    };
    auto feed = [&](const uint8_t* p, size_t n) -> std::string {
        while (n) {
            if (st == St::Data) {
                const size_t k = static_cast<size_t>(std::min<uint64_t>(n, fsize));
                if (k) { out.write(reinterpret_cast<const char*>(p), static_cast<std::streamsize>(k)); p += k; n -= k; fsize -= k; written += k; }
                if (fsize == 0) { out.close(); if (!out) {} st = St::PathLen; need = 4; acc.clear(); }
                continue;
            }
            const size_t k = std::min<size_t>(n, need - acc.size());
            acc.insert(acc.end(), p, p + k); p += k; n -= k;
            if (acc.size() < need) continue;
            if (st == St::PathLen) { std::memcpy(&plen, acc.data(), 4); if (plen == 0 || plen > kMaxPath) return "damaged file"; st = St::Path; need = plen; acc.clear(); }
            else if (st == St::Path) { const std::string rel(acc.begin(), acc.end()); acc.clear(); const std::string e = openOut(rel); if (!e.empty()) return e; st = St::Size; need = 8; }
            else { std::memcpy(&fsize, acc.data(), 8); acc.clear(); if (fsize == 0) { out.close(); st = St::PathLen; need = 4; } else st = St::Data; }
        }
        return {};
    };
    std::vector<uint8_t> cbuf, ebuf, pbuf; uint64_t idx = 0;
    for (;;) {
        uint32_t hdr[2]; f.read(reinterpret_cast<char*>(hdr), 8); if (!f) return "damaged file (no end marker)";
        if (hdr[0] == 0 && hdr[1] == 0) break;
        if (hdr[0] > kBlock || hdr[1] > kBlock * 2) return "damaged file";
        uint8_t tag[16]; f.read(reinterpret_cast<char*>(tag), 16);
        ebuf.resize(hdr[1]); f.read(reinterpret_cast<char*>(ebuf.data()), hdr[1]); if (!f) return "damaged file (cut short)";
        cbuf.resize(hdr[1]);
        if (!aes.Open(idx++, ebuf.data(), hdr[1], tag, cbuf.data())) return "the file was changed or is not valid";
        pbuf.resize(hdr[0]); SIZE_T got = 0;
        if (!Decompress(dec, cbuf.data(), cbuf.size(), pbuf.data(), pbuf.size(), &got) || got != hdr[0]) return "damaged data";
        const std::string e = feed(pbuf.data(), pbuf.size()); if (!e.empty()) return e;
        if (progress) progress(written);
    }
    if (st != St::PathLen || !acc.empty()) return "damaged file (incomplete)";
    return {};
}

}   // namespace ak::pack
