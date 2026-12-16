// browser_ai.h - 4.1.0.5 (owner): Anubis can think with the AI built into the browser (Gemini Nano in Chrome, the Edge model),
// with no key and no internet. The browser starts AnkhCore.exe as its "native messaging host" when the AnkhCore toolkit loads;
// that small process passes questions from AnkhCore (a named pipe) to the toolkit (stdin/stdout) and the answers back.
//   AnkhCore UI --pipe--> host (AnkhCore.exe chrome-extension://...) --stdio--> toolkit background.js --> LanguageModel
// Self-contained (Win32 + std only), so the Anubis client can include it.
#pragma once
#include "anubis_voice.h"
#include "browser_speech_timing.h"
#include "eng_text_sanitize.h"
#include <windows.h>
#include <condition_variable>
#include <chrono>
#include <functional>
#include <algorithm>
#include <atomic>
#include "json_min.h"
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ak {

inline constexpr wchar_t kBrowserAiPipe[] = L"\\\\.\\pipe\\AnkhCoreBrowserAI";
inline constexpr wchar_t kBrowserAiHostName[] = L"com.ankhcore.bridge";
inline constexpr wchar_t kBrowserAiExtId[] = L"oihnihbjfkflciojnmfbfchfdnikjlmf";   // fixed by the "key" in the toolkit's manifest

inline std::wstring BrowserAiDir() {
    wchar_t b[MAX_PATH]{}; GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH);
    std::wstring d = std::wstring(b) + L"\\AnkhCore"; CreateDirectoryW(d.c_str(), nullptr); return d;
}
inline std::wstring BrowserAiStatusFile() { return BrowserAiDir() + L"\\browser-ai.txt"; }   // before 4.1.0.7 (one browser)
// 4.1.0.7 (owner: "it says Brave, and I have Chrome"): each browser has its own status file and its own pipe, so a browser
// without the AI (Brave) never hides one that has it (Chrome, Edge). The name is letters only.
inline std::wstring BrowserAiKey(const std::string& browser) {
    std::wstring k; for (char ch : browser) if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) k.push_back(static_cast<wchar_t>(ch));
    return k.empty() ? L"Browser" : k.substr(0, 24);
}
inline std::wstring BrowserAiStatusFileOf(const std::string& browser) { return BrowserAiDir() + L"\\browser-ai-" + BrowserAiKey(browser) + L".txt"; }
inline std::wstring BrowserAiPipeOf(const std::string& browser) { return std::wstring(kBrowserAiPipe) + L"-" + BrowserAiKey(browser); }
inline std::wstring BrowserAiNativeMessagingKey(const std::string& browser) {
    // Opera's documented Windows native-messaging location is the shared Chrome host key.
    const wchar_t* root = browser == "Edge" ? L"Software\\Microsoft\\Edge" :
        browser == "Brave" ? L"Software\\BraveSoftware\\Brave-Browser" : L"Software\\Google\\Chrome";
    return std::wstring(root) + L"\\NativeMessagingHosts\\" + kBrowserAiHostName;
}

