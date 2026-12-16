// actions_live.h - Anubis Omega 2: the live part of the Action Registry: the operation history file and the gate every Anubis action passes.
// The history (time, action, result, what was said) is a plain text file on this PC (ProgramData\AnkhCore\anubis_history.txt), the last 300 entries,
// shown in Settings > Anubis AI > What Anubis did, and can be cleared there. Nothing in it is sent anywhere. Included from app.cpp before the Anubis chat.
#pragma once
#include "eng_actions.h"

std::vector<ak::ActRecord> g_actHist; bool g_actLoaded = false;
inline std::wstring ActHistPath() { return DataDir() + L"\\anubis_history.txt"; }
inline void ActLoad() { if (g_actLoaded) return; g_actLoaded = true; g_actHist = ak::ActHistoryParse(Utf8ToW(ReadText(ActHistPath()))); }
inline void ActSave() {
    EnsureDir(DataDir());
    const std::string u = WToUtf8(ak::ActHistorySerialize(g_actHist));
    WriteAtomic(ActHistPath(), reinterpret_cast<const uint8_t*>(u.data()), u.size());
}
// A5: redact secrets/keys/tokens before writing local action history
inline std::wstring RedactActSummary(std::wstring s) {
    static const wchar_t* kSecrets[] = {L"AIza", L"gsk_", L"sk-", L"nvapi-", L"Bearer ", L"password=", L"token=", L"apiKey="};
    for (const wchar_t* pat : kSecrets) {
        size_t pos = s.find(pat);
        while (pos != std::wstring::npos) {
            if (pos > 0 && iswalnum(s[pos - 1])) { pos = s.find(pat, pos + 1); continue; }   // "task-", "disk-": not a key
            size_t end = s.find_first_of(L" \t\r\n,;\"'", pos);
            if (end == std::wstring::npos) end = s.size();
            s.replace(pos, end - pos, L"[REDACTED]");
            pos = s.find(pat, pos + 10);
        }
    }
    return s;
}
// UI thread. One line of history for something Anubis did (or refused to do).
inline void ActNote(const std::wstring& id, bool ok, const std::wstring& summary) {
    if (g_selftest) return;
    ActLoad();
    ak::ActHistoryAdd(g_actHist, static_cast<uint64_t>(std::time(nullptr)), id, ok, RedactActSummary(summary));
    ActSave();
}
// An action may only be NAMED: it must be in the registry and its parameters must pass. Returns "" when it may run, otherwise the reason (Arabic, for him to say).
inline std::wstring ActGate(const std::wstring& id, const std::map<std::wstring, std::wstring>& params) {
    const std::wstring why = ak::ActionValidate(id, params);
    if (why.empty()) return {};
    LogW(L"Anubis action refused: " + id + L" (" + why + L")");
    return L"الأمر ده مش في قايمة اللي أنا بنفّذه، أو الداتا اللي فيه مش سليمة (" + why + L"). ما نفّذتش حاجة.";
}
