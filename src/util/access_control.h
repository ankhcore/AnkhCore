// AnkhCore 3.1 utilities - Access Control: show owner and permissions; take ownership and grant access as two separate steps.
// Before anything is changed, the item's original security descriptor is written to a backup file, flushed and read back.
// Windows and program folders are refused. Links are never followed.
#pragma once
#include "util_core.h"
#include <aclapi.h>
#include <sddl.h>

namespace ak::util {

struct AccessEntry {
    std::wstring account, rights;
    DWORD mask = 0;
    bool allow = true, inherited = false;
};
struct AccessInfo {
    std::wstring error, path, owner, currentUser;
    bool ownedByCurrentUser = false, inheritanceOff = false, noAcl = false;
    std::vector<AccessEntry> entries;
    bool canRead = false, canWrite = false, canModify = false, fullControl = false;   // what the current user can really do
    std::wstring changeBlocked;      // non-empty = AnkhCore will not change this item
};
inline std::wstring AccountName(PSID sid) {
    if (!sid) return L"(none)";
    wchar_t name[256], domain[256]; DWORD n = 256, d = 256; SID_NAME_USE use;
    if (LookupAccountSidW(nullptr, sid, name, &n, domain, &d, &use)) return domain[0] ? std::wstring(domain) + L"\\" + name : std::wstring(name);
    LPWSTR text = nullptr;
    if (!ConvertSidToStringSidW(sid, &text)) return L"(unknown)";
    const std::wstring s = text; LocalFree(text);
    return s;
}
inline std::wstring RightsLabel(DWORD m) {
    GENERIC_MAPPING map{ FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS };
    MapGenericMask(&m, &map);
    auto has = [m](DWORD bits) { return (m & bits) == bits; };
    if (has(FILE_ALL_ACCESS)) return L"Full control";
    const DWORD modify = FILE_GENERIC_READ | FILE_GENERIC_WRITE | FILE_GENERIC_EXECUTE | DELETE;
    if (has(modify)) return L"Modify";
    if (has(FILE_GENERIC_READ) && has(FILE_GENERIC_WRITE)) return L"Read and write";
    if (has(FILE_GENERIC_READ | FILE_GENERIC_EXECUTE)) return L"Read and execute";
    if (has(FILE_GENERIC_READ)) return L"Read";
    if (has(FILE_GENERIC_WRITE)) return L"Write";
    return L"Special";
}
// The signed-in token's user SID.
inline std::vector<uint8_t> CurrentUserSid() {
    std::vector<uint8_t> out;
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return out;
    DWORD size = 0; GetTokenInformation(tok, TokenUser, nullptr, 0, &size);
    std::vector<uint8_t> buf(size);
    if (size && GetTokenInformation(tok, TokenUser, buf.data(), size, &size)) {
        PSID sid = reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid;
        out.assign(static_cast<uint8_t*>(sid), static_cast<uint8_t*>(sid) + GetLengthSid(sid));
    }
    CloseHandle(tok);
    return out;
}
// What Windows would really grant this process on the item (deny entries, groups and ownership included).
inline DWORD EffectiveAccess(PSECURITY_DESCRIPTOR sd) {
    HANDLE tok = nullptr, imp = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY, &tok)) return 0;
    DWORD granted = 0;
    if (DuplicateToken(tok, SecurityImpersonation, &imp)) {
        GENERIC_MAPPING map{ FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS };
        PRIVILEGE_SET ps{}; DWORD len = sizeof(ps); BOOL status = FALSE;
        if (!AccessCheck(sd, imp, MAXIMUM_ALLOWED, &map, &ps, &len, &granted, &status) || !status) granted = 0;
        CloseHandle(imp);
    }
    CloseHandle(tok);
    return granted;
}
constexpr SECURITY_INFORMATION kAccessParts = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
struct SdHolder {
    PSECURITY_DESCRIPTOR sd = nullptr; PSID owner = nullptr, group = nullptr; PACL dacl = nullptr;
    SdHolder() = default; SdHolder(const SdHolder&) = delete;
    ~SdHolder() { if (sd) LocalFree(sd); }
    DWORD Load(const std::wstring& path) {
        if (sd) { LocalFree(sd); sd = nullptr; }
        return GetNamedSecurityInfoW(Long(path).c_str(), SE_FILE_OBJECT, kAccessParts, &owner, &group, &dacl, nullptr, &sd);
    }
};
inline std::wstring SddlOf(PSECURITY_DESCRIPTOR sd) {
    LPWSTR text = nullptr;
    if (!ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, SDDL_REVISION_1, kAccessParts, &text, nullptr)) return {};
    const std::wstring s = text; LocalFree(text);
    return s;
}
inline std::wstring AccessChangeBlocked(const std::wstring& realPath, const ProtectedRoots& roots) {
    const std::wstring why = ProtectedReason(realPath, roots);
    if (why.empty()) return {};
    return why + L" Permissions there are never changed by AnkhCore.";
}
inline AccessInfo InspectAccess(const std::wstring& path, const ProtectedRoots& roots) {
    AccessInfo r;
    r.path = FullPath(path);
    if (r.path.empty() || !PathTaken(r.path)) { r.error = L"The file or folder does not exist."; return r; }
    const std::wstring real = RealPath(r.path);
    r.changeBlocked = real.empty() ? std::wstring(L"The real location cannot be determined.") : AccessChangeBlocked(real, roots);
    const std::vector<uint8_t> me = CurrentUserSid();
    if (!me.empty()) r.currentUser = AccountName(const_cast<uint8_t*>(me.data()));
    SdHolder h;
    const DWORD rc = h.Load(r.path);
    if (rc != ERROR_SUCCESS) {
        r.error = rc == ERROR_ACCESS_DENIED ? L"Windows does not let this account read the permissions. Run as administrator."
                                            : L"The permissions could not be read (error " + std::to_wstring(rc) + L").";
        return r;
    }
    r.owner = AccountName(h.owner);
    r.ownedByCurrentUser = !me.empty() && h.owner && EqualSid(h.owner, const_cast<uint8_t*>(me.data()));
    SECURITY_DESCRIPTOR_CONTROL control = 0; DWORD revision = 0;
    if (GetSecurityDescriptorControl(h.sd, &control, &revision)) r.inheritanceOff = (control & SE_DACL_PROTECTED) != 0;
    r.noAcl = h.dacl == nullptr;
    if (h.dacl)
        for (DWORD i = 0; i < h.dacl->AceCount; ++i) {
            void* p = nullptr;
            if (!GetAce(h.dacl, i, &p)) continue;
            const auto* header = static_cast<ACE_HEADER*>(p);
            if (header->AceType != ACCESS_ALLOWED_ACE_TYPE && header->AceType != ACCESS_DENIED_ACE_TYPE) continue;
            auto* ace = static_cast<ACCESS_ALLOWED_ACE*>(p);
            AccessEntry e;
            e.allow = header->AceType == ACCESS_ALLOWED_ACE_TYPE;
            e.inherited = (header->AceFlags & INHERITED_ACE) != 0;
            e.mask = ace->Mask;
            e.account = AccountName(&ace->SidStart);
            e.rights = RightsLabel(ace->Mask);
            r.entries.push_back(e);
        }
    const DWORD g = EffectiveAccess(h.sd);
    r.canRead = (g & FILE_GENERIC_READ) == FILE_GENERIC_READ;
    r.canWrite = (g & FILE_GENERIC_WRITE) == FILE_GENERIC_WRITE;
    r.canModify = r.canRead && r.canWrite && (g & DELETE);
    r.fullControl = (g & FILE_ALL_ACCESS) == FILE_ALL_ACCESS;
    return r;
}

