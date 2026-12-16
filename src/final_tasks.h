#pragma once
#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace ak {
struct FinalTask {
    uint64_t id=0;
    std::wstring name;
    int progress=-1;
    size_t done=0,total=0;
    bool cancellable=false,stopping=false;
};
class TaskRegistry {
    std::mutex lock;
    uint64_t serial=0;
    struct Slot { std::wstring key; FinalTask data; };
    std::vector<Slot> slots;
public:
    uint64_t Start(const std::wstring& key,const std::wstring& name) {
        std::lock_guard guard(lock);
        for (const auto& s:slots) if (s.key==key) return 0;
        slots.push_back({key,{++serial,name}});
        return serial;
    }
    std::vector<FinalTask> Snapshot() {
        std::lock_guard guard(lock);
        std::vector<FinalTask> result;
        for (const auto& s:slots) result.push_back(s.data);
        return result;
    }
    bool Cancel(uint64_t id) {
        std::lock_guard guard(lock);
        for (auto& s:slots) if (s.data.id==id && s.data.cancellable && !s.data.stopping) {
            s.data.stopping=true; s.data.cancellable=false; return true;
        }
        return false;
    }
    // Called only between independently completable steps, never inside a write.
    bool Step(uint64_t id,size_t done,size_t total) {
        std::lock_guard guard(lock);
        for (auto& s:slots) if (s.data.id==id) {
            auto& t=s.data;
            t.done=done; t.total=total;
            t.progress=total?static_cast<int>(100*done/total):-1;
            t.cancellable=!t.stopping && done+1<total;
            return !t.stopping;
        }
        return false;
    }
    FinalTask Finish(uint64_t id) {
        std::lock_guard guard(lock);
        for (auto i=slots.begin();i!=slots.end();++i) if (i->data.id==id) {
            auto result=i->data; slots.erase(i); return result;
        }
        return {};
    }
};
inline TaskRegistry finalRegistry;
inline std::vector<FinalTask> FinalTasks(){ return finalRegistry.Snapshot(); }
inline bool CancelFinalTask(uint64_t id){ return finalRegistry.Cancel(id); }
}
