// made by Tangsang rai
#include "coil/sim/World.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace coil {

namespace {
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;
constexpr std::array<const char*, 16> kBotNames{{
    "Mochi", "Noodle", "Pickles", "Wiggles",
    "Boba", "Ziggy", "Slinky", "Taco",
    "Fizz", "Chomp", "Nugget", "Gummy",
    "Sprinkle", "Bubbles", "Peaches", "Pip"
}};
} // namespace

World::World(std::uint32_t seed) : rng_(seed) {
    queryBuffer_.reserve(128);
    orbs_.reserve(900);
    coreDrops_.reserve(4);
}

void World::startMatch(std::size_t botCount, MapId mapId) {
    mapId_ = mapId;
    tick_ = 0;
    matchTime_ = 0.0f;
    coreDropTimer_ = 11.0f;
    nextId_ = 0;

    snakes_.clear();
    orbs_.clear();
    coreDrops_.clear();
    snakes_.reserve(botCount + 4);

    zone_.reset(rng_);

    std::uniform_real_distribution<float> distRatio(0.32f, 0.76f);
    std::uniform_real_distribution<float> jitter(-0.14f, 0.14f);
    std::uniform_real_distribution<float> massDist(100.0f, 175.0f);

    for (std::size_t i = 0; i < botCount; ++i) {
        const float angleOnRing = (static_cast<float>(i) / std::max<std::size_t>(1, botCount)) * kTwoPi + jitter(rng_);
        const float dist = zone_.radius * distRatio(rng_);

        Snake bot;
        bot.id = nextId_++;
        bot.name = kBotNames[i % kBotNames.size()];
        bot.isBot = true;
        bot.skinIndex = static_cast<std::uint8_t>(i % 7);
        bot.personality = static_cast<BotPersonality>(i % 3);
        bot.head = {std::cos(angleOnRing) * dist, std::sin(angleOnRing) * dist};
        bot.angle = angleOnRing + std::numbers::pi_v<float>;
        bot.targetAngle = bot.angle;
        bot.aiTargetAngle = bot.angle;
        bot.mass = massDist(rng_);
        bot.peakMass = bot.mass;
        bot.radius = Snake::computeRadius(bot.mass);

        initSnakeTrail(bot);
        snakes_.push_back(std::move(bot));
    }

    // Scaled with the arena: ~660 orbs over the 3200-radius floor (~0.02 orbs / 1000 units²).
    spawnAmbientOrbs(660);
}

SnakeId World::spawnHumanPlayer(const std::string& name, std::uint8_t skinIndex, Vec2 pos, float angle) {
    Snake player;
    player.id = nextId_++;
    player.name = name.empty() ? "Viper" : name;
    player.isBot = false;
    player.skinIndex = skinIndex;
    player.head = pos;
    player.angle = angle;
    player.targetAngle = angle;
    player.mass = 135.0f;
    player.peakMass = 135.0f;
    player.radius = Snake::computeRadius(player.mass);

    initSnakeTrail(player);
    const SnakeId id = player.id;
    snakes_.push_back(std::move(player));
    return id;
}

void World::setPlayerInput(SnakeId id, float desiredAngle, bool boosting) {
    if (Snake* s = findSnake(id); s && s->alive && !s->isBot) {
        s->targetAngle = desiredAngle;
        s->boosting = boosting && (s->mass > config_.minBoostMass);
    }
}

