// AnkhCore 2027 — Lifetime Clipboard Engine (pure C++ storage, deduplication, search, and smart retention).
// Stores text/links/colors and optional PNG image blobs locally under %LocalAppData%\AnkhCore\Clipboard\.
// Thread-safe via CRITICAL_SECTION; unit-tested with private temp roots in tests/test_base.cpp.
#pragma once
#include "base.h"
#include "json_min.h"
#include "eng_privacy.h"
#include <algorithm>
#include <wincrypt.h>
#pragma comment(lib, "crypt32.lib")
#include <cwctype>
#include <sstream>
#include <string>
#include <vector>

namespace ak {

enum class ClipboardKind { Text = 0, Url = 1, Color = 2, Image = 3, Code = 4, Path = 5 };

enum class ClipboardClearMode { UnpinnedAll = 0, UnpinnedOlderThanDays = 1, ImagesOnly = 2 };

struct ClipboardPolicy {
    int textRetentionDays = 180;     // 0 = keep forever
    int imageRetentionDays = 30;     // 0 = keep forever
    size_t maxTextItems = 10000;
    uint64_t maxImageBytes = 200ULL * 1024 * 1024;
    size_t maxTextChars = 1024 * 1024;
    uint64_t maxSingleImageBytes = 15ULL * 1024 * 1024;
};

struct ClipboardEntry {
    uint64_t id = 0;
    uint64_t hash = 0;
    ClipboardKind kind = ClipboardKind::Text;
    uint64_t createdAt = 0;
    uint64_t lastCopiedAt = 0;
    uint32_t copyCount = 1;
    bool pinned = false;
    std::wstring sourceApp;
    std::wstring preview;
    std::wstring text;
    std::wstring imageRelPath;
    uint32_t imageWidth = 0;
    uint32_t imageHeight = 0;
    uint64_t imageBytes = 0;
};

struct ClipboardStats {
    size_t totalItems = 0;
    size_t pinnedItems = 0;
    size_t textItems = 0;
    size_t imageItems = 0;
    uint64_t totalImageBytes = 0;
};

inline uint64_t ClipFnv1a64(const void* data, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

inline uint64_t ClipHashText(const std::wstring& s) {
    return ClipFnv1a64(s.data(), s.size() * sizeof(wchar_t));
}

inline bool ClipIsWhitespaceOnly(const std::wstring& s) {
    for (wchar_t c : s) {
        if (!std::iswspace(c)) return false;
    }
    return true;
}

inline std::wstring ClipTrim(const std::wstring& s) {
    size_t b = 0;
    while (b < s.size() && std::iswspace(s[b])) ++b;
    size_t e = s.size();
    while (e > b && std::iswspace(s[e - 1])) --e;
    return s.substr(b, e - b);
}

inline bool ClipIsHexColor(const std::wstring& s) {
    const std::wstring t = ClipTrim(s);
    if (t.size() != 4 && t.size() != 7 && t.size() != 9) return false;
    if (t[0] != L'#') return false;
    for (size_t i = 1; i < t.size(); ++i) {
        if (!std::iswxdigit(t[i])) return false;
    }
    return true;
}

inline ClipboardKind ClipClassifyText(const std::wstring& s) {
    const std::wstring t = Lower(ClipTrim(s));
    if (t.rfind(L"http://", 0) == 0 || t.rfind(L"https://", 0) == 0) {
        if (t.find(L' ') == std::wstring::npos && t.find(L'\n') == std::wstring::npos) return ClipboardKind::Url;
    }
    if (t.size() >= 3 && ((t[1] == L':' && (t[2] == L'\\' || t[2] == L'/')) || t.rfind(L"\\\\", 0) == 0 ||
        t.rfind(L"/", 0) == 0 || t.rfind(L"~/", 0) == 0 || t.rfind(L".\\", 0) == 0 || t.rfind(L"../", 0) == 0))
        return ClipboardKind::Path;
    if (ClipIsHexColor(s)) return ClipboardKind::Color;
    if (t.find(L"#include ") != std::wstring::npos || t.find(L"using namespace ") != std::wstring::npos ||
        t.find(L"function ") != std::wstring::npos || t.find(L"def ") == 0 || t.find(L"const ") == 0 ||
        t.find(L"<?php") != std::wstring::npos || t.find(L"<html") != std::wstring::npos ||
        (t.find(L"{ ") != std::wstring::npos && t.find(L";") != std::wstring::npos)) return ClipboardKind::Code;
    return ClipboardKind::Text;
}

inline std::wstring ClipMakePreview(const std::wstring& s, size_t maxLen = 180) {
    std::wstring out;
    out.reserve(std::min(s.size(), maxLen + 4));
    bool prevSpace = false;
    for (wchar_t c : s) {
        if (c == L'\r' || c == L'\n' || c == L'\t' || c == L' ') {
            if (!out.empty() && !prevSpace) {
                out.push_back(L' ');
                prevSpace = true;
            }
        } else {
            out.push_back(c);
            prevSpace = false;
        }
        if (out.size() >= maxLen) {
            out += L"...";
            break;
        }
    }
    return ClipTrim(out);
}

inline std::string ClipJsonEsc(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

inline uint64_t ClipNowUnixSec() {
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u{};
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    // Windows epoch (1601) to Unix epoch (1970)
    constexpr uint64_t kEpochDiff = 116444736000000000ULL;
    return u.QuadPart > kEpochDiff ? (u.QuadPart - kEpochDiff) / 10000000ULL : 0;
}

// The history is private. It is encrypted for the signed-in Windows account (DPAPI): another account, or a copy of the files on another
// PC, cannot read it. A program running as the same person still could, which is true of the clipboard itself.
inline bool ClipProtect(const uint8_t* data, size_t size, std::string& out) {
    DATA_BLOB in{static_cast<DWORD>(size), const_cast<BYTE*>(data)}, enc{};
    if (!CryptProtectData(&in, L"AnkhCore clipboard", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &enc)) return false;
    out.assign(reinterpret_cast<const char*>(enc.pbData), enc.cbData);
    LocalFree(enc.pbData);
    return true;
}
inline bool ClipUnprotect(const std::string& data, std::string& out) {
    DATA_BLOB in{static_cast<DWORD>(data.size()), reinterpret_cast<BYTE*>(const_cast<char*>(data.data()))}, dec{};
    if (data.empty() || !CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &dec)) return false;
    out.assign(reinterpret_cast<const char*>(dec.pbData), dec.cbData);
    LocalFree(dec.pbData);
    return true;
}

class ClipboardStore {
public:
    ClipboardStore() { InitializeCriticalSection(&cs_); }
    explicit ClipboardStore(const std::wstring& rootOverride) : rootOverride_(rootOverride) {
        InitializeCriticalSection(&cs_);
    }
    ~ClipboardStore() { DeleteCriticalSection(&cs_); }

    void SetRootForTest(const std::wstring& root) {
        EnterCriticalSection(&cs_);
        rootOverride_ = root;
        loaded_ = false;
        unreadable_ = false;
        entries_.clear();
        nextId_ = 1;
        LeaveCriticalSection(&cs_);
    }

    std::wstring RootDir() const {
        if (!rootOverride_.empty()) return rootOverride_;
        // per person, not ProgramData: every account on the PC can read that folder
        return (kTestBuild ? DataDir() : KnownFolder(FOLDERID_LocalAppData) + L"\\AnkhCore") + L"\\Clipboard";
    }

    std::wstring IndexPath() const { return RootDir() + L"\\history.bin"; }
    bool Unreadable() const { return unreadable_; }   // a history exists that this account cannot decrypt: it is left untouched
    std::wstring ImagesDir() const { return RootDir() + L"\\images"; }

    bool Load() {
        EnterCriticalSection(&cs_);
        loaded_ = false; unreadable_ = false;
        entries_.clear();
        nextId_ = 1;
        EnsureLoaded();
        LeaveCriticalSection(&cs_);
        return !unreadable_;
    }

    // The PNG bytes of an image entry ("" when it cannot be read).
    std::string ImageBytes(const ClipboardEntry& e) const {
        std::string plain;
        if (e.kind == ClipboardKind::Image && !e.imageRelPath.empty()) ClipUnprotect(ReadText(RootDir() + L"\\" + e.imageRelPath), plain);
        return plain;
    }

    uint64_t RecordText(const std::wstring& text, const std::wstring& sourceApp, uint64_t nowSec = 0, const ClipboardPolicy& policy = {}) {
        if (PrivacyOn()) return 0;
        if (text.empty() || text.size() > policy.maxTextChars || ClipIsWhitespaceOnly(text)) return 0;
        if (nowSec == 0) nowSec = ClipNowUnixSec();
        const uint64_t h = ClipHashText(text);

        EnterCriticalSection(&cs_);
        EnsureLoaded();
        for (auto& e : entries_) {
            if (e.kind != ClipboardKind::Image && e.hash == h && e.text == text) {
                e.lastCopiedAt = nowSec;
                ++e.copyCount;
                if (!sourceApp.empty()) e.sourceApp = sourceApp;
                const uint64_t existingId = e.id;
                SortEntries();
                SaveAtomicLocked();
                LeaveCriticalSection(&cs_);
                return existingId;
            }
        }

        ClipboardEntry e;
        e.id = nextId_++;
        e.hash = h;
        e.kind = ClipClassifyText(text);
        e.createdAt = nowSec;
        e.lastCopiedAt = nowSec;
        e.copyCount = 1;
        e.pinned = false;
        e.sourceApp = sourceApp;
        e.text = text;
        e.preview = ClipMakePreview(text);
        entries_.push_back(std::move(e));
        const uint64_t newId = entries_.back().id;
        SortEntries();
        SaveAtomicLocked();
        LeaveCriticalSection(&cs_);
        return newId;
    }

    uint64_t RecordImage(const std::vector<uint8_t>& pngBytes, uint32_t width, uint32_t height,
                         const std::wstring& sourceApp, uint64_t nowSec = 0, const ClipboardPolicy& policy = {}) {
        if (PrivacyOn()) return 0;
        if (pngBytes.empty() || pngBytes.size() > policy.maxSingleImageBytes) return 0;
        if (nowSec == 0) nowSec = ClipNowUnixSec();
        const uint64_t h = ClipFnv1a64(pngBytes.data(), pngBytes.size());

        EnterCriticalSection(&cs_);
        EnsureLoaded();
        for (auto& e : entries_) {
            if (e.kind == ClipboardKind::Image && e.hash == h && e.imageBytes == pngBytes.size()) {
                e.lastCopiedAt = nowSec;
                ++e.copyCount;
                if (!sourceApp.empty()) e.sourceApp = sourceApp;
                const uint64_t existingId = e.id;
                SortEntries();
                SaveAtomicLocked();
                LeaveCriticalSection(&cs_);
                return existingId;
            }
        }

        SHCreateDirectoryExW(nullptr, ImagesDir().c_str(), nullptr);
        const uint64_t newId = nextId_++;
        const std::wstring rel = L"images\\" + std::to_wstring(newId) + L".bin";
        const std::wstring full = RootDir() + L"\\" + rel;
        std::string sealed;
        if (unreadable_ || !ClipProtect(pngBytes.data(), pngBytes.size(), sealed) || !WriteAtomic(full, reinterpret_cast<const uint8_t*>(sealed.data()), sealed.size())) {
            LeaveCriticalSection(&cs_);
            return 0;
        }

        ClipboardEntry e;
        e.id = newId;
        e.hash = h;
        e.kind = ClipboardKind::Image;
        e.createdAt = nowSec;
        e.lastCopiedAt = nowSec;
        e.copyCount = 1;
        e.pinned = false;
        e.sourceApp = sourceApp;
        e.imageRelPath = rel;
        e.imageWidth = width;
        e.imageHeight = height;
        e.imageBytes = pngBytes.size();
        e.preview = L"[Image " + std::to_wstring(width) + L"x" + std::to_wstring(height) + L" · " + FormatBytes(pngBytes.size()) + L"]";
        entries_.push_back(std::move(e));
        SortEntries();
        SaveAtomicLocked();
        LeaveCriticalSection(&cs_);
        return newId;
    }

    std::vector<ClipboardEntry> Search(const std::wstring& query, int kindFilter = -1, bool pinnedOnly = false, size_t limit = 200) const {
        EnterCriticalSection(&cs_);
        const std::wstring q = Lower(ClipTrim(query));
        std::vector<ClipboardEntry> out;
        out.reserve(std::min(limit, entries_.size()));
        for (const auto& e : entries_) {
            if (pinnedOnly && !e.pinned) continue;
            if (kindFilter >= 0 && static_cast<int>(e.kind) != kindFilter) continue;
            if (!q.empty()) {
                const bool matchText = Lower(e.text).find(q) != std::wstring::npos;
                const bool matchPrev = Lower(e.preview).find(q) != std::wstring::npos;
                const bool matchApp = Lower(e.sourceApp).find(q) != std::wstring::npos;
                if (!matchText && !matchPrev && !matchApp) continue;
            }
            out.push_back(e);
            if (out.size() >= limit) break;
        }
        LeaveCriticalSection(&cs_);
        return out;
    }

    bool GetById(uint64_t id, ClipboardEntry& out) const {
        EnterCriticalSection(&cs_);
        for (const auto& e : entries_) {
            if (e.id == id) {
                out = e;
                LeaveCriticalSection(&cs_);
                return true;
            }
        }
        LeaveCriticalSection(&cs_);
        return false;
    }

    bool SetPinned(uint64_t id, bool pinned) {
        EnterCriticalSection(&cs_);
        EnsureLoaded();
        for (auto& e : entries_) {
            if (e.id == id) {
                e.pinned = pinned;
                SortEntries();
                SaveAtomicLocked();
                LeaveCriticalSection(&cs_);
                return true;
            }
        }
        LeaveCriticalSection(&cs_);
        return false;
    }

    bool DeleteItem(uint64_t id) {
        EnterCriticalSection(&cs_);
        EnsureLoaded();
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].id == id) {
                DeleteImageBlobIfAny(entries_[i]);
                entries_.erase(entries_.begin() + i);
                SaveAtomicLocked();
                LeaveCriticalSection(&cs_);
                return true;
            }
        }
        LeaveCriticalSection(&cs_);
        return false;
    }

    size_t RunAutoCleanup(uint64_t nowSec, const ClipboardPolicy& policy) {
        if (nowSec == 0) nowSec = ClipNowUnixSec();
        EnterCriticalSection(&cs_);
        EnsureLoaded();
        size_t removed = 0;
        const uint64_t textCutoff = policy.textRetentionDays > 0
            ? (nowSec > static_cast<uint64_t>(policy.textRetentionDays) * 86400ULL
                ? nowSec - static_cast<uint64_t>(policy.textRetentionDays) * 86400ULL : 0)
            : 0;
        const uint64_t imgCutoff = policy.imageRetentionDays > 0
            ? (nowSec > static_cast<uint64_t>(policy.imageRetentionDays) * 86400ULL
                ? nowSec - static_cast<uint64_t>(policy.imageRetentionDays) * 86400ULL : 0)
            : 0;

        // 1. Age-based eviction (never evict pinned)
        for (size_t i = entries_.size(); i-- > 0;) {
            const auto& e = entries_[i];
            if (e.pinned) continue;
            if (e.kind == ClipboardKind::Image && imgCutoff > 0 && e.lastCopiedAt < imgCutoff) {
                DeleteImageBlobIfAny(e);
                entries_.erase(entries_.begin() + i);
                ++removed;
            } else if (e.kind != ClipboardKind::Image && textCutoff > 0 && e.lastCopiedAt < textCutoff) {
                entries_.erase(entries_.begin() + i);
                ++removed;
            }
        }

        // 2. Count cap for unpinned text items (oldest lastCopiedAt first)
        size_t unpinnedText = 0;
        for (const auto& e : entries_) if (!e.pinned && e.kind != ClipboardKind::Image) ++unpinnedText;
        if (unpinnedText > policy.maxTextItems) {
            for (size_t i = entries_.size(); i-- > 0 && unpinnedText > policy.maxTextItems;) {
                if (!entries_[i].pinned && entries_[i].kind != ClipboardKind::Image) {
                    entries_.erase(entries_.begin() + i);
                    --unpinnedText;
                    ++removed;
                }
            }
        }

        // 3. Total byte cap for unpinned images (oldest lastCopiedAt first)
        uint64_t totalImgBytes = 0;
        for (const auto& e : entries_) if (e.kind == ClipboardKind::Image) totalImgBytes += e.imageBytes;
        if (totalImgBytes > policy.maxImageBytes) {
            for (size_t i = entries_.size(); i-- > 0 && totalImgBytes > policy.maxImageBytes;) {
                if (!entries_[i].pinned && entries_[i].kind == ClipboardKind::Image) {
                    totalImgBytes -= entries_[i].imageBytes;
                    DeleteImageBlobIfAny(entries_[i]);
                    entries_.erase(entries_.begin() + i);
                    ++removed;
                }
            }
        }

        if (removed > 0) SaveAtomicLocked();
        LeaveCriticalSection(&cs_);
        return removed;
    }

    size_t ClearManual(ClipboardClearMode mode, uint64_t nowSec = 0, int olderThanDays = 30) {
        if (nowSec == 0) nowSec = ClipNowUnixSec();
        const uint64_t cutoff = olderThanDays > 0 && nowSec > static_cast<uint64_t>(olderThanDays) * 86400ULL
            ? nowSec - static_cast<uint64_t>(olderThanDays) * 86400ULL : 0;

        EnterCriticalSection(&cs_);
        EnsureLoaded();
        size_t removed = 0;
        for (size_t i = entries_.size(); i-- > 0;) {
            const auto& e = entries_[i];
            if (e.pinned) continue;
            bool drop = false;
            if (mode == ClipboardClearMode::UnpinnedAll) drop = true;
            else if (mode == ClipboardClearMode::UnpinnedOlderThanDays && e.lastCopiedAt < cutoff) drop = true;
            else if (mode == ClipboardClearMode::ImagesOnly && e.kind == ClipboardKind::Image) drop = true;
            if (drop) {
                DeleteImageBlobIfAny(e);
                entries_.erase(entries_.begin() + i);
                ++removed;
            }
        }
        if (removed > 0) SaveAtomicLocked();
        LeaveCriticalSection(&cs_);
        return removed;
    }

    ClipboardStats Stats() const {
        EnterCriticalSection(&cs_);
        ClipboardStats s;
        s.totalItems = entries_.size();
        for (const auto& e : entries_) {
            if (e.pinned) ++s.pinnedItems;
            if (e.kind == ClipboardKind::Image) {
                ++s.imageItems;
                s.totalImageBytes += e.imageBytes;
            } else {
                ++s.textItems;
            }
        }
        LeaveCriticalSection(&cs_);
        return s;
    }

