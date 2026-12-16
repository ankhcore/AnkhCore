// eng_slow_log.h - 4.6: the saved history behind "why was my PC slow yesterday". Only two things are kept, on this PC: when AnkhCore was
// measuring, and the stretches of 30 seconds or more with CPU or memory at 90% or above. No program names. Pure, so it is unit-tested.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ak {

struct SlowEpisode { int64_t from = 0, to = 0; int peak = 0; bool ram = false; };   // seconds since 1970
struct SlowSpan { int64_t from = 0, to = 0; };
struct SlowWindow { int64_t covered = 0; std::vector<SlowEpisode> episodes; };

class SlowLog {
    static constexpr int64_t kKeep = 7 * 86400, kGap = 10, kSustained = 30;
    static constexpr size_t kMax = 500;
    std::vector<SlowEpisode> done;
    std::vector<SlowSpan> spans;
    SlowEpisode run[2];       // the stretch going on now: CPU, memory (from == 0: none)
    bool measuring = false;   // the last span is still growing
    bool Close(int i) {
        const bool kept = run[i].from && run[i].to - run[i].from >= kSustained;
        if (kept) done.push_back(run[i]);
        run[i] = {};
        if (done.size() > kMax) done.erase(done.begin());
        return kept;
    }
    void Trim(int64_t now) {
        std::erase_if(done, [&](const SlowEpisode& e) { return e.to < now - kKeep; });
        std::erase_if(spans, [&](const SlowSpan& s) { return s.to < now - kKeep; });
        if (spans.size() > kMax) spans.erase(spans.begin());
    }
public:
    void Clear() { done.clear(); spans.clear(); run[0] = run[1] = {}; measuring = false; }
    // One reading. True: a sustained stretch just ended (worth saving at once).
    bool Push(int64_t now, double cpu, double ram) {
        bool added = false;
        const auto valid = [](double v) { return std::isfinite(v) && v >= 0 && v <= 100; };
        if (measuring && (now < spans.back().to || now - spans.back().to > kGap)) {
            added = Close(0) | Close(1);
            measuring = false;
        }
        if (!valid(cpu) || !valid(ram)) return added;
        if (!measuring) { Trim(now); spans.push_back({now, now}); measuring = true; }
        else spans.back().to = now;
        for (int i = 0; i < 2; ++i) {
            const double load = i ? ram : cpu;
            if (load < 90) { added |= Close(i); continue; }
            if (!run[i].from) run[i] = {now, now, 0, i != 0};
            run[i].to = now;
            run[i].peak = std::max(run[i].peak, static_cast<int>(std::lround(load)));
        }
        return added;
    }
    SlowWindow Read(int64_t from, int64_t to) const {
        SlowWindow w;
        for (const auto& s : spans) w.covered += std::max<int64_t>(0, std::min(s.to, to) - std::max(s.from, from));
        const auto take = [&](const SlowEpisode& e) { if (e.to > from && e.from < to) w.episodes.push_back(e); };
        for (const auto& e : done) take(e);
        for (const auto& r : run) if (r.from && r.to - r.from >= kSustained) take(r);
        std::sort(w.episodes.begin(), w.episodes.end(), [](const SlowEpisode& a, const SlowEpisode& b) { return a.to - a.from > b.to - b.from; });
        return w;
    }
    std::string Serialize() const {
        std::string out;
        const auto line = [&](char kind, int64_t a, int64_t b, int peak, int ram) {
            out += std::string(1, kind) + ' ' + std::to_string(a) + ' ' + std::to_string(b) + ' ' + std::to_string(peak) + ' ' + std::to_string(ram) + '\n';
        };
        for (const auto& s : spans) line('W', s.from, s.to, 0, 0);
        for (const auto& e : done) line('E', e.from, e.to, e.peak, e.ram);
        for (const auto& r : run) if (r.from && r.to - r.from >= kSustained) line('E', r.from, r.to, r.peak, r.ram);
        return out;
    }
    void Parse(const std::string& text) {
        Clear();
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at); if (end == std::string::npos) end = text.size();
            const std::string row = text.substr(at, end - at); at = end + 1;
            char kind = 0; long long a = 0, b = 0; int peak = 0, ram = 0;
            if (sscanf_s(row.c_str(), "%c %lld %lld %d %d", &kind, 1u, &a, &b, &peak, &ram) != 5 || a <= 0 || b < a) continue;
            if (kind == 'W' && spans.size() < kMax) spans.push_back({a, b});
            else if (kind == 'E' && done.size() < kMax && peak >= 0 && peak <= 100) done.push_back({a, b, peak, ram != 0});
        }
    }
};

// The answer for one period. It says how much of it was measured and never names a cause it did not see.
inline std::wstring SlowAnswer(const SlowWindow& w, bool ar) {
    const std::wstring minutes = std::to_wstring(w.covered / 60);
    if (w.covered < 60) return ar ? L"مفيش قراءات محفوظة عن امبارح: عنخ كور ما كانش بيقيس وقتها، أو السجل متمسح."
                                  : L"Nothing saved about yesterday: AnkhCore was not measuring then, or the history was cleared.";
    std::wstring t = ar ? L"امبارح عنخ كور قاس حوالي " + minutes + L" دقيقة بس من اليوم. " : L"Yesterday AnkhCore measured about " + minutes + L" minutes of the day. ";
    if (w.episodes.empty()) return t + (ar ? L"وفي الوقت ده ما شافش ضغط مستمر على المعالج أو الذاكرة. السبب غير معروف."
                                           : L"In that time it saw no sustained CPU or memory pressure. The cause is unknown.");
    for (size_t i = 0; i < w.episodes.size() && i < 3; ++i) {
        const SlowEpisode& e = w.episodes[i];
        const std::wstring what = e.ram ? (ar ? L"الذاكرة" : L"RAM") : (ar ? L"المعالج" : L"CPU");
        const std::wstring secs = std::to_wstring(e.to - e.from), peak = std::to_wstring(e.peak);
        t += ar ? what + L" فضل فوق ٩٠٪ لمدة " + secs + L" ثانية (أعلى قراءة " + peak + L"٪). "
                : what + L" stayed above 90% for " + secs + L" seconds (peak " + peak + L"%). ";
    }
    return t + (ar ? L"ده ممكن يفسّر البطء، لكنه مش دليل على السبب." : L"That could explain the slowness, but does not prove the cause.");
}

}  // namespace ak
