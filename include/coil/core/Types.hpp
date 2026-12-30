// made by Tangsang rai
#pragma once

#include <cstdint>

namespace coil {

using SnakeId = std::uint32_t;
using Tick = std::uint32_t;

inline constexpr SnakeId kInvalidSnakeId = 0xFFFFFFFFu;
inline constexpr float kFixedDt = 1.0f / 60.0f;
inline constexpr float kWorldInitialRadius = 3200.0f;
inline constexpr float kSpatialCellSize = 128.0f;
inline constexpr float kTrailStep = 5.0f;
inline constexpr float kSegmentSpacing = 10.0f;

enum class MapId : std::uint8_t {
    SunlitMeadow = 0,
    CoralReef = 1,
    CandyCloudland = 2,
    MagmaForge = 3,
    AutumnCourtyard = 4,
    Count
};

enum class BotPersonality : std::uint8_t {
    Shy,
    Hunter,
    Scavenger
};

enum class EliminationReason : std::uint8_t {
    None = 0,
    BodyCollision,
    HeadOnCollision
};

struct SnakeConfig {
    float baseSpeed{212.0f};
    float boostSpeed{365.0f};
    float normalTurnRate{13.0f}; // rad/s for snappy low-latency steering
    float boostTurnRate{10.5f};
    float boostMassBurnPerSec{24.0f};
    float minBoostMass{34.0f};
    float minMass{32.0f};
    float nearMissBonusMass{6.0f};
    float nearMissCooldown{1.6f};
    float slingshotDuration{0.7f};
    float slingshotMultiplier{1.18f};
};

} // namespace coil
