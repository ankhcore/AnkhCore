#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

// S1-S10: Lightweight Direct2D Snow Ecosystem
// S1: Dynamic Snow Accumulation | S2: Snow Transfer System | S3: Persistent Snow Reservoir
// S4: Snow Regeneration | S5: Card Snow Interaction | S6: Scan Circle Frost
// S7: Lightweight Wind & Gravity | S8: Snow Accumulation Memory
// S9: Adaptive Snow Performance | S10: Snow Visual Evolution

namespace ankh_snow {

enum class SnowStage {
    Clean = 0,
    Frost = 1,
    Crystals = 2,
    Accumulated = 3,
    Falling = 4,
    Regenerating = 5
};

struct SnowElemState {
    uint64_t sinceMs = 0;
    uint64_t knockMs = 0;
    uint64_t lastSeenMs = 0;
    float density = 1.0f;
    SnowStage stage = SnowStage::Clean;
};

struct TransferParticle {
    float x = 0.f, y = 0.f;
    float vx = 0.f, vy = 0.f;
    float r = 2.f;
    float alpha = 0.8f;
    float ageSec = 0.f;
    int lastBounceCard = -1;
    uint8_t look = 0; // 1 = light crystal/flake (sticks on cards), 0/2 = snowball/clump (bounces down to reservoir)
    bool active = false;
};

struct SnowRect {
    int id = -1;
    float left = 0.f, top = 0.f, right = 0.f, bottom = 0.f;
};

// A2: Accumulated snow along the top edge of a Dashboard card (same look as button snow)
struct CardSnowPile {
    int cardId = -1;
    int spots = 0;
    uint64_t knockMs = 0;
    uint64_t nextMs = 0;   // when the next spot settles by itself
};

// S9: Adaptive performance budget
struct AdaptiveSnowBudget {
    size_t maxParticles = 96;
    bool skipNewSpawns = false;
    float densityScale = 1.0f;

    void Update(float lastFrameMs, bool batterySaver, bool reducedMotion) {
        if (reducedMotion) {
            maxParticles = 24;
            densityScale = 0.45f;
            skipNewSpawns = false;
            return;
        }
        if (batterySaver || lastFrameMs > 16.0f) {
            maxParticles = 32;
            densityScale = 0.60f;
            skipNewSpawns = (lastFrameMs > 22.0f);
        } else if (lastFrameMs > 11.5f) {
            maxParticles = 56;
            densityScale = 0.80f;
            skipNewSpawns = false;
        } else {
            maxParticles = 96;
            densityScale = 1.0f;
            skipNewSpawns = false;
        }
    }
};

// S3: Persistent low-res bottom reservoir (128 bins, bounded height)
class SnowReservoir {
public:
    static constexpr size_t kBins = 128;
    static constexpr float kMaxHeight = 24.0f;

    void Clear() { bins_.fill(0.f); }

    void Deposit(float normX, float amount) {
        if (amount <= 0.f) return;
        const float clamped = std::clamp(normX, 0.f, 0.9999f);
        const size_t idx = static_cast<size_t>(clamped * static_cast<float>(kBins));
        auto addBin = [&](size_t i, float v) {
            if (i < kBins) bins_[i] = std::min(kMaxHeight, bins_[i] + v);
        };
        addBin(idx, amount);
        if (idx > 0) addBin(idx - 1, amount * 0.45f);
        if (idx + 1 < kBins) addBin(idx + 1, amount * 0.45f);
    }

    void Decay(float dtSec) {
        if (dtSec <= 0.f) return;
        const float melt = dtSec * 0.035f;
        for (float& h : bins_) {
            if (h > 0.f) h = std::max(0.f, h - melt);
        }
    }

    float HeightAtNorm(float normX) const {
        const float clamped = std::clamp(normX, 0.f, 0.9999f);
        const size_t idx = static_cast<size_t>(clamped * static_cast<float>(kBins));
        return bins_[idx];
    }

    float MaxCurrentHeight() const {
        float m = 0.f;
        for (float h : bins_) m = std::max(m, h);
        return m;
    }

    const std::array<float, kBins>& Bins() const { return bins_; }

private:
    std::array<float, kBins> bins_{};
};

// S2 + S7: Lightweight gravity/wind transfer simulation with fixed particle cap
class SnowSimulation {
public:
    static constexpr size_t kMaxParticles = 96;
    static constexpr float kMaxParticleLifeSec = 4.5f;

    void Clear() {
        for (auto& p : particles_) p.active = false;
        reservoir_.Clear();
        cardPiles_.clear();
        activeCount_ = 0;
    }