enum class AccessChange { TakeOwnership, GrantModify, GrantFullControl };
// Shown to the user before they confirm.
inline std::wstring ExplainAccessChange(AccessChange c, bool recursive) {
    std::wstring s = c == AccessChange::TakeOwnership
        ? L"Your account becomes the owner. This alone does not let you open or change anything; it lets you change the permissions."
        : c == AccessChange::GrantModify
        ? L"Your account gets permission to read, change and delete. Existing permissions are kept."
        : L"Your account gets full control, including changing permissions. Existing permissions are kept.";
    if (recursive) s += L" This applies to the folder and everything inside it. Links to other places are skipped.";
    return s + L" Programs running as you get the same access. The original permissions are saved first.";
}
struct AccessResult {
    std::wstring error;              // non-empty = nothing was changed
    std::wstring backupPath;         // RestoreAccess() puts the originals back
    size_t changed = 0, unchanged = 0;
    bool cancelled = false, truncated = false;
    std::vector<OpIssue> failed;
};
constexpr size_t kMaxAccessItems = 100000;

// One item. The original descriptor is saved (and flushed) before the change.
inline std::wstring ChangeOne(const std::wstring& path, AccessChange change, PSID me, Journal& backup, bool& changed) {
    changed = false;
    SdHolder h;
    if (h.Load(path) != ERROR_SUCCESS) return L"Its current permissions cannot be read, so it was left alone.";
    const std::wstring original = SddlOf(h.sd);
    if (original.empty()) return L"Its current permissions cannot be saved, so it was left alone.";
    const FileStamp stamp = StampOf(path);
    if (!stamp.ok) return L"It cannot be opened, so it was left alone.";
    if (!(stamp.attributes & FILE_ATTRIBUTE_DIRECTORY) && stamp.links > 1) return L"It has more than one name (hard link); changing it would change the others too.";
    if (change == AccessChange::TakeOwnership) {
        if (h.owner && EqualSid(h.owner, me)) return {};
    } else {
        if (!h.dacl) return {};   // no permission list at all: everyone already has full access, and adding one would REMOVE access
        const DWORD want = change == AccessChange::GrantFullControl ? FILE_ALL_ACCESS : (FILE_GENERIC_READ | FILE_GENERIC_WRITE | FILE_GENERIC_EXECUTE | DELETE);
        if ((EffectiveAccess(h.sd) & want) == want) return {};
    }
    // B <path> <volume> <fileId> <inheritanceProtected> <sddl>
    SECURITY_DESCRIPTOR_CONTROL control = 0; DWORD revision = 0;
    GetSecurityDescriptorControl(h.sd, &control, &revision);
    if (!backup.Line(L"B\t" + path + L"\t" + std::to_wstring(stamp.volume) + L"\t" + std::to_wstring(stamp.id) + L"\t" +
                     ((control & SE_DACL_PROTECTED) ? L"1" : L"0") + L"\t" + original))
        return L"The backup could not be written, so it was left alone.";
    std::vector<wchar_t> name;
    const std::wstring lp = Long(path);
    name.assign(lp.begin(), lp.end()); name.push_back(0);
    DWORD rc;
    if (change == AccessChange::TakeOwnership) rc = SetNamedSecurityInfoW(name.data(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, me, nullptr, nullptr, nullptr);
    else {
        EXPLICIT_ACCESSW ea{};
        ea.grfAccessPermissions = change == AccessChange::GrantFullControl ? FILE_ALL_ACCESS : (FILE_GENERIC_READ | FILE_GENERIC_WRITE | FILE_GENERIC_EXECUTE | DELETE);
        ea.grfAccessMode = GRANT_ACCESS;
        ea.grfInheritance = (stamp.attributes & FILE_ATTRIBUTE_DIRECTORY) ? SUB_CONTAINERS_AND_OBJECTS_INHERIT : NO_INHERITANCE;
        ea.Trustee.TrusteeForm = TRUSTEE_IS_SID; ea.Trustee.TrusteeType = TRUSTEE_IS_USER;
        ea.Trustee.ptstrName = reinterpret_cast<LPWSTR>(me);
        PACL merged = nullptr;
        rc = SetEntriesInAclW(1, &ea, h.dacl, &merged);
        if (rc == ERROR_SUCCESS) rc = SetNamedSecurityInfoW(name.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, merged, nullptr);
        if (merged) LocalFree(merged);
    }
    if (rc != ERROR_SUCCESS) return rc == ERROR_ACCESS_DENIED ? L"Access denied. Take ownership first, or run as administrator."
                                                              : L"Windows could not change it (error " + std::to_wstring(rc) + L").";
    // Verify: read it back.
    SdHolder after;
    if (after.Load(path) != ERROR_SUCCESS) return L"Changed, but the result could not be verified.";
    if (change == AccessChange::TakeOwnership && !(after.owner && EqualSid(after.owner, me))) return L"Windows did not change the owner.";
    changed = true;
    return {};
}
inline AccessResult ApplyAccess(const std::wstring& path, AccessChange change, bool recursive, bool confirmed, const std::wstring& backupDir,
                                const ProtectedRoots& roots, const std::atomic<bool>* cancel = nullptr) {
    AccessResult r;
    if (!confirmed) { r.error = L"Changing permissions needs a confirmation."; return r; }
    const std::wstring full = FullPath(path);
    const std::wstring real = full.empty() ? full : RealPath(full);
    if (real.empty()) { r.error = L"The file or folder does not exist or cannot be opened."; return r; }
    r.error = AccessChangeBlocked(real, roots);
    if (!r.error.empty()) return r;
    if (kTestBuild && !InTestArea(real)) { TestRefused(L"change permissions of " + real); r.error = L"Refused in the test build."; return r; }
    std::vector<uint8_t> me = CurrentUserSid();
    if (me.empty()) { r.error = L"The current user could not be determined."; return r; }
    // Present only in an elevated process; without them Windows applies the ordinary rules.
    EnablePrivilege(SE_TAKE_OWNERSHIP_NAME); EnablePrivilege(SE_BACKUP_NAME); EnablePrivilege(SE_RESTORE_NAME);
    Journal backup;
    if (!MakeDirs(backupDir, nullptr)) { r.error = L"The backup folder could not be created, so nothing was changed."; return r; }
    r.backupPath = NewJournalPath(backupDir, L"permissions");
    if (!backup.Create(r.backupPath, L"Permissions of " + real)) { r.error = L"The backup could not be created, so nothing was changed."; return r; }

    size_t seen = 0;
    auto one = [&](const std::wstring& p) {
        if (++seen > kMaxAccessItems) { r.truncated = true; return; }
        bool did = false;
        const std::wstring why = ChangeOne(p, change, me.data(), backup, did);
        if (!why.empty()) r.failed.push_back({ p, why }); else if (did) ++r.changed; else ++r.unchanged;
    };
    // Parents first: after the folder is changed it can be listed.
    std::vector<std::wstring> pending{ real };
    one(real);
    while (recursive && !pending.empty() && !r.truncated) {
        const std::wstring dir = pending.back(); pending.pop_back();
        WIN32_FIND_DATAW fd;
        HANDLE f = FindFirstFileW(Long(JoinPath(dir, L"*")).c_str(), &fd);
        if (f == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_ACCESS_DENIED) r.failed.push_back({ dir, L"Its contents cannot be listed." });
            continue;
        }
        do {
            if (Cancelled(cancel)) { r.cancelled = true; break; }
            const std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(fd.dwReserved0)) continue;
            const std::wstring child = JoinPath(dir, n);
            one(child);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) pending.push_back(child);
        } while (!r.truncated && FindNextFileW(f, &fd));
        FindClose(f);
        if (r.cancelled) break;
    }
    return r;
}
struct RestoreResult {
    bool backupOk = false;
    size_t restored = 0;
    std::vector<OpIssue> failed;
};
// Puts back each saved owner and permission list, newest first, only on the very same file or folder.
// Restoring an owner other than yourself needs administrator rights.
inline RestoreResult RestoreAccess(const std::wstring& backupPath, const ProtectedRoots& roots) {
    RestoreResult r;
    std::vector<uint8_t> raw;
    if (!ReadAll(Long(backupPath), raw)) return r;
    std::vector<std::vector<std::wstring>> rows;
    for (const auto& line : Split(Utf8ToW(std::string(raw.begin(), raw.end())), L'\n')) {
        const auto f = Split(line, L'\t');
        if (f.size() == 6 && f[0] == L"B") rows.push_back(f);
        if (f.size() == 2 && f[0] == L"J") r.backupOk = true;
    }
    if (!r.backupOk) return r;
    EnablePrivilege(SE_TAKE_OWNERSHIP_NAME); EnablePrivilege(SE_BACKUP_NAME); EnablePrivilege(SE_RESTORE_NAME);
    for (size_t k = rows.size(); k-- > 0;) {
        const auto& f = rows[k];
        const std::wstring path = f[1];
        const std::wstring real = RealPath(path);
        if (real.empty()) { r.failed.push_back({ path, L"It is no longer there." }); continue; }
        if (!AccessChangeBlocked(real, roots).empty()) { r.failed.push_back({ path, L"It is in a protected location." }); continue; }
        if (kTestBuild && !InTestArea(real)) { TestRefused(L"restore permissions of " + real); r.failed.push_back({ path, L"Refused in the test build." }); continue; }
        const FileStamp s = StampOf(path);
        const uint64_t id = _wcstoui64(f[3].c_str(), nullptr, 10);
        if (!s.ok || (id && (s.id != id || s.volume != static_cast<uint32_t>(wcstoul(f[2].c_str(), nullptr, 10))))) {
            r.failed.push_back({ path, L"A different file now has this name." }); continue;
        }
        PSECURITY_DESCRIPTOR sd = nullptr;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(f[5].c_str(), SDDL_REVISION_1, &sd, nullptr)) { r.failed.push_back({ path, L"The saved permissions are damaged." }); continue; }
        PSID owner = nullptr; PACL dacl = nullptr; BOOL present = FALSE, def = FALSE;
        GetSecurityDescriptorOwner(sd, &owner, &def);
        GetSecurityDescriptorDacl(sd, &present, &dacl, &def);
        const std::wstring lp = Long(path);
        std::vector<wchar_t> name(lp.begin(), lp.end()); name.push_back(0);
        const SECURITY_INFORMATION daclInfo = DACL_SECURITY_INFORMATION | (f[4] == L"1" ? PROTECTED_DACL_SECURITY_INFORMATION : UNPROTECTED_DACL_SECURITY_INFORMATION);
        DWORD rc = present ? SetNamedSecurityInfoW(name.data(), SE_FILE_OBJECT, daclInfo, nullptr, nullptr, dacl, nullptr) : ERROR_SUCCESS;
        SdHolder now;
        if (rc == ERROR_SUCCESS && owner && now.Load(path) == ERROR_SUCCESS && !(now.owner && EqualSid(now.owner, owner)))
            rc = SetNamedSecurityInfoW(name.data(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, owner, nullptr, nullptr, nullptr);
        // The call above updates what the files inside inherit, but it also adds the "auto-inherited" mark. Where the original
        // did not have it, write the saved list once more as it was.
        if (rc == ERROR_SUCCESS && present) {
            SECURITY_DESCRIPTOR_CONTROL saved = 0; DWORD revision = 0;
            if (GetSecurityDescriptorControl(sd, &saved, &revision) && !(saved & SE_DACL_AUTO_INHERITED) &&
                !SetFileSecurityW(lp.c_str(), DACL_SECURITY_INFORMATION, sd))
                rc = GetLastError();
        }
        LocalFree(sd);
        if (rc == ERROR_SUCCESS) ++r.restored;
        else r.failed.push_back({ path, L"Windows could not restore it (error " + std::to_wstring(rc) + L"). Run as administrator." });
    }
    return r;
}

}  // namespace ak::util
