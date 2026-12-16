// AnkhCore 3.1 utilities - Bulk Renamer: preview every new name, refuse collisions, journaled, undoable.
#pragma once
#include "util_core.h"
#include <regex>
#include <shlwapi.h>

namespace ak::util {

enum class RenCase { Keep, Lower, Upper, Title };
struct RenRules {
    // Applied to the name WITHOUT its extension, in this order: replace, regex, case, pattern, prefix/suffix.
    std::wstring find, replaceWith;
    bool matchCase = false;
    std::wstring regex, regexWith;
    RenCase nameCase = RenCase::Keep;
    // Tokens: {name}, {n} or {n:3} (number padded to 3 digits), {date} = the file's modified date as yyyy-MM-dd, {date:yyyyMMdd}.
    std::wstring pattern;             // empty = keep the name
    std::wstring prefix, suffix;
    int numberStart = 1, numberStep = 1;
    RenCase extCase = RenCase::Keep;
    std::set<std::wstring> onlyExts;  // lower case, no dot; empty = every file
};
enum class RenStatus { Ok, Unchanged, Invalid, Collision, Missing };
struct RenItem {
    std::wstring from, newName;
    RenStatus status = RenStatus::Ok;
    FileStamp stamp;
};
struct RenPlan {
    std::wstring error;
    std::vector<RenItem> items;
    size_t toRename = 0, problems = 0;
    bool CanRun() const { return error.empty() && !problems && toRename; }
};
inline std::wstring ApplyCase(std::wstring s, RenCase c) {
    if (c == RenCase::Lower) return Lower(s);
    if (c == RenCase::Upper) { for (auto& ch : s) ch = static_cast<wchar_t>(towupper(ch)); return s; }
    if (c == RenCase::Title) {
        bool start = true;
        for (auto& ch : s) {
            ch = static_cast<wchar_t>(start ? towupper(ch) : towlower(ch));
            start = ch == L' ' || ch == L'_' || ch == L'-' || ch == L'.' || ch == L'(';
        }
    }
    return s;
}
inline std::wstring ReplaceText(const std::wstring& s, const std::wstring& find, const std::wstring& with, bool matchCase) {
    if (find.empty()) return s;
    const std::wstring hay = matchCase ? s : Lower(s), needle = matchCase ? find : Lower(find);
    std::wstring out; size_t a = 0;
    for (size_t b; (b = hay.find(needle, a)) != std::wstring::npos; a = b + needle.size()) out += s.substr(a, b - a) + with;
    return out + s.substr(a);
}
inline std::wstring FormatFileDate(uint64_t mtime, const std::wstring& format) {
    FILETIME ft{ static_cast<DWORD>(mtime), static_cast<DWORD>(mtime >> 32) };
    SYSTEMTIME utc{}, local{};
    if (!FileTimeToSystemTime(&ft, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) return {};
    std::wstring out;
    for (size_t i = 0; i < format.size();) {
        auto take = [&](const wchar_t* token, int value, int width) {
            if (format.compare(i, wcslen(token), token) != 0) return false;
            wchar_t b[16]; swprintf(b, 16, L"%0*d", width, value);
            out += b; i += wcslen(token); return true;
        };
        if (take(L"yyyy", local.wYear, 4) || take(L"MM", local.wMonth, 2) || take(L"dd", local.wDay, 2) ||
            take(L"HH", local.wHour, 2) || take(L"mm", local.wMinute, 2) || take(L"ss", local.wSecond, 2)) continue;
        out += format[i++];
    }
    return out;
}
// Expands the pattern tokens. False for an unknown or unfinished token.
inline bool ExpandPattern(const std::wstring& pattern, const std::wstring& name, int number, uint64_t mtime, std::wstring& out) {
    out.clear();
    for (size_t i = 0; i < pattern.size();) {
        if (pattern[i] != L'{') { out += pattern[i++]; continue; }
        const size_t end = pattern.find(L'}', i);
        if (end == std::wstring::npos) return false;
        const std::wstring token = pattern.substr(i + 1, end - i - 1);
        const size_t colon = token.find(L':');
        const std::wstring key = token.substr(0, colon), arg = colon == std::wstring::npos ? std::wstring() : token.substr(colon + 1);
        if (key == L"name") out += name;
        else if (key == L"n") {
            const int width = arg.empty() ? 1 : _wtoi(arg.c_str());
            if (width < 1 || width > 12) return false;
            wchar_t b[32]; swprintf(b, 32, L"%0*d", width, number);
            out += b;
        } else if (key == L"date") out += FormatFileDate(mtime, arg.empty() ? std::wstring(L"yyyy-MM-dd") : arg);
        else return false;
        i = end + 1;
    }
    return true;
}
// Reads only. Files are numbered in Explorer's natural order (file2 before file10).
inline RenPlan PlanRename(std::vector<std::wstring> files, const RenRules& rules, const ProtectedRoots& roots) {
    RenPlan p;
    std::wregex re;
    if (!rules.regex.empty()) {
        try { re = std::wregex(rules.regex, rules.matchCase ? std::regex::ECMAScript : std::regex::ECMAScript | std::regex::icase); }
        catch (const std::regex_error&) { p.error = L"The regular expression is not valid."; return p; }
    }
    std::sort(files.begin(), files.end(), [](const std::wstring& a, const std::wstring& b) {
        const int c = StrCmpLogicalW(NameOf(a).c_str(), NameOf(b).c_str());
        return c ? c < 0 : _wcsicmp(a.c_str(), b.c_str()) < 0;
    });
    std::set<std::wstring> seen, checkedDirs;
    int number = rules.numberStart;
    for (const auto& file : files) {
        RenItem it;
        it.from = FullPath(file);
        if (!seen.insert(Lower(it.from)).second) continue;
        const std::wstring name = NameOf(it.from);
        if (!rules.onlyExts.empty() && !rules.onlyExts.count(ExtOf(name))) continue;
        const std::wstring dir = ParentOf(it.from);
        if (checkedDirs.insert(Lower(dir)).second) {
            p.error = CheckWorkFolder(dir, roots);
            if (!p.error.empty()) { p.items.clear(); return p; }
        }
        it.stamp = StampOf(it.from);
        it.newName = name;
        if (!it.stamp.ok || (it.stamp.attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM))) {
            it.status = RenStatus::Missing; p.items.push_back(it); continue;
        }
        std::wstring stem, ext;
        SplitName(name, stem, ext);
        stem = ReplaceText(stem, rules.find, rules.replaceWith, rules.matchCase);
        bool bad = false;
        if (!rules.regex.empty()) {
            try { stem = std::regex_replace(stem, re, rules.regexWith); }
            catch (const std::regex_error&) { bad = true; }   // e.g. a pattern too complex for this name
        }
        stem = ApplyCase(stem, rules.nameCase);
        if (!rules.pattern.empty()) {
            std::wstring expanded;
            if (!ExpandPattern(rules.pattern, stem, number, it.stamp.mtime, expanded)) {
                p.error = L"The name pattern has an unknown token. Use {name}, {n}, {n:3} or {date}."; p.items.clear(); return p;
            }
            stem = expanded;
        }
        number += rules.numberStep;
        it.newName = rules.prefix + stem + rules.suffix + ApplyCase(ext, rules.extCase);
        const bool nothingLeft = stem.empty() && rules.prefix.empty() && rules.suffix.empty();
        if (bad || nothingLeft || !ValidFileName(it.newName)) it.status = RenStatus::Invalid;
        else if (it.newName == name) it.status = RenStatus::Unchanged;
        p.items.push_back(it);
    }
    // Collisions: two files wanting one name, or a name held by a file that is not moving away.
    std::map<std::wstring, int> wanted;
    std::set<std::wstring> leaving;
    for (const auto& it : p.items)
        if (it.status == RenStatus::Ok) { ++wanted[Lower(JoinPath(ParentOf(it.from), it.newName))]; leaving.insert(Lower(it.from)); }
    for (auto& it : p.items) {
        if (it.status != RenStatus::Ok) continue;
        const std::wstring to = JoinPath(ParentOf(it.from), it.newName), key = Lower(to);
        if (wanted[key] > 1 || (!leaving.count(key) && PathTaken(to))) it.status = RenStatus::Collision;
    }
    for (const auto& it : p.items) {
        if (it.status == RenStatus::Ok) ++p.toRename;
        else if (it.status != RenStatus::Unchanged) ++p.problems;
    }
    return p;
}
struct RenResult {
    std::wstring error;              // non-empty = no file was left renamed
    std::wstring journalPath;
    size_t renamed = 0;
    bool cancelled = false;          // true = everything was put back
    std::vector<OpIssue> skipped;
};
// Two passes, so swaps and chains (a -> b, b -> c) work: every file first takes a temporary name, then its final one.
// Cancelling or failing in the first pass puts everything back; the second pass is not interruptible.
inline RenResult ExecuteRename(const RenPlan& plan, const std::wstring& journalDir, const std::atomic<bool>* cancel = nullptr,
                               const std::function<void(size_t done, size_t total)>& progress = {}) {
    RenResult r;
    if (!plan.CanRun()) { r.error = plan.error.empty() ? L"Fix the names marked in the preview first." : plan.error; return r; }
    std::vector<const RenItem*> work;
    for (const auto& it : plan.items) if (it.status == RenStatus::Ok) work.push_back(&it);
    Journal j;
    if (!MakeDirs(journalDir, nullptr)) { r.error = L"The history folder could not be created, so nothing was renamed."; return r; }
    r.journalPath = NewJournalPath(journalDir, L"rename");
    if (!j.Create(r.journalPath, L"Rename " + std::to_wstring(work.size()) + L" files")) { r.error = L"The undo journal could not be created, so nothing was renamed."; return r; }
    const std::wstring tag = L".ankh-rename-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"-";
    std::vector<std::wstring> temps(work.size());
    const size_t total = work.size() * 2;
    for (size_t i = 0; i < work.size(); ++i) {
        std::wstring why;
        if (Cancelled(cancel)) r.cancelled = true;
        else {
            temps[i] = JoinPath(ParentOf(work[i]->from), tag + std::to_wstring(i));
            why = JournaledMove(j, work[i]->from, temps[i], &work[i]->stamp);
        }
        if (r.cancelled || !why.empty()) {
            j.Close();
            const UndoReport u = UndoJournal(r.journalPath);
            r.error = r.cancelled ? std::wstring(L"Cancelled. No file was renamed.")
                                  : NameOf(work[i]->from) + L": " + why + L" No file was renamed.";
            if (!u.journalOk || !u.skipped.empty()) {
                r.error = L"The rename stopped and some files could not be put back. Use Undo on this operation.";
                r.skipped = u.skipped;
            }
            return r;
        }
        if (progress) progress(i + 1, total);
    }
    for (size_t i = 0; i < work.size(); ++i) {
        const std::wstring to = JoinPath(ParentOf(work[i]->from), work[i]->newName);
        const std::wstring why = JournaledMove(j, temps[i], to);
        if (why.empty()) ++r.renamed;
        else {
            // The new name was taken in the meantime: give the file its old name back rather than leaving a temporary one.
            const std::wstring back = UniquePath(ParentOf(work[i]->from), NameOf(work[i]->from));
            const std::wstring again = back.empty() ? why : JournaledMove(j, temps[i], back);
            r.skipped.push_back({ work[i]->from, again.empty() ? why + L" It kept the name " + NameOf(back) + L"." : why + L" It is now named " + NameOf(temps[i]) + L"; use Undo." });
        }
        if (progress) progress(work.size() + i + 1, total);
    }
    return r;
}

}  // namespace ak::util
