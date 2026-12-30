// made by Tangsang rai
#pragma once

#include "coil/core/Math.hpp"
#include "coil/core/Types.hpp"
#include "coil/sim/Snake.hpp"
#include "coil/sim/SpatialGrid.hpp"
#include "coil/sim/Zone.hpp"
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace coil {

struct MatchStats {
    Tick tick{0};
    float matchSeconds{0.0f};
    std::size_t aliveCount{0};
    std::size_t orbCount{0};
    std::size_t coreDropCount{0};
    MapId mapId{MapId::SunlitMeadow};
};

class World {
public:
    explicit World(std::uint32_t seed = 42u);

    void startMatch(std::size_t botCount, MapId mapId);
    SnakeId spawnHumanPlayer(const std::string& name, std::uint8_t skinIndex, Vec2 pos, float angle);
    void setPlayerInput(SnakeId id, float desiredAngle, bool boosting);

    void step(float dt = kFixedDt);

    const ArenaZone& zone() const noexcept { return zone_; }
    const std::vector<Snake>& snakes() const noexcept { return snakes_; }
    const std::vector<Orb>& orbs() const noexcept { return orbs_; }
    const std::vector<CoreDrop>& coreDrops() const noexcept { return coreDrops_; }
    MapId mapId() const noexcept { return mapId_; }
    Tick tickCount() const noexcept { return tick_; }
    std::size_t aliveCount() const noexcept;
    MatchStats stats() const noexcept;

    Snake* findSnake(SnakeId id) noexcept;
    const Snake* findSnake(SnakeId id) const noexcept;

    // Client-side net-mirror hooks: when a networked client renders an authoritative
    // server snapshot it writes the decoded state straight into these containers.
    // Never used by the server — the simulation owns its own state there.
    std::vector<Snake>& mirrorSnakes() noexcept { return snakes_; }
    std::vector<Orb>& mirrorOrbs() noexcept { return orbs_; }
    std::vector<CoreDrop>& mirrorCoreDrops() noexcept { return coreDrops_; }
    ArenaZone& mirrorZone() noexcept { return zone_; }

private:
    void initSnakeTrail(Snake& s) const;
    void spawnAmbientOrbs(std::size_t count);
    void spawnCoreDrop();
    void updateBotAI(Snake& bot, float dt);
    void deflectFromSolidWall(Snake& s);
    void eliminateSnake(Snake& victim, Snake* killer, EliminationReason reason);

    SnakeConfig config_{};
    ArenaZone zone_{};
    SpatialGrid grid_{kSpatialCellSize};
    std::vector<SpatialGrid::Entry> queryBuffer_{};

    std::vector<Snake> snakes_{};
    std::vector<Orb> orbs_{};
    std::vector<CoreDrop> coreDrops_{};

    std::mt19937 rng_;
    MapId mapId_{MapId::SunlitMeadow};
    Tick tick_{0};
    float matchTime_{0.0f};
    float coreDropTimer_{11.0f};
    SnakeId nextId_{0};
};

} // namespace coil