private:
    void EnsureLoaded() {
        if (loaded_) return;
        loaded_ = true;
        const std::string sealed = ReadText(IndexPath());
        std::string raw;
        if (!sealed.empty() && !ClipUnprotect(sealed, raw)) unreadable_ = true;
        std::istringstream iss(raw);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            ClipboardEntry e;
            if (ParseEntryLine(line, e)) {
                if (e.id >= nextId_) nextId_ = e.id + 1;
                entries_.push_back(std::move(e));
            }
        }
        SortEntries();
    }

    void SortEntries() {
        std::sort(entries_.begin(), entries_.end(), [](const ClipboardEntry& a, const ClipboardEntry& b) {
            if (a.pinned != b.pinned) return a.pinned > b.pinned;
            if (a.lastCopiedAt != b.lastCopiedAt) return a.lastCopiedAt > b.lastCopiedAt;
            return a.id > b.id;
        });
    }

    void DeleteImageBlobIfAny(const ClipboardEntry& e) const {
        if (e.kind == ClipboardKind::Image && !e.imageRelPath.empty()) {
            DeleteFileW((RootDir() + L"\\" + e.imageRelPath).c_str());
        }
    }

    bool SaveAtomicLocked() const {
        if (unreadable_) return false;
        SHCreateDirectoryExW(nullptr, RootDir().c_str(), nullptr);
        std::string out;
        out.reserve(entries_.size() * 200);
        for (const auto& e : entries_) {
            out += SerializeEntryLine(e);
            out.push_back('\n');
        }
        std::string sealed;
        if (!ClipProtect(reinterpret_cast<const uint8_t*>(out.data()), out.size(), sealed)) return false;
        return WriteAtomic(IndexPath(), reinterpret_cast<const uint8_t*>(sealed.data()), sealed.size());
    }

    static std::string SerializeEntryLine(const ClipboardEntry& e) {
        std::ostringstream oss;
        oss << "{\"id\":" << e.id
            << ",\"hash\":\"" << e.hash << "\""
            << ",\"kind\":" << static_cast<int>(e.kind)
            << ",\"created\":" << e.createdAt
            << ",\"last\":" << e.lastCopiedAt
            << ",\"count\":" << e.copyCount
            << ",\"pinned\":" << (e.pinned ? "true" : "false")
            << ",\"app\":\"" << JsonEsc(WToUtf8(e.sourceApp)) << "\""
            << ",\"prev\":\"" << JsonEsc(WToUtf8(e.preview)) << "\""
            << ",\"text\":\"" << JsonEsc(WToUtf8(e.text)) << "\""
            << ",\"img\":\"" << JsonEsc(WToUtf8(e.imageRelPath)) << "\""
            << ",\"w\":" << e.imageWidth
            << ",\"h\":" << e.imageHeight
            << ",\"bytes\":" << e.imageBytes
            << "}";
        return oss.str();
    }

    static bool ParseEntryLine(const std::string& line, ClipboardEntry& e) {
        JVal root;
        if (!JsonParse(line, root) || !root.Is(JVal::Obj)) return false;
        auto u64 = [&](const char* k, uint64_t def = 0) -> uint64_t {
            const JVal* v = root.Get(k);
            if (!v) return def;
            uint64_t r = 0;
            if (v->AsUInt(r)) return r;
            if (v->Is(JVal::Str) && !v->s.empty()) return std::strtoull(v->s.c_str(), nullptr, 10);
            return def;
        };
        auto str = [&](const char* k) -> std::wstring {
            const JVal* v = root.Get(k);
            return (v && v->Is(JVal::Str)) ? Utf8ToW(v->s) : std::wstring{};
        };
        auto bl = [&](const char* k, bool def = false) -> bool {
            const JVal* v = root.Get(k);
            return (v && v->Is(JVal::Bool)) ? v->b : def;
        };
        e.id = u64("id");
        if (e.id == 0) return false;
        e.hash = u64("hash");
        e.kind = static_cast<ClipboardKind>(static_cast<int>(u64("kind")));
        e.createdAt = u64("created");
        e.lastCopiedAt = u64("last", e.createdAt);
        e.copyCount = static_cast<uint32_t>(u64("count", 1));
        e.pinned = bl("pinned", false);
        e.sourceApp = str("app");
        e.preview = str("prev");
        e.text = str("text");
        e.imageRelPath = str("img");
        e.imageWidth = static_cast<uint32_t>(u64("w"));
        e.imageHeight = static_cast<uint32_t>(u64("h"));
        e.imageBytes = u64("bytes");
        return true;
    }

    mutable CRITICAL_SECTION cs_{};
    std::wstring rootOverride_;
    std::vector<ClipboardEntry> entries_;
    uint64_t nextId_ = 1;
    bool loaded_ = false;
    bool unreadable_ = false;
};

inline ClipboardStore& ClipStore() {
    static ClipboardStore s;
    return s;
}

} // namespace ak
