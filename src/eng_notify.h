// eng_notify.h - Omega 3: Message variety engine + unified notification queue (pure, unit-tested).
#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace ak {

enum class AnubisHumor { Serious = 0, Friendly = 1, Witty = 2 };
enum class NotifyPriority { Low = 0, Normal = 1, High = 2, Critical = 3 };
enum class NotifyPos { TopCentre = 0, BottomRight = 1 };

enum class MsgFamily {
    RamHigh = 0,
    DiskLow,
    TempElevated,
    TempHigh,
    TempCritical,
    TempRecovered,
    HungApp,
    ServiceDown,
    ScanClean,
    ScanIssues,
    AdvisorTip,
    CpuHog,
    NetDown,
    NetUp
};

// Rotates/varies through Egyptian street slang & tone templates so Anubis never repeats the same phrasing back-to-back.
class AnubisMsgEngine {
public:
    std::wstring Pick(MsgFamily fam, AnubisHumor humor, const std::wstring& subject = L"", const std::wstring& detail = L"") {
        const auto& pool = Templates(fam, humor);
        if (pool.empty()) return subject + (detail.empty() ? L"" : L" " + detail);
        const int fKey = static_cast<int>(fam) * 10 + static_cast<int>(humor);
        size_t idx = 0;
        if (pool.size() > 1) {
            static uint64_t s_salt = 0x9E3779B97F4A7C15ULL;
            s_salt = s_salt * 6364136223846793005ULL + 1442695040888963407ULL;
            idx = static_cast<size_t>((s_salt >> 32) % pool.size());
            auto it = lastIdx_.find(fKey);
            if (it != lastIdx_.end() && idx == it->second) idx = (idx + 1) % pool.size();
        }
        lastIdx_[fKey] = idx;
        std::wstring msg = pool[idx];
        ReplaceAll(msg, L"{s}", subject);
        ReplaceAll(msg, L"{d}", detail);
        return msg;
    }

private:
    std::map<int, size_t> lastIdx_;

    static void ReplaceAll(std::wstring& s, const std::wstring& from, const std::wstring& to) {
        if (from.empty()) return;
        size_t pos = 0;
        while ((pos = s.find(from, pos)) != std::wstring::npos) {
            s.replace(pos, from.size(), to);
            pos += to.size();
        }
    }

