#pragma once
#include <string>
#include <unordered_map>
#include <vector>

// N5: Three Complete Experience Profiles ("الوشوش الثلاثة"):
//   1. Gamer        (Gaming Theme, Performance Mod Pack, Performance Power Profile, CPU/GPU/RAM/FPS/Temps)
//   2. Customization (Themes, Icons, Effects, Animations, Windhawk & Ptah Mods)
//   3. Work         (Productivity, System Stability, Resource & Storage Monitoring, Care & Backup)
//
// Policy: Each face may SUGGEST Theme / Mod Pack / Power Profile, but NEVER changes power,
// fan curves, or mods automatically without explicit user approval.

namespace ankh_faces {

enum class FaceId { Gamer = 0, Customization = 1, Work = 2 };

struct FaceSuggestion {
    std::wstring themeId;
    std::wstring modPackId;
    std::wstring powerProfileId;
    bool requiresUserApproval = true; // Always true: never auto-mutate power/fans/mods
    bool approved = false;
};

struct FaceConfig {
    FaceId id = FaceId::Work;
    std::wstring nameAr;
    std::wstring nameEn;
    std::wstring summaryAr;
    std::wstring summaryEn;
    // Ordered Dashboard block IDs (matching dash_model.h DashBlockId)
    std::vector<int> dashboardBlocks;
    FaceSuggestion suggestion;
    bool customizedByUser = false;
};

inline FaceConfig DefaultFaceConfig(FaceId id) {
    switch (id) {
        case FaceId::Gamer:
            return {
                FaceId::Gamer,
                L"وش الجيمر",
                L"Gamer",
                L"يركّز على المعالج وكارت الشاشة والرام والحرارة ومودات الألعاب.",
                L"Focuses on CPU/GPU/RAM/FPS, thermals, and gaming-related mods.",
                {0 /*Telemetry*/, 5 /*Circle*/, 1 /*PtahMods*/, 8 /*SlowDetect*/, 7 /*Anubis*/},
                {L"Cyber Egypt", L"Performance", L"Gaming", true, false},
                false
            };
        case FaceId::Customization:
            return {
                FaceId::Customization,
                L"وش التخصيص",
                L"Customization",
                L"يُبرز الثيمات والأيقونات والمؤثرات ومودات بتاح وWindhawk.",
                L"Highlights themes, icons, visual effects, Windhawk & Ptah Mods.",
                {1 /*PtahMods*/, 5 /*Circle*/, 3 /*Studio*/, 4 /*Quick*/, 7 /*Anubis*/},
                {L"Pharaoh Gold", L"Egyptian", L"Balanced", true, false},
                false
            };
        case FaceId::Work:
        default:
            return {
                FaceId::Work,
                L"وش الشغل",
                L"Work",
                L"يركّز على الاستقرار والموارد والتخزين والصيانة والنسخ الاحتياطي.",
                L"Focuses on productivity, system stability, storage, care & backup.",
                {5 /*Circle*/, 9 /*WorkProfile*/, 0 /*Telemetry*/, 2 /*Devices*/, 7 /*Anubis*/},
                {L"Nile Glass", L"Calm", L"Balanced", true, false},
                false
            };
    }
}

class FacesManager {
public:
    FacesManager() {
        configs_[static_cast<int>(FaceId::Gamer)] = DefaultFaceConfig(FaceId::Gamer);
        configs_[static_cast<int>(FaceId::Customization)] = DefaultFaceConfig(FaceId::Customization);
        configs_[static_cast<int>(FaceId::Work)] = DefaultFaceConfig(FaceId::Work);
    }

    FaceId ActiveFace() const { return active_; }

    // Switching faces updates the active profile & prepares a pending suggestion
    // WITHOUT automatically mutating power/fan/mods.
    const FaceConfig& SelectFace(FaceId id) {
        active_ = id;
        auto& cfg = configs_[static_cast<int>(id)];
        cfg.suggestion.approved = false; // Require fresh user confirmation for system-level changes
        return cfg;
    }

    const FaceConfig& GetConfig(FaceId id) const {
        return configs_.at(static_cast<int>(id));
    }

    // Save manual dashboard customization per face
    void SaveManualBlocks(FaceId id, const std::vector<int>& blocks) {
        auto& cfg = configs_[static_cast<int>(id)];
        cfg.dashboardBlocks = blocks;
        cfg.customizedByUser = true;
    }

    // Explicit user approval required before caller applies power/fan/mod changes
    bool ApproveSuggestion(FaceId id) {
        auto& cfg = configs_[static_cast<int>(id)];
        cfg.suggestion.approved = true;
        return true;
    }

    void RestoreDefaults(FaceId id) {
        configs_[static_cast<int>(id)] = DefaultFaceConfig(id);
    }

private:
    FaceId active_ = FaceId::Work;
    std::unordered_map<int, FaceConfig> configs_;
};

} // namespace ankh_faces