inline bool BaReadAll(HANDLE h, void* p, DWORD n) {
    auto* c = static_cast<char*>(p);
    while (n) { DWORD got = 0; if (!ReadFile(h, c, n, &got, nullptr) || !got) return false; c += got; n -= got; }
    return true;
}
inline bool BaWriteAll(HANDLE h, const void* p, DWORD n) {
    auto* c = static_cast<const char*>(p);
    while (n) { DWORD put = 0; if (!WriteFile(h, c, n, &put, nullptr) || !put) return false; c += put; n -= put; }
    return true;
}
// one message: 4-byte length (native order) + UTF-8 JSON; the same framing on stdio and on the pipe
inline bool BaRead(HANDLE h, std::string& m) {
    uint32_t len = 0;
    if (!BaReadAll(h, &len, 4) || len > (8u << 20)) return false;
    m.assign(len, '\0');
    return !len || BaReadAll(h, m.data(), len);
}
inline bool BaWrite(HANDLE h, const std::string& m) {
    const uint32_t len = static_cast<uint32_t>(m.size());
    return BaWriteAll(h, &len, 4) && BaWriteAll(h, m.data(), len) && (FlushFileBuffers(h) || true);
}
inline std::string BaField(const std::string& j, const char* key) {   // a plain string field (ids, status words)
    const std::string k = std::string("\"") + key + "\":\"";
    const size_t p = j.find(k);
    if (p == std::string::npos) return {};
    const size_t s = p + k.size(), e = j.find('"', s);
    return e == std::string::npos ? std::string() : j.substr(s, e - s);
}
inline std::string BaEsc(const std::string& s) {
    std::string o; o.reserve(s.size() + 16);
    for (unsigned char c : s) {
        if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o.push_back(static_cast<char>(c));
    }
    return o;
}
inline std::string BaReadText(const std::wstring& f) {
    HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    std::string s(4096, '\0'); DWORD got = 0; ReadFile(h, s.data(), 4096, &got, nullptr); CloseHandle(h); s.resize(got); return s;
}
inline void BaWriteText(const std::wstring& f, const std::string& s) {
    const std::wstring tmp = f + L".new";   // 4.2.1.9: written beside, then swapped in, so a reader never sees half a file
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD put = 0; const bool whole = WriteFile(h, s.data(), static_cast<DWORD>(s.size()), &put, nullptr) && put == s.size(); CloseHandle(h);
    if (!whole || !MoveFileExW(tmp.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileW(tmp.c_str());
}

// ---- the host process (started by the browser). Never returns.
inline int BrowserAiHostMain() {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (in == INVALID_HANDLE_VALUE || out == INVALID_HANDLE_VALUE || !in || !out) return 1;
    static std::mutex mx, outMx;
    static std::condition_variable cv;
    static std::map<std::string, std::string> replies;
    static std::map<std::string, std::string> partials;
    static bool gone = false;
    static std::string myBrowser;
    std::thread([in] {   // everything the toolkit says: its status, and answers
        std::string m;
        while (BaRead(in, m)) {
            if (m.find("\"type\":\"status\"") != std::string::npos) {
                { std::lock_guard<std::mutex> lk(mx); myBrowser = BaField(m, "browser"); }
                BaWriteText(BrowserAiStatusFileOf(BaField(m, "browser")), BaField(m, "status") + "\n" +
                    BaField(m, "browser") + "\n" + BaField(m, "heartbeat") + "\n");
                cv.notify_all();
            } else {
                const auto id = BaField(m, "id");
                const auto type = BaField(m, "type");
                std::lock_guard<std::mutex> lk(mx);
                const auto pending = partials.find(id);
                if (pending == partials.end()) continue;
                if (type == "reply") replies[id] = m;
                else if (type == "partial") pending->second = m;
                cv.notify_all();
            }
        }
        std::string mine;
        { std::lock_guard<std::mutex> lk(mx); gone = true; mine = myBrowser; cv.notify_all(); }
        if (!mine.empty()) DeleteFileW(BrowserAiStatusFileOf(mine).c_str());   // the browser closed: its status goes with it
        ExitProcess(0);
    }).detach();
    std::wstring pipeName;
    {   // the pipe is named after the browser, known from its first status
        std::unique_lock<std::mutex> lk(mx);
        cv.wait(lk, [] { return gone || !myBrowser.empty(); });
        pipeName = BrowserAiPipeOf(myBrowser);
    }
    for (;;) {
        HANDLE p = CreateNamedPipeW(pipeName.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, PIPE_UNLIMITED_INSTANCES, 1 << 16, 1 << 16, 0, nullptr);
        if (p == INVALID_HANDLE_VALUE) { Sleep(1000); continue; }
        if (!ConnectNamedPipe(p, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) { CloseHandle(p); continue; }
        std::thread([p, out] {
            std::string req;
            if (BaRead(p, req)) {
                const std::string id = BaField(req, "id");
                bool registered;
                { std::lock_guard<std::mutex> lk(mx); registered = partials.try_emplace(id).second; }
                if (!registered) { DisconnectNamedPipe(p); CloseHandle(p); return; }
                bool sent;
                { std::lock_guard<std::mutex> lk(outMx); sent = BaWrite(out, req); }
                std::string reply;
                {
                    std::unique_lock<std::mutex> lk(mx);
                    const auto replyLimit = BaField(req, "type") == "speak" ? std::chrono::milliseconds(kBrowserSpeechBridgeDeadlineMs) : std::chrono::seconds(90);
                    const auto until = std::chrono::steady_clock::now() + replyLimit;
                    while (sent && cv.wait_until(lk, until, [&] { return gone || replies.count(id) || !partials.at(id).empty(); })) {
                        if (gone || replies.count(id)) break;
                        std::string partial;
                        partial.swap(partials.at(id));
                        lk.unlock();
                        sent = BaWrite(p, partial);
                        lk.lock();
                    }
                    if (replies.count(id)) { reply = replies[id]; replies.erase(id); }
                    partials.erase(id);
                }
                if (reply.empty()) reply = "{\"type\":\"reply\",\"id\":\"" + id + "\",\"ok\":false,\"error\":\"The browser did not answer.\"}";
                BaWrite(p, reply);
            }
            FlushFileBuffers(p); DisconnectNamedPipe(p); CloseHandle(p);
        }).detach();
    }
}

// ---- AnkhCore's side
inline bool BrowserAiPipeExistsOf(const std::string& browser) { const std::wstring n = BrowserAiPipeOf(browser); return WaitNamedPipeW(n.c_str(), 1) || GetLastError() == ERROR_SEM_TIMEOUT; }
struct BrowserAiInfo { std::string browser, state; bool heartbeat = false; };
struct BrowserAiConnection { std::wstring browser, state; bool pipe = false, heartbeat = false; };
inline std::wstring BrowserAiConnectionsText(const std::vector<BrowserAiConnection>& rows, bool ar) {
    std::wstring out = ar ? L"اتصالات الذكاء المحلي بالمتصفحات:\r\n" : L"Local browser AI connections:\r\n";
    if (rows.empty()) return out + (ar ? L"لا توجد جسور محلية مسجلة." : L"No local browser bridges are registered.");
    for (const auto& row : rows) {
        const bool ready = row.pipe && row.heartbeat && row.state == L"available";
        out += row.browser + L": ";
        out += ar ? (ready ? L"متصل وجاهز" : row.pipe ? L"الجسر متصل، الذكاء غير جاهز" : L"غير متصل")
                  : (ready ? L"connected and ready" : row.pipe ? L"bridge connected, AI not ready" : L"not connected");
        out += L"\r\n";
    }
    return out;
}
// Every browser connected now (its host is running), each with what its toolkit said: available / downloadable / downloading / unavailable / no-api.
inline std::vector<BrowserAiInfo> BrowserAiAll() {
    std::vector<BrowserAiInfo> v;
    WIN32_FIND_DATAW fd; HANDLE fh = FindFirstFileW((BrowserAiDir() + L"\\browser-ai-*.txt").c_str(), &fd);
    if (fh == INVALID_HANDLE_VALUE) return v;
    do {
        const std::string t = BaReadText(BrowserAiDir() + L"\\" + fd.cFileName);
        const size_t nl = t.find('\n');
        if (nl == std::string::npos) continue;
        const size_t endBrowser = t.find('\n', nl + 1);
        BrowserAiInfo i{t.substr(nl + 1, endBrowser - nl - 1), t.substr(0, nl),
                        endBrowser != std::string::npos && t.compare(endBrowser + 1, 2, "1\n") == 0};
        if (BrowserAiPipeExistsOf(i.browser) || i.state != "available") v.push_back(i);
    } while (FindNextFileW(fh, &fd));
    FindClose(fh);
    return v;
}
inline std::vector<BrowserAiConnection> BrowserAiConnectionSnapshot() {
    const auto all = BrowserAiAll();
    std::vector<BrowserAiConnection> rows;
    for (const std::string name : {"Chrome", "Edge", "Opera", "Brave"}) {
        const auto it = std::find_if(all.begin(), all.end(), [&](const BrowserAiInfo& i) { return i.browser == name; });
        rows.push_back({Utf8ToW(name), it == all.end() ? std::wstring() : Utf8ToW(it->state),
                        BrowserAiPipeExistsOf(name), it != all.end() && it->heartbeat});
    }
    return rows;
}
// The best of them: one whose AI is ready first.
inline std::string BrowserAiState(std::string* browser = nullptr) {
    const auto all = BrowserAiAll();
    const BrowserAiInfo* best = nullptr;
    for (const auto& i : all) if (i.state == "available" && BrowserAiPipeExistsOf(i.browser)) { best = &i; break; }
    if (!best) for (const auto& i : all) if (i.state == "downloadable" || i.state == "downloading") { best = &i; break; }
    if (!best && !all.empty()) best = &all.front();
    if (browser) *browser = best ? best->browser : std::string();
    return best ? best->state : std::string();
}
inline bool BrowserAiPipeExists() { std::string b; return !BrowserAiState(&b).empty() && BrowserAiPipeExistsOf(b); }
// A toolkit older than this AnkhCore sends no heartbeat. 0.7.0 stays loaded until it is reloaded by hand: it cannot speak and does not
// answer in time, so it is not asked; the app says which browser needs the Reload.
inline bool BrowserAiCurrent(const std::string& browser) { for (const auto& i : BrowserAiAll()) if (i.browser == browser) return i.heartbeat; return false; }
inline bool BrowserAiReady() { std::string b; return BrowserAiState(&b) == "available" && BrowserAiPipeExistsOf(b) && BrowserAiCurrent(b); }
// Ask the browser's AI. reply: the toolkit's JSON ({"ok":true,"text":"..."}). False when no browser answered.
inline bool BrowserAiAsk(const std::string& system, const std::string& prompt, std::string& reply,
                         const std::function<void(const std::string&)>& onPartial = {},
                         const std::function<bool()>& cancelled = {}) {
    std::string browser;
    if (BrowserAiState(&browser) != "available") return false;
    const bool edgeSource = Lower(Utf8ToW(browser)).find(L"edge") != std::wstring::npos;
    const std::wstring pipe = BrowserAiPipeOf(browser);
    HANDLE h = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 3 && h == INVALID_HANDLE_VALUE; ++i) {
        h = CreateFileW(pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) WaitNamedPipeW(pipe.c_str(), 2000);
        else if (h == INVALID_HANDLE_VALUE) return false;
    }
    if (h == INVALID_HANDLE_VALUE) return false;
    static std::atomic<uint64_t> sequence{0};
    const std::string id = "a" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(++sequence);
    bool ok = BaWrite(h, "{\"type\":\"ask\",\"id\":\"" + id + "\",\"system\":\"" + BaEsc(system) + "\",\"prompt\":\"" + BaEsc(prompt) +
                        "\"" + (onPartial ? ",\"stream\":true" : "") + "}");
    while (ok) {
        DWORD available = 0;
        if (cancelled && cancelled()) {
            HANDLE stop = CreateFileW(pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (stop != INVALID_HANDLE_VALUE) {
                BaWrite(stop, "{\"type\":\"cancel-ask\",\"id\":\"cancel-" + id + "\",\"requestId\":\"" + id + "\"}");
                CloseHandle(stop);
            }
            ok = false;
            break;
        }
        if (!PeekNamedPipe(h, nullptr, 0, nullptr, &available, nullptr)) { ok = false; break; }
        if (available < sizeof(uint32_t)) { Sleep(25); continue; }
        if (!(ok = BaRead(h, reply))) break;
        if (edgeSource) reply = StripInvisibleAiMarkersUtf8(std::move(reply));
        if (BaField(reply, "type") != "partial") break;
        JVal frame;
        if (!onPartial || !JsonParse(reply, frame)) continue;
        const auto* text = frame.Get("text");
        if (text && text->Is(JVal::Str)) onPartial(text->s);
    }
    CloseHandle(h);
    return ok && reply.find("\"ok\":true") != std::string::npos;
}
// 4.1.0.7: the browser speaks for Anubis (its own voices; Edge has natural Arabic ones). Any connected browser will do,
// Edge first. Its AI does not need to be ready for this.
inline std::string BrowserVoiceBrowser(const std::string& skip = {}) {
    std::string pick;
    for (const auto& i : BrowserAiAll()) {
        if (i.browser == skip || !i.heartbeat || !BrowserAiPipeExistsOf(i.browser)) continue;
        if (pick.empty() || i.browser.find("Edge") != std::string::npos) pick = i.browser;
    }
    return pick;
}
inline bool BrowserSend(const std::string& browser, const std::string& json, std::string& reply,
                        const std::function<void(const std::string&)>& progress = {}, DWORD readLimitMs = 0) {
    const std::wstring pipe = BrowserAiPipeOf(browser);
    HANDLE h = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 3 && h == INVALID_HANDLE_VALUE; ++i) {
        h = CreateFileW(pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) WaitNamedPipeW(pipe.c_str(), readLimitMs ? 50 : 2000);
        else if (h == INVALID_HANDLE_VALUE) return false;
    }
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = BaWrite(h, json);
    const auto started = GetTickCount64();
    while (ok) {
        if (readLimitMs) {
            DWORD available = 0;
            if (!PeekNamedPipe(h, nullptr, 0, nullptr, &available, nullptr) || GetTickCount64() - started >= readLimitMs) {
                ok = false; break;
            }
            if (available < sizeof(uint32_t)) { Sleep(25); continue; }
        }
        if (!(ok = BaRead(h, reply))) break;
        if (BaField(reply, "type") != "partial") break;
        if (progress) progress(reply);
    }
    CloseHandle(h);
    return ok;
}
inline bool BrowserPing(const std::string& browser) {
    static std::atomic<uint64_t> sequence{0};
    std::string reply;
    const std::string id = "ping-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(++sequence);
    return BrowserSend(browser, "{\"type\":\"ping\",\"id\":\"" + id + "\"}", reply, {}, 1500) &&
           reply.find("\"ok\":true") != std::string::npos;
}
inline std::mutex g_browserSpeechMutex;
inline uint64_t g_browserSpeechSequence = 0;
inline std::string g_browserSpeakingIn;

inline void BrowserSpeakStop();
inline bool BrowserSpeakAsync(const std::string& textUtf8, ULONGLONG requestStart = 0, AnubisSynth fallback = {}) {
    const std::string browser = BrowserVoiceBrowser();
    if (browser.empty() || textUtf8.empty()) return false;
    uint64_t sequence;
    {
        std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
        sequence = g_browserSpeechSequence = std::max<uint64_t>(GetTickCount64(), g_browserSpeechSequence + 1);
        g_browserSpeakingIn = browser;
        g_extSpeaking = true;
    }
    // The extension's 170 s playback deadline is authoritative; don't guess audio duration from character count.
    // The 180 s native watchdog leaves room for voice discovery while remaining ahead of the 185 s pipe bound.
    const DWORD limitMs = kBrowserSpeechWatchdogMs;
    std::thread([sequence, limitMs] {
        Sleep(limitMs);
        bool late = false;
        { std::lock_guard<std::mutex> lock(g_browserSpeechMutex); late = sequence == g_browserSpeechSequence && g_extSpeaking; }
        if (late) { LogW(L"Anubis voice: the browser never said it had finished; speaking ended after " + std::to_wstring(limitMs / 1000) + L" s."); BrowserSpeakStop(); }
    }).detach();
    const auto started = requestStart ? requestStart : GetTickCount64();
    const auto audible = std::make_shared<std::atomic<bool>>(false);
    // No sound after a few seconds: leave the browser and speak with the next voice, instead of staying silent until the watchdog.
    std::thread([sequence, audible, textUtf8, started, fallback] {
        Sleep(kBrowserSpeechStartMs);
        std::string in;
        uint64_t order;
        {
            std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
            if (*audible || !fallback || sequence != g_browserSpeechSequence || !g_extSpeaking) return;
            in = g_browserSpeakingIn;
            order = g_browserSpeechSequence = std::max<uint64_t>(GetTickCount64(), g_browserSpeechSequence + 1);
            g_extSpeaking = false;
        }
        LogW(L"Anubis voice: no sound from " + Utf8ToW(in) + L"; speaking with the next voice.");
        AnubisVoiceEngine::Get().SpeakAsync(Utf8ToW(textUtf8), fallback, started);
        std::string reply;
        BrowserSend(in, "{\"type\":\"stop\",\"id\":\"q" + std::to_string(order) + "\",\"order\":" + std::to_string(order) + "}", reply, {}, 3000);
    }).detach();
    std::thread([browser, textUtf8, sequence, started, audible, fallback = std::move(fallback)] {
        const std::string order = std::to_string(sequence);
        const std::string request = "{\"type\":\"speak\",\"id\":\"s" + order + "\",\"order\":" + order + ",\"audioProgress\":true,\"text\":\"" + BaEsc(textUtf8) + "\"";
        std::string reply;
        bool heard = false;
        std::string checkpoint;
        const auto progress = [&](const std::string& frame) {
            const auto part = BaField(frame, "checkpoint");
            if (!part.empty() && part.size() <= 4 && part.find_first_not_of("0123456789") == std::string::npos)
                checkpoint = part;
            if (heard || BaField(frame, "firstAudioMs").empty()) return;
            heard = true;
            *audible = true;
            LogI(L"Anubis timing: first browser audio in " + std::to_wstring(GetTickCount64() - started) + L" ms.");
        };
        bool received = BrowserSend(browser, request + "}", reply, progress);
        {
            const std::string resume = received ? BaField(reply, "resumePart") : checkpoint;
            const bool validResume = !resume.empty() && resume.size() <= 4 && resume.find_first_not_of("0123456789") == std::string::npos;
            if ((!heard && (!received || (reply.find("\"ok\":true") == std::string::npos && BaField(reply, "firstAudioMs").empty()))) ||
                BaField(reply, "error") == "start-timeout" || validResume) {
                const std::string alternate = BrowserVoiceBrowser(browser);
                bool retry = false;
                {
                    std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
                    if (!alternate.empty() && sequence == g_browserSpeechSequence && g_extSpeaking) {
                        g_browserSpeakingIn = alternate;
                        retry = true;
                    }
                }
                if (retry) {
                    LogW(L"Anubis voice: switching to " + Utf8ToW(alternate) + L" after a browser playback failure.");
                    reply.clear();
                    received = BrowserSend(alternate, request + (validResume ? ",\"resumePart\":" + resume : "") + "}", reply, progress);
                }
            }
        }
        const std::string firstAudioMs = BaField(reply, "firstAudioMs");
        if (!heard && !firstAudioMs.empty() && firstAudioMs.size() <= 6 && firstAudioMs.find_first_not_of("0123456789") == std::string::npos)
            LogI(L"Anubis voice: first browser audio in " + Utf8ToW(firstAudioMs) + L" ms.");
        std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
        if (sequence != g_browserSpeechSequence) return;
        if (fallback && !heard && checkpoint.empty() && firstAudioMs.empty() &&
            (!received || reply.find("\"ok\":true") == std::string::npos)) {
            LogW(L"Anubis voice: browser playback did not start; trying the configured voice provider.");
            AnubisVoiceEngine::Get().SpeakAsync(Utf8ToW(textUtf8), fallback, started);
        }
        g_extSpeaking = false;
    }).detach();
    return true;
}
inline void BrowserSpeakStop() {
    std::string browser;
    uint64_t sequence;
    {
        std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
        if (!g_extSpeaking) return;
        g_extSpeaking = false;
        browser = g_browserSpeakingIn;
        sequence = g_browserSpeechSequence = std::max<uint64_t>(GetTickCount64(), g_browserSpeechSequence + 1);
    }
    std::thread([browser, sequence] {
        const std::string order = std::to_string(sequence);
        std::string reply;
        BrowserSend(browser, "{\"type\":\"stop\",\"id\":\"x" + order + "\",\"order\":" + order + "}", reply);
    }).detach();
}
// 4.2.1.8 (owner): the browser speaks English only. An Arabic reply is first translated by the browser's own AI, on this PC
// (Chrome: about 2 s once warm, much longer the first time). False when there is no browser voice or no AI to translate.
inline bool BrowserSpeakTranslatedAsync(const std::string& arabicUtf8, ULONGLONG requestStart, AnubisSynth fallback, std::function<void()> failed) {
    const std::string browser = BrowserVoiceBrowser();
    if (browser.empty() || arabicUtf8.empty() || !BrowserAiReady()) return false;
    uint64_t sequence;
    {
        std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
        sequence = g_browserSpeechSequence = std::max<uint64_t>(GetTickCount64(), g_browserSpeechSequence + 1);
        g_browserSpeakingIn = browser;
        g_extSpeaking = true;
    }
    std::thread([sequence, arabicUtf8, requestStart, fallback = std::move(fallback), failed = std::move(failed)] {
        std::string reply, english;
        const auto replaced = [sequence] { std::lock_guard<std::mutex> lock(g_browserSpeechMutex); return sequence != g_browserSpeechSequence || !g_extSpeaking; };
        JVal answer;
        if (BrowserAiAsk("Translate the user's Arabic message into short, natural spoken English. Answer with the translation only.", arabicUtf8, reply, {}, replaced) &&
            reply.find("\"ok\":true") != std::string::npos && JsonParse(reply, answer))
            if (const auto* text = answer.Get("text"); text && text->Is(JVal::Str)) english = text->s;
        {
            std::lock_guard<std::mutex> lock(g_browserSpeechMutex);
            if (sequence != g_browserSpeechSequence || !g_extSpeaking) return;   // stopped, or a newer reply took over
            g_extSpeaking = false;
        }
        bool arabic = false;
        for (const wchar_t c : Utf8ToW(english)) arabic = arabic || (c >= 0x0600 && c <= 0x06FF);
        while (!english.empty() && (english.back() == '\n' || english.back() == ' ')) english.pop_back();
        if (english.empty() || arabic || !BrowserSpeakAsync(english, requestStart, fallback)) failed();
    }).detach();
    return true;
}
inline const bool kBrowserStopHooked = (g_extStop = &BrowserSpeakStop, true);
// Tell Chrome, Edge and Brave that AnkhCore.exe is the toolkit's host. Per user (HKCU); cheap, done at every start.
inline void BrowserAiRegister() {
    wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::string path; for (const wchar_t* c = exe; *c; ++c) { if (*c == L'\\') path += "\\\\"; else { char b[8]{}; WideCharToMultiByte(CP_UTF8, 0, c, 1, b, 8, nullptr, nullptr); path += b; } }
    std::string id; for (const wchar_t* c = kBrowserAiExtId; *c; ++c) id += static_cast<char>(*c);
    const std::wstring manifest = BrowserAiDir() + L"\\browser-ai-host.json";
    BaWriteText(manifest, "{\n  \"name\": \"com.ankhcore.bridge\",\n  \"description\": \"AnkhCore\",\n  \"path\": \"" + path +
                          "\",\n  \"type\": \"stdio\",\n  \"allowed_origins\": [\"chrome-extension://" + id + "/\"]\n}\n");
    for (const wchar_t* root : {L"Software\\Google\\Chrome", L"Software\\Microsoft\\Edge", L"Software\\BraveSoftware\\Brave-Browser"}) {
        HKEY k = nullptr;
        const std::wstring key = std::wstring(root) + L"\\NativeMessagingHosts\\" + kBrowserAiHostName;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
            RegSetValueExW(k, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(manifest.c_str()), static_cast<DWORD>((manifest.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(k);
        }
    }
}

} // namespace ak