    static const std::vector<std::wstring>& Templates(MsgFamily fam, AnubisHumor humor) {
        static const std::vector<std::wstring> kRamSer = {
            L"الرام وصلت {s}%. أكبر استهلاك من: {d}.",
            L"تنبيه ذاكرة: الاستخدام حالياً {s}% ({d})."
        };
        static const std::vector<std::wstring> kRamFri = {
            L"الرام مضغوطة شوية عند {s}%، أكتر حاجة واخدة منها: {d}.",
            L"الذاكرة وصلت {s}% دلوقتي؛ تحب أفضيلك شوية رام أو نبص على {d}؟"
        };
        static const std::vector<std::wstring> kRamWit = {
            L"الرام بتستغيث عند {s}%! واضح إن {d} فاتح بوفيه مفتوح للذاكرة.",
            L"وصلنا {s}% رام — {d} قاعد متربع على الذاكرة ومش ناوي يقوم.",
            L"يا ساتر! الرام على {s}% و{d} ساحب النفس كله، تحب نهويها شوية؟",
            L"الذاكرة اتخنقت عند {s}% بسبب {d}.. نفضي شوية ولا نسيبه؟"
        };
        static const std::vector<std::wstring> kDiskSer = {
            L"المساحة الحرة على قرص النظام انخفضت إلى {s} ({d}).",
            L"تحذير مساحة: المتبقي {s} فقط على {d}."
        };
        static const std::vector<std::wstring> kDiskFri = {
            L"قرص النظام قرب يتملي، فاضل {s} بس على {d}. تحب ننظف المخلفات؟",
            L"المساحة الفاضية بقت {s} على {d}، خلينا نراجع الملفات الكبيرة."
        };
        static const std::vector<std::wstring> kTempEl = {
            L"حرارة {s} ارتفعت إلى {d}. راقب الأحمال الخلفية.",
            L"تنبيه حرارة متوسط: {s} عند {d}."
        };
        static const std::vector<std::wstring> kTempHi = {
            L"حرارة {s} عالية ({d})! خلينا نشوف إيه اللي ضاغط الجهاز.",
            L"تحذير: {s} وصلت {d}. يُفضل تقليل الحمل أو مراجعة التبريد."
        };
        static const std::vector<std::wstring> kTempCrit = {
            L"حرارة حرجة في {s}: {d}! تحقق من التبريد والعمليات الثقيلة فوراً.",
            L"خطر حراري: {s} وصلت {d} — لا يتم تعديل المراوح تلقائياً، راجع الحمل فوراً."
        };
        static const std::vector<std::wstring> kTempRec = {
            L"الحرارة استقرت: {s} رجعت للمعدل الطبيعي ({d}).",
            L"تمام، حرارة {s} هديت ونزلت لـ {d}."
        };
        static const std::vector<std::wstring> kHung = {
            L"برنامج {s} مش بيرد بقاله شوية.",
            L"نافذة {s} معلقة ومش بتستجيب؛ تحب تفتحها في Process Hunter؟",
            L"{s} واقف ومش بيستجيب للأوامر حالياً؛ نراجعه في Process Hunter؟"
        };
        static const std::vector<std::wstring> kSvc = {
            L"خدمة نظام مهمة متوقفة: {s}.",
            L"خدمة {s} (بدء تلقائي) واقفة حالياً.",
            L"تنبيه: الخدمة {s} متوقفة رغم إنها مضبوطة على البدء التلقائي."
        };
        static const std::vector<std::wstring> kClean = {
            L"الفحص خلص والجهاز نضيف ومفيش حاجة محتاجة تدخل.",
            L"كله تمام بعد الفحص، مفيش مخلفات تستاهل القلق.",
            L"تم الفحص ✅ جهازك مستقر ومفيش مشاكل ظاهرة."
        };
        static const std::vector<std::wstring> kIssues = {
            L"الفحص لقى {s} عناصر محتاجة مراجعة ({d}).",
            L"خلصت الفحص: في {s} حاجات تقدر تحسنها ({d})."
        };
        static const std::vector<std::wstring> kAdv = {
            L"اقتراح أداء: {s} ({d}).",
            L"لاحظت إن {s} ممكن يحسن السلاسة ({d})."
        };
        static const std::vector<std::wstring> kCpuSer = {
            L"استهلاك مرتفع للمعالج من {s} بنسبة {d}%.",
            L"تنبيه معالج: {s} يستهلك {d}% بشكل مستمر.",
            L"العملية {s} تستهلك {d}% من قدرة المعالج."
        };
        static const std::vector<std::wstring> kCpuFri = {
            L"المعالج مضغوط دلوقتي: {s} واخد {d}% لوحده؛ تحب نوطي أولويته أو نقفله؟",
            L"واخد بالك؟ {s} مستهلك {d}% من المعالج بقاله شوية. تحب نتصرف؟",
            L"{s} ساحب {d}% من البروسيسور حالياً؛ ممكن نخفف أولويته لو مش محتاجه.",
            L"ضغط مستمر على المعالج من {s} بنسبة {d}%. تحب نفتح إدارة العمليات؟",
            L"البروسيسور شغال جامد بسبب {s} ({d}%) — تحب نهدي اللعب شوية؟",
            L"فيه سحب تقيل على المعالج من {s} وصل {d}%؛ رأيك إيه؟"
        };
        static const std::vector<std::wstring> kCpuWit = {
            L"الحق 🔥 {s} فاشخ المعالج ({d}%) — نوطي أولويته ولا نقفله؟",
            L"{s} فارد عضلاته على المعالج وواخد {d}% لوحده! تحب نهديه شوية؟",
            L"البروسيسور بيصوت من {s} ({d}%) — عامل زحمة عالفاضي ولا إيه؟",
            L"{s} قرر يستولي على {d}% من المعالج ومش ناوي يسيبه! نعمله إيه؟",
            L"حمل {d}% على المعالج بسبب {s}.. ده واخد راحته زيادة أوي!",
            L"واضح إن {s} ناسي نفسه على البروسيسور ({d}%) — أتصرف معاه؟"
        };
        static const std::vector<std::wstring> kNetDown = {
            L"النت فصل 🔌 لحد ما يرجع هكمل بالأوامر المحلية على الجهاز.",
            L"انقطع الاتصال بالإنترنت حالياً؛ الميزات المحلية شغالة عادي.",
            L"مفيش اتصال نت دلوقتي 🌐 أول ما يرجع هقولك."
        };
        static const std::vector<std::wstring> kNetUp = {
            L"النت رجع ✅ أنا معاك أونلاين تاني.",
            L"الاتصال رجع تاني 🌐 تقدر تسألني أونلاين دلوقتي.",
            L"تمام، الإنترنت اشتغل من جديد ✅"
        };

        switch (fam) {
            case MsgFamily::RamHigh:
                return humor == AnubisHumor::Serious ? kRamSer : humor == AnubisHumor::Witty ? kRamWit : kRamFri;
            case MsgFamily::DiskLow:
                return humor == AnubisHumor::Serious ? kDiskSer : kDiskFri;
            case MsgFamily::TempElevated: return kTempEl;
            case MsgFamily::TempHigh:     return kTempHi;
            case MsgFamily::TempCritical: return kTempCrit;
            case MsgFamily::TempRecovered:return kTempRec;
            case MsgFamily::HungApp:      return kHung;
            case MsgFamily::ServiceDown:  return kSvc;
            case MsgFamily::ScanClean:    return kClean;
            case MsgFamily::ScanIssues:   return kIssues;
            case MsgFamily::AdvisorTip:   return kAdv;
            case MsgFamily::CpuHog:
                return humor == AnubisHumor::Serious ? kCpuSer : humor == AnubisHumor::Witty ? kCpuWit : kCpuFri;
            case MsgFamily::NetDown:      return kNetDown;
            case MsgFamily::NetUp:        return kNetUp;
        }
        return kClean;
    }
};

