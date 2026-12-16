// eng_ausig.h - 4.0.1.2: AnkhCore's own signature on its updates (ECDSA P-256, Windows CNG).
// GitHub's SHA-256 says the download is the file GitHub holds; this says the file came from the owner. The private key is
// a file on the owner's PC only (made and used by tools/ansign.cpp, never in the repository or in any package); the
// program carries the public half (au_pubkey.h). Signed text: the tag and the SHA-256 of every file of the update, so an
// older signed release cannot be passed off under a newer tag and a file cannot be swapped.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace ak {

constexpr size_t kAuPubBytes = 64;    // X || Y
constexpr size_t kAuPrivBytes = 96;   // X || Y || d
constexpr size_t kAuSigBytes = 64;    // r || s

inline std::string AuSigText(const std::string& tag, const std::string& installerSha, const std::string& packSha) {
    return "AnkhCore-update-1\n" + tag + "\n" + installerSha + "\n" + (packSha.empty() ? std::string("-") : packSha) + "\n";
}
inline std::string AuHex(const uint8_t* p, size_t n) {
    static const char* d = "0123456789abcdef"; std::string s;
    for (size_t i = 0; i < n; ++i) { s.push_back(d[p[i] >> 4]); s.push_back(d[p[i] & 15]); }
    return s;
}
// Exactly `n` bytes of hex (spaces and line ends at the end are allowed).
inline bool AuUnhex(const std::string& in, uint8_t* out, size_t n) {
    std::string s = in;
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    if (s.size() != n * 2) return false;
    auto v = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    for (size_t i = 0; i < n; ++i) { const int a = v(s[i * 2]), b = v(s[i * 2 + 1]); if (a < 0 || b < 0) return false; out[i] = static_cast<uint8_t>(a * 16 + b); }
    return true;
}
inline bool AuDigest(const std::string& text, uint8_t out[32]) {
    BCRYPT_ALG_HANDLE a = nullptr;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
    const bool ok = BCryptHash(a, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(text.data())), static_cast<ULONG>(text.size()), out, 32) == 0;
    BCryptCloseAlgorithmProvider(a, 0);
    return ok;
}
// A new key pair. `priv` receives X||Y||d, `pub` X||Y.
inline bool AuKeyGen(std::vector<uint8_t>& priv, std::vector<uint8_t>& pub) {
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_KEY_HANDLE k = nullptr; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != 0) return false;
    if (BCryptGenerateKeyPair(a, &k, 256, 0) == 0 && BCryptFinalizeKeyPair(k, 0) == 0) {
        uint8_t blob[sizeof(BCRYPT_ECCKEY_BLOB) + kAuPrivBytes]; ULONG got = 0;
        if (BCryptExportKey(k, nullptr, BCRYPT_ECCPRIVATE_BLOB, blob, sizeof(blob), &got, 0) == 0 && got == sizeof(blob)) {
            priv.assign(blob + sizeof(BCRYPT_ECCKEY_BLOB), blob + sizeof(blob));
            pub.assign(priv.begin(), priv.begin() + kAuPubBytes);
            ok = true;
        }
        SecureZeroMemory(blob, sizeof(blob));
    }
    if (k) BCryptDestroyKey(k);
    BCryptCloseAlgorithmProvider(a, 0);
    return ok;
}
inline bool AuImport(BCRYPT_ALG_HANDLE a, const uint8_t* bytes, size_t n, bool isPrivate, BCRYPT_KEY_HANDLE& k) {
    std::vector<uint8_t> blob(sizeof(BCRYPT_ECCKEY_BLOB) + n);
    BCRYPT_ECCKEY_BLOB h{}; h.dwMagic = isPrivate ? BCRYPT_ECDSA_PRIVATE_P256_MAGIC : BCRYPT_ECDSA_PUBLIC_P256_MAGIC; h.cbKey = 32;
    std::memcpy(blob.data(), &h, sizeof(h)); std::memcpy(blob.data() + sizeof(h), bytes, n);
    const bool ok = BCryptImportKeyPair(a, nullptr, isPrivate ? BCRYPT_ECCPRIVATE_BLOB : BCRYPT_ECCPUBLIC_BLOB, &k, blob.data(), static_cast<ULONG>(blob.size()), 0) == 0;
    SecureZeroMemory(blob.data(), blob.size());
    return ok;
}
inline bool AuSign(const std::vector<uint8_t>& priv, const std::string& text, std::string& sigHex) {
    if (priv.size() != kAuPrivBytes) return false;
    uint8_t dg[32]; if (!AuDigest(text, dg)) return false;
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_KEY_HANDLE k = nullptr; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != 0) return false;
    if (AuImport(a, priv.data(), priv.size(), true, k)) {
        uint8_t sig[kAuSigBytes]; ULONG got = 0;
        if (BCryptSignHash(k, nullptr, dg, 32, sig, sizeof(sig), &got, 0) == 0 && got == kAuSigBytes) { sigHex = AuHex(sig, got); ok = true; }
    }
    if (k) BCryptDestroyKey(k);
    BCryptCloseAlgorithmProvider(a, 0);
    return ok;
}
inline bool AuVerify(const uint8_t* pub, const std::string& text, const std::string& sigHex) {
    uint8_t sig[kAuSigBytes], dg[32];
    if (!AuUnhex(sigHex, sig, kAuSigBytes) || !AuDigest(text, dg)) return false;
    BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_KEY_HANDLE k = nullptr; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != 0) return false;
    if (AuImport(a, pub, kAuPubBytes, false, k)) ok = BCryptVerifySignature(k, nullptr, dg, 32, sig, kAuSigBytes, 0) == 0;
    if (k) BCryptDestroyKey(k);
    BCryptCloseAlgorithmProvider(a, 0);
    return ok;
}

}  // namespace ak
