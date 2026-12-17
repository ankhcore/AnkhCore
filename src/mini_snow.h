#pragma once
// Lightweight mouse-reactive roof snow accumulation + falling chunks + card-shatter physics.
// Designed for Anubis floating bar, Anubis popup, and Desktop Sidebar (fixed 48-particle pool, zero heap allocs).

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ankh_snow {

struct MiniSnowFlake {
    float x = 0.f;
    float y = 0.f;
    float vx = 0.f;
    float vy = 0.f;
    float r = 1.6f;
    float alpha = 0.85f;
    bool isChunk = false;
    bool active = false;
};

struct MiniSnowObstacle {
    float left = 0.f;
    float top = 0.f;
    float right = 0.f;
    float bottom = 0.f;
};

struct MiniSnowSim {
    static constexpr int kMaxParticles = 48;

    MiniSnowFlake pool[kMaxParticles]{};
    float roofFill = 0.0f;       // 0.0 .. 1.0 progressive accumulation across the roof
    float chunkCooldown = 0.0f;  // seconds until next roof chunk breaks off when full
    float knockCooldown = 0.0f;  // rate-limits mouse knock bursts
    float prevMx = 0.f;
    float prevMy = 0.f;
    bool hasPrevMouse = false;
    uint32_t rng = 0x9E3779B9u;

    float NextRand() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return static_cast<float>(rng & 0xFFFFu) / 65535.f;
    }

    void Reset() {
        for (auto& p : pool) p.active = false;
        roofFill = 0.f;
        chunkCooldown = 0.f;
        knockCooldown = 0.f;
        hasPrevMouse = false;
    }

    bool HasActiveParticles() const {
        for (const auto& p : pool) {
            if (p.active) return true;
        }
        return false;
    }

    void Spawn(float x, float y, float vx, float vy, float r, float alpha, bool isChunk) {
        int slot = -1;
        for (int i = 0; i < kMaxParticles; ++i) {
            if (!pool[i].active) { slot = i; break; }
        }
        if (slot < 0) {
            // Recycle a non-chunk flake first if pool is full so chunks aren't starved
            for (int i = 0; i < kMaxParticles; ++i) {
                if (!pool[i].isChunk) { slot = i; break; }
            }
            if (slot < 0) slot = static_cast<int>(rng % kMaxParticles);
        }
        pool[slot] = MiniSnowFlake{x, y, vx, vy, r, alpha, isChunk, true};
    }

    void ShatterChunk(float x, float y, float hitVx) {
        const int count = 4 + (static_cast<int>(rng % 2)); // 4..5 fragments
        for (int i = 0; i < count; ++i) {
            const float spread = (NextRand() - 0.5f) * 150.f + hitVx * 0.25f;
            const float vy = -(10.f + NextRand() * 24.f);
            const float r = 1.3f + NextRand() * 1.1f;
            Spawn(x + (NextRand() - 0.5f) * 6.f, y - 1.5f, spread, vy, r, 0.82f + NextRand() * 0.15f, false);
        }
    }

    void KnockAt(float mx, float my, float roofLeft, float roofTop, float roofRight,
                 const MiniSnowObstacle* cards, size_t cardCount) {
        if (!hasPrevMouse) {
            prevMx = mx;
            prevMy = my;
            hasPrevMouse = true;
            return;
        }
        const float dx = mx - prevMx;
        const float dy = my - prevMy;
        prevMx = mx;
        prevMy = my;
        if (dx * dx + dy * dy < 9.0f || knockCooldown > 0.f) return;

        const float pushVx = std::clamp(dx * 5.0f, -150.f, 150.f);
        // 1. Check roof edge
        if (mx >= roofLeft - 10.f && mx <= roofRight + 10.f && std::fabs(my - roofTop) <= 14.f && roofFill > 0.08f) {
            knockCooldown = 0.07f;
            roofFill = std::max(0.f, roofFill - 0.10f);
            const bool dropChunk = roofFill > 0.45f;
            if (dropChunk) {
                Spawn(mx, roofTop + 2.f, pushVx * 0.6f, 32.f + NextRand() * 28.f, 4.0f + NextRand() * 1.4f, 0.94f, true);
            }
            const int flakes = 3;
            for (int i = 0; i < flakes; ++i) {
                Spawn(mx + (NextRand() - 0.5f) * 14.f, roofTop + 2.f,
                      pushVx + (NextRand() - 0.5f) * 50.f, 18.f + NextRand() * 45.f,
                      1.5f + NextRand() * 1.2f, 0.80f + NextRand() * 0.15f, false);
            }
            return;
        }

        // 2. Check card top edges
        if (cards && cardCount > 0) {
            for (size_t i = 0; i < cardCount; ++i) {
                const auto& c = cards[i];
                if (mx >= c.left - 8.f && mx <= c.right + 8.f && std::fabs(my - c.top) <= 14.f) {
                    knockCooldown = 0.08f;
                    for (int k = 0; k < 3; ++k) {
                        Spawn(mx + (NextRand() - 0.5f) * 12.f, c.top + 1.5f,
                              pushVx + (NextRand() - 0.5f) * 45.f, 16.f + NextRand() * 42.f,
                              1.4f + NextRand() * 1.2f, 0.78f + NextRand() * 0.18f, false);
                    }
                    break;
                }
            }
        }
    }

    void Step(float dt, float left, float top, float right, float bottom,
              const MiniSnowObstacle* cards, size_t cardCount, bool canAccumulate = true) {
        dt = std::clamp(dt, 0.001f, 0.08f);
        if (knockCooldown > 0.f) knockCooldown = std::max(0.f, knockCooldown - dt);
        if (chunkCooldown > 0.f) chunkCooldown = std::max(0.f, chunkCooldown - dt);

        const float W = std::max(24.f, right - left);
        if (canAccumulate) {
            // Fill roof progressively over ~12s
            roofFill = std::min(1.0f, roofFill + dt / 12.0f);
            if (roofFill >= 0.98f && chunkCooldown <= 0.f) {
                const float cx = left + 10.f + NextRand() * std::max(8.f, W - 20.f);
                const float cr = 4.2f + NextRand() * 1.6f;
                Spawn(cx, top + 2.f, (NextRand() - 0.5f) * 28.f, 46.f + NextRand() * 34.f, cr, 0.96f, true);
                roofFill = std::max(0.78f, roofFill - 0.09f);
                chunkCooldown = 0.85f + NextRand() * 0.65f;
            }
        }

        for (int i = 0; i < kMaxParticles; ++i) {
            auto& p = pool[i];
            if (!p.active) continue;

            const float prevY = p.y;
            if (p.isChunk) {
                p.vy = std::min(220.f, p.vy + 185.f * dt);
                p.vx *= (1.0f - std::min(0.4f, 0.5f * dt));
            } else {
                p.vy = std::min(95.f, p.vy + 52.f * dt);
                p.vx = p.vx * (1.0f - std::min(0.6f, 1.8f * dt)) + std::sin((p.y + static_cast<float>(i) * 19.f) * 0.06f) * 14.f * dt;
                p.alpha = std::max(0.15f, p.alpha - 0.14f * dt);
            }

            p.x += p.vx * dt;
            p.y += p.vy * dt;

            // Chunk hits a card top edge -> shatter into smaller flakes!
            if (p.isChunk && cards && cardCount > 0 && p.vy > 0.f) {
                bool hit = false;
                for (size_t c = 0; c < cardCount; ++c) {
                    const auto& ob = cards[c];
                    if (ob.top > top + 8.f && p.x >= ob.left && p.x <= ob.right &&
                        prevY + p.r <= ob.top + 8.f && p.y + p.r >= ob.top) {
                        const float hx = p.x;
                        const float hvx = p.vx;
                        p.active = false;
                        ShatterChunk(hx, ob.top, hvx);
                        hit = true;
                        break;
                    }
                }
                if (hit) continue;
            }

            if (p.y - p.r > bottom + 8.f || p.x < left - 16.f || p.x > right + 16.f || p.alpha <= 0.16f) {
                p.active = false;
            }
        }
    }
};

} // namespace ankh_snow