struct UnifiedNotice {
    std::wstring key;
    std::wstring title;
    std::wstring text;
    NotifyPriority priority = NotifyPriority::Normal;
    uint64_t createdAt = 0;
    uint64_t ttlMs = 8000;
    bool sticky = false;
};

// Bounded priority notification queue with deduplication and quiet-hours gating.
class UnifiedNotifyQueue {
public:
    size_t maxPending = 16;

    bool Push(UnifiedNotice n, bool quietHoursNow, uint64_t nowMs) {
        if (n.text.empty()) return false;
        if (quietHoursNow && n.priority < NotifyPriority::Critical) return false;
        n.createdAt = nowMs;
        if (!n.key.empty()) {
            for (auto& e : items_) {
                if (e.key == n.key) {
                    e = std::move(n);
                    Sort();
                    return true;
                }
            }
        }
        if (items_.size() >= maxPending) {
            // Drop lowest-priority oldest item if new item has >= priority
            auto worst = std::min_element(items_.begin(), items_.end(), [](const UnifiedNotice& a, const UnifiedNotice& b) {
                if (a.priority != b.priority) return static_cast<int>(a.priority) < static_cast<int>(b.priority);
                return a.createdAt < b.createdAt;
            });
            if (worst != items_.end() && static_cast<int>(worst->priority) <= static_cast<int>(n.priority)) {
                items_.erase(worst);
            } else {
                return false;
            }
        }
        items_.push_back(std::move(n));
        Sort();
        return true;
    }

    bool PopNext(UnifiedNotice& out, uint64_t nowMs) {
        Expire(nowMs);
        if (items_.empty()) return false;
        out = std::move(items_.front());
        items_.pop_front();
        return true;
    }

    void Expire(uint64_t nowMs) {
        for (auto it = items_.begin(); it != items_.end();) {
            if (!it->sticky && it->ttlMs > 0 && nowMs > it->createdAt && (nowMs - it->createdAt) >= it->ttlMs * 3) {
                it = items_.erase(it);
            } else {
                ++it;
            }
        }
    }

    size_t Size() const { return items_.size(); }
    void Clear() { items_.clear(); }

private:
    std::deque<UnifiedNotice> items_;
    void Sort() {
        std::stable_sort(items_.begin(), items_.end(), [](const UnifiedNotice& a, const UnifiedNotice& b) {
            if (a.priority != b.priority) return static_cast<int>(a.priority) > static_cast<int>(b.priority);
            return a.createdAt < b.createdAt;
        });
    }
};

}  // namespace ak
