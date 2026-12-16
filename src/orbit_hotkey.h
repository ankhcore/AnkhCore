// AnkhCore Quick Orbit — global low-level mouse & keyboard hook manager + live shortcut recorder.
// Event-driven (zero polling), safe RAII/explicit teardown, never leaves orphaned hooks on exit.
#pragma once
#include "orbit_model.h"
#include <atomic>

namespace ak {

constexpr UINT WM_ORBIT_TRIGGER  = WM_APP + 60;  // wParam: 1 = down/open, 0 = up/release
constexpr UINT WM_ORBIT_RECORDED = WM_APP + 61;  // wParam: 1 = captured, 0 = cancelled; lParam: packed (mods << 16) | (kind << 12) | vk

struct OrbitHookDiag {
    bool mouseHookActive = false;
    bool kbHookActive = false;
    bool recording = false;
    uint64_t triggerCount = 0;
    uint64_t lastEventMs = 0;
};

class OrbitHookManager {
public:
    static OrbitHookManager& Get() { static OrbitHookManager m; return m; }

    ~OrbitHookManager() { Shutdown(); }

    void Init(HWND notifyWnd) { notifyWnd_ = notifyWnd; }   // no hook until the saved settings ask for one

    void ApplyConfig(bool enabled, const OrbitShortcut& trigger, OrbitActivationMode mode) {
        ApplyConfig(enabled, std::vector<OrbitShortcut>{trigger}, mode);
    }
    // 4.1.0.7 (owner): several shortcuts open the Orbit (up to 8). One that would take an everyday button from the whole
    // system is never hooked (edited or old settings file).
    void ApplyConfig(bool enabled, const std::vector<OrbitShortcut>& triggers, OrbitActivationMode mode) {
        int n = 0; bool mouse = false, kb = false;
        for (const OrbitShortcut& t : triggers) {
            if (n >= 8 || !t.Valid() || !OrbitRefuseReason(t).empty()) continue;
            packed_[n++] = static_cast<uint32_t>(PackShortcut(t.kind, t.vk, t.mods));
            (t.kind == OrbitTriggerKind::Mouse ? mouse : kb) = true;
        }
        count_ = n; hasMouse_ = mouse; hasKb_ = kb;
        enabled_ = enabled;
        mode_ = static_cast<int>(mode);
        triggerDown_ = false;
        SyncHooks();
    }

    void StartRecording(HWND replyWnd = nullptr) {
        if (replyWnd) notifyWnd_ = replyWnd;
        recording_ = true;
        SyncHooks();
    }

    void StopRecording() {
        recording_ = false;
        SyncHooks();
    }

    bool IsRecording() const { return recording_; }

    OrbitHookDiag Diagnostics() const {
        return {mouseOn_.load(), kbOn_.load(), recording_.load(), triggerCount_.load(), lastEventMs_.load()};
    }

    void Shutdown() {
        recording_ = false;
        enabled_ = false;
        triggerDown_ = false;
        StopThread();
    }

private:
    OrbitHookManager() = default;

    static UINT CurrentMods() {
        UINT m = 0;
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m |= MOD_CONTROL;
        if (GetAsyncKeyState(VK_MENU) & 0x8000) m |= MOD_ALT;
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) m |= MOD_SHIFT;
        if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) m |= MOD_WIN;
        return m;
    }

    static bool IsModifierVk(UINT vk) {
        return vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL ||
               vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU ||
               vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT ||
               vk == VK_LWIN || vk == VK_RWIN;
    }

    static LPARAM PackShortcut(OrbitTriggerKind kind, UINT vk, UINT mods) {
        return static_cast<LPARAM>(((mods & 0xF) << 16) | ((static_cast<UINT>(kind) & 0xF) << 12) | (vk & 0xFFF));
    }

public:
    static OrbitShortcut UnpackShortcut(LPARAM lp) {
        OrbitShortcut s;
        s.vk = static_cast<UINT>(lp & 0xFFF);
        s.kind = static_cast<OrbitTriggerKind>((lp >> 12) & 0xF);
        s.mods = static_cast<UINT>((lp >> 16) & 0xF);
        return s;
    }