    int CardSpots(int cardId) const {
        auto it = cardPiles_.find(cardId);
        return it == cardPiles_.end() ? 0 : it->second.spots;
    }

    const std::unordered_map<int, CardSnowPile>& CardPiles() const { return cardPiles_; }

    // Owner: snow gathers on a card as on a button, bare to covered in 150 s. True while it is still gathering.
    bool SettleCard(int cardId, int maxSpots, uint64_t nowMs) {
        if (cardId < 0 || maxSpots <= 0) return false;
        auto& pile = cardPiles_[cardId];
        pile.cardId = cardId;
        const uint64_t step = 150000ull / static_cast<uint64_t>(maxSpots);
        if (!pile.nextMs) pile.nextMs = nowMs + step;
        while (pile.spots < maxSpots && nowMs >= pile.nextMs) { ++pile.spots; pile.nextMs += step; }
        if (pile.spots >= maxSpots) pile.nextMs = nowMs + step;   // full: no spots saved up for after a knock
        return pile.spots < maxSpots;
    }

    // A2: Knock snow off a card's top edge so light flakes stick to the card below while snowballs bounce down
    bool KnockCardSnow(const SnowRect& card, uint64_t nowMs, uint32_t seed, const AdaptiveSnowBudget& budget = {}) {
        auto it = cardPiles_.find(card.id);
        if (it == cardPiles_.end() || it->second.spots <= 0) return false;
        const int n = std::min(12, it->second.spots);
        it->second.spots = 0;
        it->second.knockMs = nowMs;
        it->second.nextMs = 0;
        const float w = card.right - card.left;
        if (w >= 40.f && !budget.skipNewSpawns) {
            auto rnd = [&seed]() -> float {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                return static_cast<float>(seed & 0xFFFFu) / 65535.f;
            };
            int spawned = 0;
            for (auto& p : particles_) {
                if (p.active || activeCount_ >= budget.maxParticles) continue;
                p.x = card.left + 14.f + rnd() * std::max(10.f, w - 28.f);
                p.y = card.top + 8.f; // starts just below this card's top edge so it falls to the next card or reservoir
                p.vx = (rnd() - 0.5f) * 30.f;
                p.vy = 26.f + rnd() * 34.f;
                p.r = 2.1f + rnd() * 1.5f;
                p.alpha = 0.80f;
                p.ageSec = 0.f;
                p.lastBounceCard = card.id;
                p.look = static_cast<uint8_t>((card.id + spawned) % 3);
                p.active = true;
                ++activeCount_;
                if (++spawned >= n) break;
            }
        }
        return true;
    }

    void SpawnKnockOff(float cx, float cy, float r, float hw, uint32_t seed, const AdaptiveSnowBudget& budget = {}) {
        if (budget.skipNewSpawns || activeCount_ >= budget.maxParticles) return;
        auto rnd = [&seed]() -> float {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            return static_cast<float>(seed & 0xFFFFu) / 65535.f;
        };
        const int count = std::min(10, std::max(4, static_cast<int>(r * 0.35f)));
        int spawned = 0;
        for (auto& p : particles_) {
            if (p.active) continue;
            if (activeCount_ >= budget.maxParticles) break;
            const float u = rnd() - 0.5f;
            p.x = cx + u * 2.f * (hw + r * 0.55f);
            p.y = cy - r * 0.65f + rnd() * r * 0.4f;
            p.vx = (rnd() - 0.5f) * 34.f;
            p.vy = 22.f + rnd() * 38.f;
            p.r = std::max(1.6f, r * (0.08f + 0.07f * rnd()));
            p.alpha = 0.80f;
            p.ageSec = 0.f;
            p.lastBounceCard = -1;
            p.look = static_cast<uint8_t>((seed + spawned) % 3u);
            p.active = true;
            ++activeCount_;
            if (++spawned >= count) break;
        }
    }

    // S5 + A2: Spawn limited falling flakes from card top edge
    void SpawnFromCardEdge(const SnowRect& card, uint32_t seed, const AdaptiveSnowBudget& budget = {}) {
        if (budget.skipNewSpawns || activeCount_ >= budget.maxParticles) return;
        const float w = card.right - card.left;
        if (w < 40.f) return;
        SpawnKnockOff((card.left + card.right) * 0.5f, card.top + 10.f, 14.f, w * 0.35f, seed, budget);
    }

