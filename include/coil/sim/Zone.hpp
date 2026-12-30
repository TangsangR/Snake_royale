// made by Tangsang rai
#pragma once

#include "coil/core/Math.hpp"
#include "coil/core/Types.hpp"
#include <array>
#include <cstddef>
#include <random>

namespace coil {

struct ZonePhaseDef {
    float holdSeconds;
    float shrinkSeconds;
    float targetRatio;
};

class ArenaZone {
public:
    // { holdSeconds, shrinkSeconds, targetRadiusRatio } — tuned for a ~4 min 20 s match on a
    // 3200-radius arena, so the round does not collapse before players can fight for position.
    // (The timers were stretched along with the arena: same 5 phases, same ratios, ~15% more
    // time per phase so the wider map does not just play like the old one sped up.)
    static constexpr std::array<ZonePhaseDef, 5> kPhases{{
        {22.0f, 38.0f, 0.74f},
        {19.0f, 35.0f, 0.52f},
        {16.0f, 32.0f, 0.34f},
        {13.0f, 30.0f, 0.19f},
        {11.0f, 28.0f, 0.09f},
    }};

    Vec2 center{0.0f, 0.0f};
    float radius{kWorldInitialRadius};

    Vec2 startCenter{0.0f, 0.0f};
    float startRadius{kWorldInitialRadius};

    Vec2 targetCenter{0.0f, 0.0f};
    float targetRadius{kWorldInitialRadius * 0.74f};

    std::size_t phase{0};
    bool isShrinking{false};
    float timer{22.0f};
    float phaseDuration{22.0f};

    void reset(std::mt19937& rng) {
        center = {0.0f, 0.0f};
        radius = kWorldInitialRadius;
        phase = 0;
        pickNextTarget(rng);
    }

    void pickNextTarget(std::mt19937& rng) {
        const auto& def = kPhases[std::min(phase, kPhases.size() - 1)];
        startCenter = center;
        startRadius = radius;
        targetRadius = kWorldInitialRadius * def.targetRatio;

        const float maxShift = std::max(0.0f, radius - targetRadius - 40.0f);
        std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * std::numbers::pi_v<float>);
        std::uniform_real_distribution<float> magDist(0.0f, maxShift * 0.5f);
        const float ang = angleDist(rng);
        const float dist = magDist(rng);

        targetCenter = {center.x + std::cos(ang) * dist, center.y + std::sin(ang) * dist};
        isShrinking = false;
        timer = def.holdSeconds;
        phaseDuration = def.holdSeconds;
    }

    // Returns true on the exact tick a shrink phase begins (for audio/banner cue).
    bool step(float dt, std::mt19937& rng) {
        timer -= dt;
        if (isShrinking) {
            const float t = 1.0f - std::max(0.0f, timer) / std::max(0.001f, phaseDuration);
            center.x = lerp(startCenter.x, targetCenter.x, t);
            center.y = lerp(startCenter.y, targetCenter.y, t);
            radius = lerp(startRadius, targetRadius, t);

            if (timer <= 0.0f) {
                ++phase;
                if (phase < kPhases.size()) {
                    pickNextTarget(rng);
                } else {
                    isShrinking = true;
                    timer = 99.0f;
                    phaseDuration = 99.0f;
                    targetRadius = 90.0f;
                }
            }
            return false;
        }

        if (timer <= 0.0f) {
            const auto& def = kPhases[std::min(phase, kPhases.size() - 1)];
            isShrinking = true;
            phaseDuration = def.shrinkSeconds;
            timer = def.shrinkSeconds;
            return true;
        }
        return false;
    }
};

} // namespace coil