private:
    static constexpr UINT kSyncMessage = WM_APP + 90;
    void SyncHooks() {
        wantMouse_ = recording_ || (enabled_ && hasMouse_);
        wantKb_ = recording_ || (enabled_ && hasKb_);
        if (!wantMouse_ && !wantKb_) { StopThread(); return; }
        if (!thread_) {
            HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            ready_ = ready;
            thread_ = CreateThread(nullptr, 0, ThreadProc, this, 0, &threadId_);
            if (thread_) WaitForSingleObject(ready, 2000);
            ready_ = nullptr; CloseHandle(ready);
        }
        if (thread_) PostThreadMessageW(threadId_, kSyncMessage, 0, 0);
    }
    void StopThread() {
        if (!thread_) return;
        PostThreadMessageW(threadId_, WM_QUIT, 0, 0);
        WaitForSingleObject(thread_, 2000);
        CloseHandle(thread_); thread_ = nullptr; threadId_ = 0;
        mouseOn_ = false; kbOn_ = false;
    }
    void Install() {   // on the hook thread only
        if (wantMouse_ && !mouseHook_) mouseHook_ = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(nullptr), 0);
        else if (!wantMouse_ && mouseHook_) { UnhookWindowsHookEx(mouseHook_); mouseHook_ = nullptr; }
        if (wantKb_ && !kbHook_) kbHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, GetModuleHandleW(nullptr), 0);
        else if (!wantKb_ && kbHook_) { UnhookWindowsHookEx(kbHook_); kbHook_ = nullptr; }
        mouseOn_ = mouseHook_ != nullptr; kbOn_ = kbHook_ != nullptr;
    }
    static DWORD WINAPI ThreadProc(LPVOID p) {
        auto* self = static_cast<OrbitHookManager*>(p);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        MSG msg;
        PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);   // create the queue before anyone posts to it
        if (self->ready_) SetEvent(self->ready_);
        self->Install();
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) if (msg.message == kSyncMessage) self->Install();
        if (self->mouseHook_) { UnhookWindowsHookEx(self->mouseHook_); self->mouseHook_ = nullptr; }
        if (self->kbHook_) { UnhookWindowsHookEx(self->kbHook_); self->kbHook_ = nullptr; }
        return 0;
    }

    static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
        if (code == HC_ACTION && lp) {
            auto& self = Get();
            const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lp);
            if (!(ms->flags & LLMHF_INJECTED)) {
                UINT vk = 0;
                bool isDown = false, isUp = false;
                switch (wp) {
                    case WM_MBUTTONDOWN: vk = VK_MBUTTON; isDown = true; break;
                    case WM_MBUTTONUP:   vk = VK_MBUTTON; isUp = true; break;
                    case WM_XBUTTONDOWN: vk = (HIWORD(ms->mouseData) == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2; isDown = true; break;
                    case WM_XBUTTONUP:   vk = (HIWORD(ms->mouseData) == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2; isUp = true; break;
                    case WM_LBUTTONDOWN: vk = VK_LBUTTON; isDown = true; break;
                    case WM_LBUTTONUP:   vk = VK_LBUTTON; isUp = true; break;
                    case WM_RBUTTONDOWN: vk = VK_RBUTTON; isDown = true; break;
                    case WM_RBUTTONUP:   vk = VK_RBUTTON; isUp = true; break;
                    default: break;
                }
                if (vk != 0) {
                    const UINT mods = CurrentMods();
                    if (self.recording_ && isDown) {
                        // plain left and right clicks keep working while recording (they could never be a trigger)
                        if ((vk != VK_LBUTTON && vk != VK_RBUTTON) || mods != 0) {
                            self.recording_ = false;
                            if (self.notifyWnd_) {
                                PostMessageW(self.notifyWnd_, WM_ORBIT_RECORDED, 1, PackShortcut(OrbitTriggerKind::Mouse, vk, mods));
                            }
                            return 1;
                        }
                    } else if (self.enabled_ && (isDown ? self.Matches(OrbitTriggerKind::Mouse, vk, mods) && !OverTaskbar(ms->pt)
                                                        : self.triggerDown_ && self.Matches(OrbitTriggerKind::Mouse, vk, ~0u))) {
                        // 4.1.0.7 (owner): over the taskbar the button keeps its own job (the middle click closes a program there)
                        if (isDown) {
                            self.triggerDown_ = true;
                            ++self.triggerCount_;
                            self.lastEventMs_ = GetTickCount64();
                            if (self.notifyWnd_) PostMessageW(self.notifyWnd_, WM_ORBIT_TRIGGER, 1, 0);
                            return 1;   // consume trigger button so browser/Explorer doesn't navigate Back/Forward
                        }
                        if (isUp && self.triggerDown_) {
                            self.triggerDown_ = false;
                            if (self.mode_ == static_cast<int>(OrbitActivationMode::PressAndHold) && self.notifyWnd_) {
                                PostMessageW(self.notifyWnd_, WM_ORBIT_TRIGGER, 0, 0);
                            }
                            return 1;
                        }
                    }
                }
            }
        }
        return CallNextHookEx(Get().mouseHook_, code, wp, lp);
    }

    static LRESULT CALLBACK KbProc(int code, WPARAM wp, LPARAM lp) {
        if (code == HC_ACTION && lp) {
            auto& self = Get();
            const auto* ks = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp);
            if (!(ks->flags & LLKHF_INJECTED)) {
                const UINT vk = ks->vkCode;
                const bool isDown = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);
                const bool isUp = (wp == WM_KEYUP || wp == WM_SYSKEYUP);
                if (!IsModifierVk(vk)) {
                    const UINT mods = CurrentMods();
                    if (self.recording_ && isDown) {
                        self.recording_ = false;
                        if (vk == VK_ESCAPE && mods == 0) {
                            if (self.notifyWnd_) PostMessageW(self.notifyWnd_, WM_ORBIT_RECORDED, 0, 0);
                        } else {
                            if (self.notifyWnd_) {
                                PostMessageW(self.notifyWnd_, WM_ORBIT_RECORDED, 1, PackShortcut(OrbitTriggerKind::Keyboard, vk, mods));
                            }
                        }
                        return 1;
                    }
                    if (self.enabled_ && self.Matches(OrbitTriggerKind::Keyboard, vk, isDown ? mods : ~0u)) {
                        if (isDown) {
                            if (!self.triggerDown_) {
                                self.triggerDown_ = true;
                                ++self.triggerCount_;
                                self.lastEventMs_ = GetTickCount64();
                                if (self.notifyWnd_) PostMessageW(self.notifyWnd_, WM_ORBIT_TRIGGER, 1, 0);
                            }
                            return 1;
                        }
                        if (isUp && self.triggerDown_) {
                            self.triggerDown_ = false;
                            if (self.mode_ == static_cast<int>(OrbitActivationMode::PressAndHold) && self.notifyWnd_) {
                                PostMessageW(self.notifyWnd_, WM_ORBIT_TRIGGER, 0, 0);
                            }
                            return 1;
                        }
                    }
                }
            }
        }
        return CallNextHookEx(Get().kbHook_, code, wp, lp);
    }

    // mods ~0u: any modifiers (the release of a shortcut whose modifier was let go first)
    bool Matches(OrbitTriggerKind kind, UINT vk, UINT mods) const {
        const int n = count_;
        for (int i = 0; i < n; ++i) {
            const OrbitShortcut s = UnpackShortcut(static_cast<LPARAM>(packed_[i].load()));
            if (s.kind == kind && s.vk == vk && (mods == ~0u || s.mods == mods)) return true;
        }
        return false;
    }
    static bool OverTaskbar(POINT pt) {
        HWND w = WindowFromPoint(pt);
        if (!w) return false;
        wchar_t cls[64]{};
        GetClassNameW(GetAncestor(w, GA_ROOT), cls, 64);
        return wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0;
    }
    std::atomic<uint32_t> packed_[8]{};
    std::atomic<int> count_{0};
    std::atomic<bool> hasMouse_{false}, hasKb_{false};
    HHOOK mouseHook_ = nullptr;
    HHOOK kbHook_ = nullptr;
    HWND notifyWnd_ = nullptr;
    std::atomic<bool> enabled_{false};
    std::atomic<bool> recording_{false};
    std::atomic<bool> triggerDown_{false};
    std::atomic<uint64_t> triggerCount_{0};
    std::atomic<uint64_t> lastEventMs_{0};
    std::atomic<int> triggerKind_{0}, mode_{0};
    std::atomic<UINT> triggerVk_{0}, triggerMods_{0};
    std::atomic<bool> wantMouse_{false}, wantKb_{false}, mouseOn_{false}, kbOn_{false};
    HANDLE thread_ = nullptr, ready_ = nullptr;
    DWORD threadId_ = 0;
};

}  // namespace ak