    bool Step(float dtSec, float width, float height, const std::vector<SnowRect>& obstacles, int maxCardSpots = 18, uint64_t nowMs = 0) {
        if (width <= 20.f || height <= 20.f) return false;
        const float dt = std::clamp(dtSec, 0.001f, 0.033f);
        reservoir_.Decay(dt);

        if (activeCount_ == 0) return false;
        size_t alive = 0;
        const float wind = 8.0f * std::sin(phase_);
        phase_ += dt * 1.4f;

        for (auto& p : particles_) {
            if (!p.active) continue;
            p.ageSec += dt;
            if (p.ageSec >= kMaxParticleLifeSec) {
                p.active = false;
                continue;
            }
            p.vy = std::min(220.f, p.vy + 165.f * dt);
            p.vx += (wind - p.vx * 0.8f) * dt;
            const float nextX = p.x + p.vx * dt;
            const float nextY = p.y + p.vy * dt;

            bool landedOnCard = false;
            for (const auto& ob : obstacles) {
                if (ob.id >= 0 && ob.id != p.lastBounceCard &&
                    nextX >= ob.left + 8.f && nextX <= ob.right - 8.f &&
                    p.y <= ob.top + 2.f && nextY >= ob.top && nextY <= ob.top + 12.f) {
                    auto& pile = cardPiles_[ob.id];
                    pile.cardId = ob.id;
                    const bool recentlyKnocked = (pile.knockMs != 0 && nowMs > pile.knockMs && (nowMs - pile.knockMs) < 500);
                    // Light crystal/flake (look == 1) sticks onto the next card; snowballs (look != 1) bounce off and keep falling!
                    if (p.look == 1 && !recentlyKnocked && pile.spots < maxCardSpots) {
                        ++pile.spots;
                        p.active = false;
                        landedOnCard = true;
                        break;
                    }
                    const float mid = (ob.left + ob.right) * 0.5f;
                    p.vx += (nextX < mid ? -55.f : 55.f);
                    p.vy = -22.f; // visible bounce off the card edge
                    p.lastBounceCard = ob.id;
                    break;
                }
            }
            if (landedOnCard) continue;

            p.x += p.vx * dt;
            p.y += p.vy * dt;

            if (p.x < 0.f || p.x > width) {
                p.active = false;
                continue;
            }
            const float floorY = height - reservoir_.HeightAtNorm(p.x / width);
            if (p.y >= floorY) {
                reservoir_.Deposit(p.x / width, std::max(0.85f, p.r * 0.78f));
                p.active = false;
                continue;
            }
            ++alive;
        }
        activeCount_ = alive;
        return activeCount_ > 0;
    }

    bool HasActiveParticles() const { return activeCount_ > 0; }
    size_t ActiveCount() const { return activeCount_; }
    const std::array<TransferParticle, kMaxParticles>& Particles() const { return particles_; }
    const SnowReservoir& Reservoir() const { return reservoir_; }

private:
    std::array<TransferParticle, kMaxParticles> particles_{};
    SnowReservoir reservoir_;
    std::unordered_map<int, CardSnowPile> cardPiles_;
    size_t activeCount_ = 0;
    float phase_ = 0.f;
};

// S4 + S8 + S10: Accumulation memory, regeneration cycle, and visual stage tracking
class SnowStateManager {
public:
    SnowElemState& Touch(uint64_t key, uint64_t nowMs) {
        auto& st = states_[key];
        if (st.sinceMs == 0) st.sinceMs = nowMs;
        st.lastSeenMs = nowMs;
        return st;
    }

    // S4: Advance stage based on elapsed accumulation / knock-off
    static SnowStage EvaluateStage(const SnowElemState& st, float freezeFactor, bool isFalling) {
        if (isFalling) return SnowStage::Falling;
        if (st.knockMs > 0) return SnowStage::Regenerating;
        if (freezeFactor <= 0.02f) return SnowStage::Clean;
        if (freezeFactor < 0.35f) return SnowStage::Frost;
        if (freezeFactor < 0.75f) return SnowStage::Crystals;
        return SnowStage::Accumulated;
    }

    // S8: Prune stale element entries that are no longer in the layout
    size_t PruneStale(uint64_t nowMs, uint64_t staleAfterMs = 60000) {
        size_t removed = 0;
        for (auto it = states_.begin(); it != states_.end();) {
            if (nowMs > it->second.lastSeenMs && (nowMs - it->second.lastSeenMs) > staleAfterMs) {
                it = states_.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
        return removed;
    }

    void Clear() { states_.clear(); }
    size_t Count() const { return states_.size(); }

private:
    std::unordered_map<uint64_t, SnowElemState> states_;
};

// S6: Scan circle frost softening while scanning
inline float ScanCircleFrostFactor(float baseFreeze, bool scanning) {
    if (baseFreeze <= 0.f) return 0.f;
    return scanning ? baseFreeze * 0.28f : baseFreeze;
}

} // namespace ankh_snow