Snake* World::findSnake(SnakeId id) noexcept {
    for (auto& s : snakes_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

const Snake* World::findSnake(SnakeId id) const noexcept {
    for (const auto& s : snakes_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

void World::initSnakeTrail(Snake& s) const {
    const std::size_t segCount = Snake::computeSegmentCount(s.mass);
    const std::size_t stride = static_cast<std::size_t>(kSegmentSpacing / kTrailStep);
    const std::size_t needed = (segCount + 4) * stride;
    s.trail.clear();
    for (std::size_t i = 0; i < needed; ++i) {
        const float back = static_cast<float>(i) * kTrailStep;
        s.trail.push_back({s.head.x - std::cos(s.angle) * back, s.head.y - std::sin(s.angle) * back});
    }
    s.rebuildSegments();
}

void World::spawnAmbientOrbs(std::size_t count) {
    std::uniform_real_distribution<float> angDist(0.0f, kTwoPi);
    std::uniform_real_distribution<float> uDist(0.0f, 1.0f);
    std::uniform_real_distribution<float> massDist(4.0f, 11.0f);
    std::uniform_int_distribution<int> colDist(0, 6);

    for (std::size_t i = 0; i < count; ++i) {
        if (orbs_.size() >= 1100) return;
        const float ang = angDist(rng_);
        const float d = std::sqrt(uDist(rng_)) * std::max(20.0f, zone_.radius - 100.0f);
        const float m = massDist(rng_);
        orbs_.push_back(Orb{
            .pos = {zone_.center.x + std::cos(ang) * d, zone_.center.y + std::sin(ang) * d},
            .vel = {0.0f, 0.0f},
            .mass = m,
            .radius = clampValue(4.5f + std::sqrt(m) * 1.05f, 5.0f, 13.5f),
            .colorIndex = static_cast<std::uint8_t>(colDist(rng_)),
            .isDeathOrb = false
        });
    }
}

void World::spawnCoreDrop() {
    std::uniform_real_distribution<float> angDist(0.0f, kTwoPi);
    std::uniform_real_distribution<float> uDist(0.0f, 1.0f);
    const float ang = angDist(rng_);
    const float d = std::sqrt(uDist(rng_)) * std::max(30.0f, zone_.targetRadius * 0.68f);
    coreDrops_.push_back(CoreDrop{
        .pos = {zone_.targetCenter.x + std::cos(ang) * d, zone_.targetCenter.y + std::sin(ang) * d},
        .radius = 22.0f,
        .mass = 140.0f
    });
}

void World::deflectFromSolidWall(Snake& s) {
    const float maxInside = std::max(20.0f, zone_.radius - s.radius - 3.0f);

    // --- 1. Head: clamp cleanly inside the solid wall and slide the heading back in ---
    const Vec2 toHead = s.head - zone_.center;
    const float dist = toHead.length();

    if (dist >= maxInside) {
        const float inv = dist > 0.0001f ? (1.0f / dist) : 0.0f;
        const Vec2 normal{toHead.x * inv, toHead.y * inv};

        s.head.x = zone_.center.x + normal.x * maxInside;
        s.head.y = zone_.center.y + normal.y * maxInside;

        const float vx = std::cos(s.angle);
        const float vy = std::sin(s.angle);
        const float dot = vx * normal.x + vy * normal.y;

        if (dot > 0.0f) {
            const float rx = vx - 1.45f * dot * normal.x;
            const float ry = vy - 1.45f * dot * normal.y;
            s.angle = std::atan2(ry, rx);
            if (s.isBot) s.aiTargetAngle = s.angle;
            s.wallBounceCooldown = 0.22f;
        }
    }

    // --- 2. Body: the shrinking wall has to drag the whole snake inside, not just the head.
    // Without this the head clamps at the wall while the tail stays stuck outside the arena.
    const float maxInsideSq = maxInside * maxInside;
    for (Vec2& p : s.trail) {
        const float dx = p.x - zone_.center.x;
        const float dy = p.y - zone_.center.y;
        const float d2 = dx * dx + dy * dy;
        if (d2 <= maxInsideSq) continue;
        const float scale = maxInside / std::sqrt(d2);
        p.x = zone_.center.x + dx * scale;
        p.y = zone_.center.y + dy * scale;
    }
}

void World::updateBotAI(Snake& bot, float dt) {
    bot.aiDecisionTimer -= dt;
    if (bot.aiDecisionTimer > 0.0f) return;

    std::uniform_real_distribution<float> timerDist(0.08f, 0.20f);
    bot.aiDecisionTimer = timerDist(rng_);

    const float distCenter = (bot.head - zone_.center).length();
    const float wallMargin = std::max(130.0f, bot.radius * 6.0f);
    if (distCenter > zone_.radius - wallMargin) {
        bot.aiTargetAngle = std::atan2(zone_.center.y - bot.head.y, zone_.center.x - bot.head.x);
        bot.aiWantsBoost = false;
        return;
    }

    const Vec2 lookAhead{
        bot.head.x + std::cos(bot.angle) * 72.0f,
        bot.head.y + std::sin(bot.angle) * 72.0f
    };
    grid_.queryNeighborhood(lookAhead.x, lookAhead.y, queryBuffer_);

    float avoidX = 0.0f;
    float avoidY = 0.0f;
    for (const auto& entry : queryBuffer_) {
        if (entry.snakeId == bot.id) continue;
        const float dx = bot.head.x - entry.x;
        const float dy = bot.head.y - entry.y;
        const float d2 = dx * dx + dy * dy;
        const float avoidR = bot.radius + entry.radius + 78.0f;
        if (d2 < avoidR * avoidR && d2 > 1.0f) {
            const float d = std::sqrt(d2);
            const float weight = (avoidR - d) / avoidR;
            avoidX += (dx / d) * weight * 3.5f;
            avoidY += (dy / d) * weight * 3.5f;
        }
    }

    if (avoidX != 0.0f || avoidY != 0.0f) {
        bot.aiTargetAngle = std::atan2(std::sin(bot.angle) + avoidY, std::cos(bot.angle) + avoidX);
        bot.aiWantsBoost = false;
        return;
    }

    if (!coreDrops_.empty()) {
        const auto& c = coreDrops_.front();
        if (distSq(bot.head, c.pos) < 440.0f * 440.0f) {
            bot.aiTargetAngle = std::atan2(c.pos.y - bot.head.y, c.pos.x - bot.head.x);
            bot.aiWantsBoost = (bot.personality == BotPersonality::Hunter && bot.mass > 85.0f);
            return;
        }
    }

    const float scanR = (bot.personality == BotPersonality::Scavenger) ? 310.0f : 210.0f;
    const float scanR2 = scanR * scanR;
    const Orb* bestOrb = nullptr;
    float bestScore = 0.0f;
    const std::size_t step = std::max<std::size_t>(1, orbs_.size() / 60);
    for (std::size_t i = 0; i < orbs_.size(); i += step) {
        const auto& orb = orbs_[i];
        const float d2 = distSq(bot.head, orb.pos);
        if (d2 < scanR2) {
            const float value = (orb.isDeathOrb ? orb.mass * 2.0f : orb.mass) / (std::sqrt(d2) + 25.0f);
            if (value > bestScore) {
                bestScore = value;
                bestOrb = &orb;
            }
        }
    }

    if (bestOrb) {
        bot.aiTargetAngle = std::atan2(bestOrb->pos.y - bot.head.y, bestOrb->pos.x - bot.head.x);
        bot.aiWantsBoost = (bot.personality == BotPersonality::Hunter && bestOrb->isDeathOrb && bot.mass > 85.0f);
    } else {
        std::uniform_real_distribution<float> wander(-0.45f, 0.45f);
        bot.aiTargetAngle = bot.angle + wander(rng_);
        bot.aiWantsBoost = false;
    }
}

void World::eliminateSnake(Snake& victim, Snake* killer, EliminationReason /*reason*/) {
    if (!victim.alive) return;
    victim.alive = false;
    victim.placement = static_cast<std::uint16_t>(aliveCount() + 1);

    if (killer && killer->id != victim.id) {
        ++killer->kills;
    }

    const std::size_t segStep = std::max<std::size_t>(1, victim.segments.size() / std::min<std::size_t>(victim.segments.size(), 36));
    std::uniform_real_distribution<float> scatter(-36.0f, 36.0f);
    std::uniform_real_distribution<float> orbMass(10.0f, 18.0f);

    for (std::size_t i = 0; i < victim.segments.size(); i += segStep) {
        Vec2 pos = victim.segments[i];
        const Vec2 fromCenter = pos - zone_.center;
        const float d = fromCenter.length();
        if (d > zone_.radius - 24.0f && d > 0.001f) {
            pos = zone_.center + fromCenter * ((zone_.radius - 26.0f) / d);
        }
        const float m = orbMass(rng_);
        orbs_.push_back(Orb{
            .pos = pos,
            .vel = {scatter(rng_), scatter(rng_)},
            .mass = m,
            .radius = clampValue(4.5f + std::sqrt(m) * 1.05f, 5.0f, 13.5f),
            .colorIndex = victim.skinIndex,
            .isDeathOrb = true
        });
    }
}

void World::step(float dt) {
    ++tick_;
    matchTime_ += dt;

    (void)zone_.step(dt, rng_);

    coreDropTimer_ -= dt;
    if (coreDropTimer_ <= 0.0f && coreDrops_.size() < 2 && zone_.radius > 240.0f) {
        spawnCoreDrop();
        std::uniform_real_distribution<float> nextDrop(16.0f, 22.0f);
        coreDropTimer_ = nextDrop(rng_);
    }

    if (orbs_.size() < 240) {
        spawnAmbientOrbs(3);
    }

    // 1. Update movement & rebuild spatial hash
    grid_.clear();
    for (auto& s : snakes_) {
        if (!s.alive) continue;

        if (s.isBot) {
            updateBotAI(s, dt);
            s.targetAngle = s.aiTargetAngle;
            s.boosting = s.aiWantsBoost && (s.mass > config_.minBoostMass);
        }

        if (s.nearMissCooldown > 0.0f) s.nearMissCooldown -= dt;
        if (s.slingshotTimer > 0.0f) s.slingshotTimer -= dt;
        if (s.wallBounceCooldown > 0.0f) s.wallBounceCooldown -= dt;

        const float turnRate = s.boosting ? config_.boostTurnRate : config_.normalTurnRate;
        const float diff = wrapAngle(s.targetAngle - s.angle);
        const float maxTurn = turnRate * dt;
        s.angle += clampValue(diff, -maxTurn, maxTurn);

        float speed = config_.baseSpeed;
        if (s.boosting) {
            speed = config_.boostSpeed;
            const float burn = config_.boostMassBurnPerSec * dt;
            s.mass = std::max(config_.minMass, s.mass - burn);
            s.boostTrailAccum += burn;
            if (s.boostTrailAccum >= 6.0f && !s.segments.empty()) {
                s.boostTrailAccum = 0.0f;
                orbs_.push_back(Orb{
                    .pos = s.segments.back(),
                    .vel = {0.0f, 0.0f},
                    .mass = 3.6f,
                    .radius = 5.0f,
                    .colorIndex = s.skinIndex,
                    .isDeathOrb = false
                });
            }
        }
        if (s.slingshotTimer > 0.0f) speed *= config_.slingshotMultiplier;

        const float moveDist = speed * dt;
        s.head.x += std::cos(s.angle) * moveDist;
        s.head.y += std::sin(s.angle) * moveDist;
        s.radius = Snake::computeRadius(s.mass);
        s.peakMass = std::max(s.peakMass, s.mass);

        // Solid shrinking wall smoothly retracts/deflects snakes back inside
        deflectFromSolidWall(s);

        s.trailAccum += moveDist;
        while (s.trailAccum >= kTrailStep) {
            s.trailAccum -= kTrailStep;
            s.trail.push_front(s.head);
        }

        const std::size_t stride = static_cast<std::size_t>(kSegmentSpacing / kTrailStep);
        const std::size_t maxPoints = (Snake::computeSegmentCount(s.mass) + 4) * stride;
        while (s.trail.size() > maxPoints) {
            s.trail.pop_back();
        }
        s.rebuildSegments();

        for (std::size_t k = 1; k < s.segments.size(); k += 2) {
            const Vec2& seg = s.segments[k];
            grid_.insert(seg.x, seg.y, s.radius * 0.9f, s.id);
        }
    }

    // 2. Collision resolution (head-to-head mutual KO & head-to-body KO)
    struct PendingKill {
        SnakeId victimId;
        SnakeId killerId;
        EliminationReason reason;
    };
    std::vector<PendingKill> pendingKills;

    for (std::size_t i = 0; i < snakes_.size(); ++i) {
        auto& s = snakes_[i];
        if (!s.alive) continue;

        for (std::size_t j = i + 1; j < snakes_.size(); ++j) {
            auto& o = snakes_[j];
            if (!o.alive) continue;
            const float rSum = s.radius + o.radius - 4.0f;
            if (distSq(s.head, o.head) < rSum * rSum) {
                pendingKills.push_back({s.id, kInvalidSnakeId, EliminationReason::HeadOnCollision});
                pendingKills.push_back({o.id, kInvalidSnakeId, EliminationReason::HeadOnCollision});
            }
        }

        grid_.queryNeighborhood(s.head.x, s.head.y, queryBuffer_);
        for (const auto& entry : queryBuffer_) {
            if (entry.snakeId == s.id) continue;
            const float hitR = s.radius * 0.78f + entry.radius * 0.84f;
            const float d2 = distSq(s.head, {entry.x, entry.y});
            if (d2 < hitR * hitR) {
                pendingKills.push_back({s.id, entry.snakeId, EliminationReason::BodyCollision});
                break;
            }
            if (!s.isBot && s.nearMissCooldown <= 0.0f) {
                const float nearR = hitR + 18.0f;
                if (d2 < nearR * nearR) {
                    ++s.nearMisses;
                    s.nearMissCooldown = config_.nearMissCooldown;
                    s.slingshotTimer = config_.slingshotDuration;
                    s.mass += config_.nearMissBonusMass;
                }
            }
        }
    }

    for (const auto& k : pendingKills) {
        Snake* victim = findSnake(k.victimId);
        Snake* killer = (k.killerId == kInvalidSnakeId) ? nullptr : findSnake(k.killerId);
        if (victim) eliminateSnake(*victim, killer, k.reason);
    }

    // 3. Magnetic orb collection & wall clamping
    for (std::size_t i = orbs_.size(); i-- > 0;) {
        auto& orb = orbs_[i];
        if (orb.vel.lengthSq() > 1.0f) {
            orb.pos += orb.vel * dt;
            orb.vel = orb.vel * 0.9f;
        }
        const Vec2 fromCenter = orb.pos - zone_.center;
        const float dO = fromCenter.length();
        if (dO > zone_.radius - 18.0f && dO > 0.001f) {
            orb.pos = zone_.center + fromCenter * ((zone_.radius - 22.0f) / dO);
        }

        bool eaten = false;
        for (auto& s : snakes_) {
            if (!s.alive) continue;
            const Vec2 diff = s.head - orb.pos;
            const float d2 = diff.lengthSq();
            const float magR = s.radius * 4.4f + 26.0f;
            if (d2 < magR * magR) {
                const float d = std::max(1.0f, std::sqrt(d2));
                if (d < s.radius + orb.radius + 5.0f) {
                    s.mass += orb.mass;
                    eaten = true;
                    break;
                }
                const float pull = (1.0f - d / magR) * 320.0f * dt;
                orb.pos += diff * (pull / d);
            }
        }
        if (eaten) {
            // O(1) swap-and-pop removal keeps vector dense and fast
            orbs_[i] = orbs_.back();
            orbs_.pop_back();
        }
    }

    // 4. Golden Star Core Drops
    for (std::size_t i = coreDrops_.size(); i-- > 0;) {
        const auto& c = coreDrops_[i];
        bool taken = false;
        for (auto& s : snakes_) {
            if (!s.alive) continue;
            const float rSum = s.radius + c.radius + 8.0f;
            if (distSq(s.head, c.pos) < rSum * rSum) {
                s.mass += c.mass;
                s.slingshotTimer = 1.9f;
                taken = true;
                break;
            }
        }
        if (taken) {
            coreDrops_[i] = coreDrops_.back();
            coreDrops_.pop_back();
        }
    }
}

std::size_t World::aliveCount() const noexcept {
    std::size_t count = 0;
    for (const auto& s : snakes_) {
        if (s.alive) ++count;
    }
    return count;
}

MatchStats World::stats() const noexcept {
    return MatchStats{
        .tick = tick_,
        .matchSeconds = matchTime_,
        .aliveCount = aliveCount(),
        .orbCount = orbs_.size(),
        .coreDropCount = coreDrops_.size(),
        .mapId = mapId_
    };
}

} // namespace coil
