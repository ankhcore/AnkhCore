#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
namespace ak {
struct NoticeRecord {
    std::wstring kind;
    uint64_t source=0,at=0;
    unsigned count=1;
    bool urgent=false;
};
struct NoticeLog {
    std::deque<NoticeRecord> rows;
    unsigned deferred=0;
    NoticeRecord Add(const std::wstring& kind,uint64_t source,uint64_t now,bool urgent) {
        NoticeRecord next{kind,source,now,1,urgent};
        for (auto it=rows.begin();it!=rows.end();++it) {
            if (it->kind!=kind || it->source!=source || now-it->at>120000) continue;
            next.count=it->count+1;
            next.urgent|=it->urgent;
            rows.erase(it); break;
        }
        rows.push_front(next);
        if (rows.size()>50) rows.pop_back();
        return next;
    }
    unsigned Drain(bool quiet) {
        if (quiet) return 0;
        const unsigned n=deferred; deferred=0; return n;
    }
};
inline int RelativePos(int offset,int span) {
    return span<=0 ? 0 : std::clamp(static_cast<int>(10000LL*offset/span),0,10000);
}
inline int RestorePos(int fraction,int span) {
    return static_cast<int>(std::clamp(fraction,0,10000)*static_cast<int64_t>(std::max(span,0))/10000);
}
struct SelfLoad {
    uint64_t last=0, ticks=0, identity=0, highSince=0;
    double cpu=-1;
    bool notified=false, busy=false;
    bool Feed(uint64_t now,uint64_t key,uint64_t used,unsigned cores,bool work) {
        const auto delta=now-last;
        const bool valid=last && identity==key && delta>=1000 && delta<15000 && used>=ticks && cores && busy==work;
        cpu=valid ? (used-ticks)/(100.0*delta*cores) : -1;
        last=now; identity=key; ticks=used; busy=work;
        if (work || !valid || cpu<5) {highSince=0; notified=false; return false;}
        if (!highSince) highSince=now;
        if (now-highSince<60000 || notified) return false;
        return notified=true;
    }
};
inline int SafeResume(int page,int dashboard,int monitor,int about,bool interrupted,bool retry) {
    return interrupted && !retry && (page==monitor || page==about) ? page : dashboard;
}
}
