#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>

namespace ak {
// UI-thread only. No process identity, wall-clock time or persistence.
struct PressureRun {
    uint64_t first=0, last=0;
    int peak=0;
    bool ram=false;
    uint64_t Seconds() const { return (last-first)/1000; }
    bool Sustained() const { return Seconds()>=30; }
};
struct PressureSummary {
    PressureRun best;
    size_t samples=0;
    uint64_t coverageMs=0;
    bool gaps=false;
};
class RecentPressure {
    struct Point { uint64_t at; double cpu, ram; };
    std::deque<Point> points;
    bool enabled=true;
    static constexpr uint64_t window=900000, gap=2500;
    void Prune(uint64_t now) {
        if (!points.empty() && now<points.back().at) Clear();
        while (!points.empty() && now-points.front().at>=window) points.pop_front();
    }
public:
    bool Enabled() const { return enabled; }
    void Clear() { points.clear(); }
    void Enable(bool on) { enabled=on; if (!on) Clear(); }
    void Push(uint64_t now,uint64_t at,double cpu,double ram) {
        Prune(now);
        if (!enabled || !at || at>now || now-at>=gap) return;
        if (!points.empty() && at<=points.back().at) return;
        const auto valid=[](double v){return std::isfinite(v) && v>=0 && v<=100;};
        // Invalid frames are explicit boundaries. Never bridge them into a long run.
        if (!valid(cpu) || !valid(ram)) cpu=ram=-1;
        if (!points.empty() && points.back().at/1000==at/1000 && points.back().cpu>=0 && cpu>=0)
            points.pop_back();
        points.push_back({at,cpu,ram});
        if (points.size()>901) points.pop_front();
    }
    PressureSummary Read(uint64_t now) {
        Prune(now);
        PressureSummary out;
        PressureRun runs[2]{};
        uint64_t prev=0;
        for (const auto& p:points) {
            if (p.cpu<0 || (prev && p.at-prev>=gap)) {
                out.gaps=true; prev=0; runs[0]=runs[1]={};
                if (p.cpu<0) continue;
            }
            if (prev) out.coverageMs+=p.at-prev;
            prev=p.at;
            ++out.samples;
            for (int i=0;i<2;++i) {
                auto& r=runs[i];
                const double load=i ? p.ram : p.cpu;
                if (load<90) { r={}; continue; }
                if (!r.first) { r.first=p.at; r.ram=i!=0; }
                r.last=p.at;
                r.peak=std::max(r.peak,static_cast<int>(std::lround(load)));
                // Prefer the longest observed pressure, then the most recent.
                if (!out.best.first || r.Seconds()>out.best.Seconds() ||
                    (r.Seconds()==out.best.Seconds() && r.last>=out.best.last)) out.best=r;
            }
        }
        if (prev && now-prev>=gap) out.gaps=true;
        return out;
    }
    std::wstring Answer(uint64_t now,bool ar,bool compact=false) {
        if (!enabled) return ar ? L"سجل الأداء متوقف. تقدر تفعّله من ذاكرة أنوبيس." :
            L"Recent performance history is off. Enable it in Anubis Memory.";
        const auto s=Read(now);
        if (s.samples<2 || !s.coverageMs) return ar ? L"مفيش قراءات متصلة كفاية لتفسير البطء. جرّب تاني بعد شوية." :
            L"Too few connected samples to explain a slowdown. Try again shortly.";
        const auto& r=s.best;
        const auto span=std::to_wstring(s.coverageMs/1000);
        std::wstring text=ar ? L"خلال آخر ١٥ دقيقة، مدة القياس الفعلية "+span+L" ثانية. " :
            L"Measured "+span+L" seconds within the last 15 minutes. ";
        if (s.gaps) text+=ar ? L"استبعدت الفترات الناقصة. " : L"Gaps excluded. ";
        if (!r.first) return text+(ar ? L"مفيش ضغط واضح على المعالج أو الذاكرة في العينات المتاحة. السبب غير مؤكد." :
            L"No clear CPU or memory pressure in those samples. The cause is uncertain.");
        const auto peak=std::to_wstring(r.peak), duration=std::to_wstring(r.Seconds()), age=std::to_wstring((now-r.last)/1000);
        if (compact) text.clear();
        text+=ar ? (r.ram ? L"الذاكرة" : L"المعالج") : (r.ram ? L"RAM" : L"CPU");
        text+=ar ? L" وصل إلى "+peak+L"٪. آخر قراءة مرتفعة في الفترة دي من "+age+L" ثانية. " :
            L" peaked at "+peak+L"%. Last high reading in this interval was "+age+L" seconds ago. ";
        if (!compact && r.Seconds()) text+=ar ? L"استمر عند ٩٠٪ أو أكثر لمدة "+duration+L" ثانية. " :
            L"At least 90% for "+duration+L" seconds. ";
        return text+(r.Sustained() ? (ar ? L"ضغط مستمر ممكن يفسر البطء، لكن السبب مش مؤكد." :
            L"Sustained pressure could explain the slowdown, but does not prove the cause.") :
            (ar ? L"ارتفاع قصير، والدليل مش كفاية لتحديد السبب." : L"Brief spike. Insufficient evidence to identify the cause."));
    }
};

// Live graphs still advance in the foreground. In the background refresh static
// values less often, but always redraw the next visible frame after a gap.
class LiveFramePacer {
    uint64_t last=0;
    int page=-1, cpu=-1, ram=-1;
public:
    bool Due(uint64_t now,bool visible,bool foreground,int current,double c,double m,bool alert) {
        if (!visible) { last=0; return false; }
        const auto bucket=[](double x){return x>=0 && x<=100 ? static_cast<int>(x+0.5) : -1;};
        const int a=bucket(c), b=bucket(m);
        const bool stable=cpu==a && ram==b;
        if (!alert && last && now>=last && page==current &&
            now-last<(foreground ? 250u : stable ? 5000u : 3000u)) return false;
        last=now; page=current; cpu=a; ram=b;
        return true;
    }
};
}
