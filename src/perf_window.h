#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace ak {
struct DashboardPerfSample {
    double cpu=0, ram=0;
    uint64_t start=0, end=0, sequence=0;
    int mode=0;
};
class PerfWindow {
    std::array<DashboardPerfSample,10> frames{};
    size_t used=0, cursor=0;
    uint64_t last=0;
    int profile=0;
public:
    void Push(double cpu, double ram, uint64_t timestamp, uint64_t sequence, int mode) {
        const bool valid = std::isfinite(cpu) && std::isfinite(ram) &&
                           cpu>=0 && cpu<=100 && ram>=0 && ram<=100 && timestamp;
        if (!valid || mode!=profile || timestamp<last || timestamp-last>=5000) used=cursor=0;
        if (!valid) return;
        profile=mode;
        last=timestamp;
        frames[cursor]={cpu,ram,timestamp,timestamp,sequence,mode};
        cursor=(cursor+1)%frames.size();
        if (used<frames.size()) ++used;
    }
    bool Read(uint64_t now, DashboardPerfSample& value, uint64_t after=0) const {
        if (used!=frames.size() || now<last || now-last>=5000 || frames[cursor].sequence<=after) return false;
        value=frames[cursor];
        value.end=last;
        value.sequence=frames[(cursor+frames.size()-1)%frames.size()].sequence;
        value.cpu=value.ram=0;
        for (const auto& f:frames) {value.cpu+=f.cpu; value.ram+=f.ram;}
        value.cpu/=frames.size();
        value.ram/=frames.size();
        return true;
    }
};
inline int ProfileFrameInterval(bool liveOnly, bool calm) {
    return liveOnly ? (calm ? 66 : 33) : (calm ? 33 : 16);
}
}
