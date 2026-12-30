// made by Tangsang rai
#pragma once

#include "coil/core/Math.hpp"
#include "coil/core/Types.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace coil {

struct Snake {
    SnakeId id{kInvalidSnakeId};
    std::string name;
    bool isBot{false};
    std::uint8_t skinIndex{0};
    BotPersonality personality{BotPersonality::Scavenger};

    Vec2 head{};
    float angle{0.0f};
    float targetAngle{0.0f};
    float mass{135.0f};
    float peakMass{135.0f};
    float radius{16.0f};

    std::uint16_t kills{0};
    std::uint16_t nearMisses{0};
    std::uint16_t placement{1};
    bool alive{true};
    bool boosting{false};

    float boostTrailAccum{0.0f};
    float nearMissCooldown{0.0f};
    float slingshotTimer{0.0f};
    float wallBounceCooldown{0.0f};
    float trailAccum{0.0f};
    float aiDecisionTimer{0.0f};
    float aiTargetAngle{0.0f};
    bool aiWantsBoost{false};

    // O(1) push_front / pop_back path history + contiguous sampled body segments
    std::deque<Vec2> trail;
    std::vector<Vec2> segments;

    static float computeRadius(float m) noexcept {
        return clampValue(11.0f + std::pow(m, 0.34f) * 1.15f, 11.5f, 31.0f);
    }

    static std::size_t computeSegmentCount(float m) noexcept {
        const auto count = static_cast<std::size_t>(11.0f + std::sqrt(std::max(0.0f, m)) * 2.15f);
        return std::clamp<std::size_t>(count, 11, 140);
    }

    // Rebuilds the body by walking the trail polyline from the exact head position and placing
    // each segment at a fixed *arc-length* interval, interpolating between trail samples.
    // (Sampling trail by index made every segment jump a whole kTrailStep each time a new
    // trail point was pushed, which read as a vibrating body.)
    void rebuildSegments() {
        const std::size_t count = computeSegmentCount(mass);
        segments.clear();
        if (trail.empty()) return;
        segments.reserve(count);

        Vec2 prev = head;
        float walked = 0.0f;
        float nextDist = kSegmentSpacing;
        std::size_t made = 0;

        for (std::size_t i = 0; i < trail.size() && made < count; ++i) {
            const Vec2 cur = trail[i];
            const Vec2 d = cur - prev;
            const float len = d.length();
            if (len <= 1e-5f) continue; // duplicated sample
            while (made < count && nextDist <= walked + len) {
                const float t = (nextDist - walked) / len;
                segments.push_back({prev.x + d.x * t, prev.y + d.y * t});
                ++made;
                nextDist += kSegmentSpacing;
            }
            walked += len;
            prev = cur;
        }

        // Trail shorter than the body needs: park the remaining segments on the tail tip.
        while (made < count && !segments.empty()) {
            segments.push_back(segments.back());
            ++made;
        }
    }
};

struct Orb {
    Vec2 pos{};
    Vec2 vel{};
    float mass{6.0f};
    float radius{6.0f};
    std::uint8_t colorIndex{0};
    bool isDeathOrb{false};
};

struct CoreDrop {
    Vec2 pos{};
    float radius{22.0f};
    float mass{140.0f};
};

} // namespace coil
