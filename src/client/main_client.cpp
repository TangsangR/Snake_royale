// made by Tangsang rai
#include "coil/core/Math.hpp"
#include "coil/core/Types.hpp"
#include "coil/net/Client.hpp"
#include "coil/net/Prediction.hpp"
#include "coil/platform/WindowIcon.hpp"
#include "coil/sim/World.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "audio.hpp"
#include "profile.hpp"
#include "snake_art.hpp"
#include "ui.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <string>
#include <vector>

namespace {
using art::drawCartoonSnake;
using art::kSkins;
using art::kOrbColors;
using art::SkinPalette;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTwoPi = 2.0f * kPi;

// --- Visual Themes matching config/maps.json ---
enum class PatternType { Stripes, Rings, Checker, Hex, Tiles };
enum class PropType { Flower, Bubble, Sprinkle, Ember, Leaf };

struct MapTheme {
    coil::MapId id;
    const char* name;
    Color outside;
    Color outsideDark;
    Color floorA;
    Color floorB;
    Color gridLine;
    Color rimOuter;
    Color rimMain;
    Color rimInner;
    Color nextZone;
    PatternType pattern;
    PropType propType;
};

constexpr std::array<MapTheme, 5> kMaps{{
    {coil::MapId::SunlitMeadow, "Sunlit Meadow",
     {37, 67, 38, 255}, {28, 51, 30, 255}, {106, 184, 77, 255}, {93, 169, 66, 255},
     {255, 255, 255, 22}, {75, 46, 22, 255}, {217, 119, 6, 255}, {254, 243, 199, 255},
     {255, 255, 255, 190}, PatternType::Stripes, PropType::Flower},
    {coil::MapId::CoralReef, "Coral Reef",
     {10, 46, 61, 255}, {6, 32, 43, 255}, {19, 129, 156, 255}, {15, 111, 136, 255},
     {186, 230, 253, 30}, {6, 51, 68, 255}, {251, 113, 133, 255}, {255, 228, 230, 255},
     {254, 240, 138, 190}, PatternType::Rings, PropType::Bubble},
    {coil::MapId::CandyCloudland, "Candy Cloudland",
     {112, 58, 98, 255}, {85, 41, 73, 255}, {253, 231, 243, 255}, {230, 250, 245, 255},
     {219, 39, 119, 20}, {91, 33, 71, 255}, {244, 114, 182, 255}, {255, 255, 255, 255},
     {14, 165, 233, 180}, PatternType::Checker, PropType::Sprinkle},
    {coil::MapId::MagmaForge, "Magma Forge",
     {44, 17, 17, 255}, {28, 10, 10, 255}, {58, 43, 43, 255}, {48, 34, 34, 255},
     {251, 146, 60, 28}, {26, 9, 9, 255}, {249, 115, 22, 255}, {253, 230, 138, 255},
     {254, 240, 138, 180}, PatternType::Hex, PropType::Ember},
    {coil::MapId::AutumnCourtyard, "Autumn Courtyard",
     {59, 36, 24, 255}, {41, 23, 15, 255}, {201, 147, 98, 255}, {186, 131, 83, 255},
     {84, 46, 20, 36}, {59, 33, 16, 255}, {234, 88, 12, 255}, {255, 237, 213, 255},
     {255, 255, 255, 190}, PatternType::Tiles, PropType::Leaf},
}};

struct MapProp {
    Vector2 pos;
    float size;
    float rot;
    float phase;
    Color color;
};

struct Particle {
    Vector2 pos;
    Vector2 vel;
    float life;
    float maxLife;
    float r;
    Color color;
};

struct KillEntry {
    std::string text;
    Color accent;
    float life;
};

enum class AppState { Menu, Lobby, Playing, Paused, GameOver };

enum class LobbyView { Browse, Create, Passcode, RoomWait };

// Modal overlays that sit above whichever screen is showing.
enum class Modal { None, Name, Settings };

float randFloat(float lo, float hi) {
    return lo + (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * (hi - lo);
}

Color withAlpha(Color c, unsigned char a) {
    c.a = a;
    return c;
}

void drawStarCore(Vector2 pos, float r, float angle) {
    DrawCircleV(pos, r * 1.95f, Color{251, 191, 36, 70});
    constexpr int kPts = 10;
    std::array<Vector2, kPts> verts{};
    for (int i = 0; i < kPts; ++i) {
        const float a = angle + (static_cast<float>(i) / kPts) * kTwoPi - kPi * 0.5f;
        const float rad = (i % 2 == 0) ? r : (r * 0.52f);
        verts[i] = {pos.x + std::cos(a) * rad, pos.y + std::sin(a) * rad};
    }
    for (int i = 0; i < kPts; ++i) {
        const Vector2 a = verts[i];
        const Vector2 b = verts[(i + 1) % kPts];
        DrawTriangle(pos, b, a, Color{253, 224, 71, 255});
        DrawLineEx(a, b, 3.5f, Color{30, 27, 24, 255});
    }
    DrawCircleV({pos.x - r * 0.16f, pos.y - r * 0.18f}, r * 0.22f, Color{255, 255, 255, 190});
}

void drawDashedCircle(Vector2 center, float radius, float thickness, Color color, int dashes = 48) {
    for (int i = 0; i < dashes; i += 2) {
        const float a0 = (static_cast<float>(i) / dashes) * kTwoPi;
        const float a1 = (static_cast<float>(i + 1) / dashes) * kTwoPi;
        const Vector2 p0{center.x + std::cos(a0) * radius, center.y + std::sin(a0) * radius};
        const Vector2 p1{center.x + std::cos(a1) * radius, center.y + std::sin(a1) * radius};
        DrawLineEx(p0, p1, thickness, color);
    }
}

void generateProps(std::vector<MapProp>& props) {
    props.clear();
    // ~105 props covered the old 2600-radius floor; 160 keeps the same density on 3200.
    props.reserve(160);
    for (int i = 0; i < 160; ++i) {
        const float a = randFloat(0.0f, kTwoPi);
        const float d = std::sqrt(randFloat(0.0f, 1.0f)) * (coil::kWorldInitialRadius - 120.0f);
        props.push_back(MapProp{
            .pos = {std::cos(a) * d, std::sin(a) * d},
            .size = randFloat(13.0f, 27.0f),
            .rot = randFloat(0.0f, kTwoPi),
            .phase = randFloat(0.0f, kTwoPi),
            .color = kOrbColors[static_cast<std::size_t>(std::rand()) % kOrbColors.size()]
        });
    }
}

void spawnBurst(std::vector<Particle>& particles, Vector2 pos, Color col, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        if (particles.size() >= 360) particles.erase(particles.begin());
        const float a = randFloat(0.0f, kTwoPi);
        const float sp = randFloat(speed * 0.25f, speed);
        particles.push_back(Particle{
            .pos = pos,
            .vel = {std::cos(a) * sp, std::sin(a) * sp},
            .life = randFloat(0.22f, 0.55f),
            .maxLife = 0.55f,
            .r = randFloat(3.0f, 6.5f),
            .color = col
        });
    }
}

// --- ONLINE MODE -------------------------------------------------------------------------
// The server is authoritative: every snapshot is decoded into the same containers the local
// simulation uses, so the whole render/HUD path works unchanged. Trails are rebuilt locally
// from the streamed head positions (the wire only carries the head + angle + mass).
struct NetSession {
    coil::net::Client client;
    coil::net::SampledView view{};
    bool active{false};
    std::string host{"127.0.0.1"};
    std::uint16_t port{coil::net::kDefaultPort};
    bool hadFirstSnapshot{false};
    // client-side prediction for the local snake (see applyLocalPrediction)
    coil::Vec2 predPos{};
    float predAngle{0.0f};
    bool predInit{false};
    coil::Vec2 predErr{}; // decaying correction so server fixes never snap the view
};

// Marches the local snake across the interpolation window using the input we are sending.
// The maths lives in coil/net/Prediction.hpp so the test suite can check it directly.
void applyLocalPrediction(coil::net::SampledView& view, float desiredAngle, bool boosting,
                          float horizonSeconds) {
    if (view.yourId == coil::kInvalidSnakeId || !view.yourAlive) return;
    coil::net::NetSnake* own = nullptr;
    for (auto& s : view.snakes) {
        if (s.id == view.yourId) {
            own = &s;
            break;
        }
    }
    if (own == nullptr || !own->alive) return;

    const coil::net::PredictedHead head = coil::net::predictHead(own->x, own->y, own->angle,
                                                                 desiredAngle, boosting,
                                                                 horizonSeconds);
    own->x = head.x;
    own->y = head.y;
    own->angle = head.angle;
    own->boosting = boosting;
}

void applyNetView(coil::World& world, const coil::net::SampledView& view, const coil::net::Client& net,
                  std::vector<Particle>& particles, std::vector<KillEntry>& killFeed) {
    auto& snakes = world.mirrorSnakes();
    std::vector<std::uint8_t> seen(snakes.size(), 0);

    for (const auto& ns : view.snakes) {
        std::size_t idx = snakes.size();
        for (std::size_t i = 0; i < snakes.size(); ++i) {
            if (snakes[i].id == ns.id) {
                idx = i;
                break;
            }
        }
        if (idx == snakes.size()) {
            coil::Snake fresh{};
            fresh.id = ns.id;
            fresh.name = net.nameOf(ns.id);
            if (fresh.name.empty()) fresh.name = ns.bot ? "Bot" : "Snake";
            fresh.skinIndex = ns.skinIndex;
            fresh.isBot = ns.bot;
            fresh.head = {ns.x, ns.y};
            fresh.trail.push_front({ns.x, ns.y});
            fresh.rebuildSegments();
            snakes.push_back(std::move(fresh));
            seen.push_back(0); // keep the seen[] bookkeeping in lockstep with the snake list
            idx = snakes.size() - 1;
        }
        seen[idx] = 1;

        coil::Snake& s = snakes[idx];
        s.head = {ns.x, ns.y};
        s.angle = ns.angle;
        s.targetAngle = ns.angle;
        s.mass = ns.mass;
        s.radius = coil::Snake::computeRadius(ns.mass);
        s.alive = ns.alive;
        s.boosting = ns.boosting;
        s.slingshotTimer = ns.slingshot ? 0.1f : 0.0f;
        s.isBot = ns.bot;
        s.skinIndex = ns.skinIndex;
        if (s.name.empty() || s.name == "Snake") {
            const std::string rosterName = net.nameOf(ns.id);
            if (!rosterName.empty()) s.name = rosterName;
        }

        if (!s.trail.empty()) {
            const float tdx = ns.x - s.trail.front().x;
            const float tdy = ns.y - s.trail.front().y;
            if (tdx * tdx + tdy * tdy > coil::kTrailStep * coil::kTrailStep) {
                s.trail.push_front({ns.x, ns.y});
                const std::size_t maxPoints = (coil::Snake::computeSegmentCount(s.mass) + 3) * 2;
                while (s.trail.size() > maxPoints) s.trail.pop_back();
            }

            // The wire only carries the head, so the client has to reproduce what the
            // server's deflectFromSolidWall does: drag the whole body inside the solid
            // wall. Without this the reconstructed trail keeps the points it had when the
            // zone was bigger and the snake is drawn straight through the wall.
            const float maxInside = std::max(20.0f, view.zoneRadius - s.radius - 3.0f);
            const float insideSq = maxInside * maxInside;
            auto pullInside = [&](coil::Vec2& p) {
                const float dx = p.x - view.zoneX;
                const float dy = p.y - view.zoneY;
                const float d2 = dx * dx + dy * dy;
                if (d2 <= insideSq) return;
                const float scale = maxInside / std::sqrt(d2);
                p.x = view.zoneX + dx * scale;
                p.y = view.zoneY + dy * scale;
            };
            pullInside(s.head);
            for (auto& p : s.trail) pullInside(p);

            // Re-derive the body every frame, exactly like the fixed-timestep simulation does.
            // Rebuilding only when a new trail point lands left the segments frozen while the
            // head moved on, so the body snapped forward once per kTrailStep - the online
            // "flicker" that the offline game never had.
            s.rebuildSegments();
        }
    }

    // Anything the server stopped sending has been eliminated.
    for (std::size_t i = snakes.size(); i-- > 0;) {
        if (seen[i] != 0 && snakes[i].alive) continue;
        const auto& dead = snakes[i];
        const Color tint = kSkins[dead.skinIndex % kSkins.size()].head;
        spawnBurst(particles, {dead.head.x, dead.head.y}, tint, 16, 190.0f);
        killFeed.insert(killFeed.begin(), KillEntry{dead.name + " burst!", tint, 4.0f});
        if (killFeed.size() > 5) killFeed.pop_back();
        snakes.erase(snakes.begin() + static_cast<std::ptrdiff_t>(i));
    }

    auto& orbs = world.mirrorOrbs();
    orbs.clear();
    orbs.reserve(view.orbs.size());
    for (const auto& o : view.orbs) {
        coil::Orb orb{};
        orb.pos = {o.x, o.y};
        orb.mass = o.mass;
        orb.radius = o.radius;
        orb.colorIndex = o.colorIndex;
        orb.isDeathOrb = o.deathOrb;
        orbs.push_back(orb);
    }

    auto& cores = world.mirrorCoreDrops();
    cores.clear();
    cores.reserve(view.cores.size());
    for (const auto& c : view.cores) {
        coil::CoreDrop drop{};
        drop.pos = {c.x, c.y};
        drop.radius = c.radius;
        drop.mass = c.mass;
        cores.push_back(drop);
    }

    auto& zone = world.mirrorZone();
    zone.center = {view.zoneX, view.zoneY};
    zone.radius = view.zoneRadius;
    zone.timer = view.zoneTimer;
    zone.phase = view.zonePhase;
    zone.isShrinking = view.zoneShrinking;
}

// Reads COIL_SERVER="host:port" so the online button works without a text field.
void parseServerAddress(const std::string& raw, std::string& host, std::uint16_t& port) {
    const std::size_t colon = raw.rfind(':');
    if (colon == std::string::npos) {
        if (!raw.empty()) host = raw;
        return;
    }
    host = raw.substr(0, colon);
    if (host.empty()) host = "127.0.0.1";
    const int parsed = std::atoi(raw.substr(colon + 1).c_str());
    if (parsed > 0 && parsed <= 65535) port = static_cast<std::uint16_t>(parsed);
}

// Where players point the client: SNAKE_SERVER / COIL_SERVER env first, then a plain
// `server.txt` (host:port) next to the executable — that is what gets shipped with a build.
void readServerEnv(std::string& host, std::uint16_t& port) {
    const char* env = std::getenv("SNAKE_SERVER");
    if (env == nullptr || env[0] == '\0') env = std::getenv("COIL_SERVER");
    if (env != nullptr && env[0] != '\0') {
        parseServerAddress(env, host, port);
        return;
    }

    const char* candidates[] = {"server.txt", "../server.txt", "./assets/server.txt"};
    for (const char* path : candidates) {
        if (!FileExists(path)) continue;
        char buffer[128]{};
        if (std::FILE* f = std::fopen(path, "rb")) {
            const std::size_t n = std::fread(buffer, 1, sizeof(buffer) - 1, f);
            std::fclose(f);
            if (n == 0) continue;
        } else {
            continue;
        }
        std::string raw(buffer);
        // Trim whitespace / newlines
        const std::size_t first = raw.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        const std::size_t last = raw.find_last_not_of(" \t\r\n");
        parseServerAddress(raw.substr(first, last - first + 1), host, port);
        return;
    }
}

void drawMapArena(const MapTheme& theme, const coil::ArenaZone& z, const std::vector<MapProp>& props,
                  float animClock, bool showNextZone, float minX, float maxX, float minY, float maxY) {
    // The arena floor is the map itself: it never moves and never shrinks. The safe zone is a
    // separate circle that closes in on top of it, and everything outside that circle is
    // shaded as storm. (Drawing the floor with z.radius rescaled the whole map - ground
    // circle, stripes, props - on every frame while the zone closed, which is what read as
    // the ground being eaten and the layers sliding through each other.)
    constexpr float kArenaR = coil::kWorldInitialRadius;
    constexpr float kArenaR2 = kArenaR * kArenaR;

    // Ground base circle (fixed size, always the whole map)
    DrawCircleV({0.0f, 0.0f}, kArenaR, theme.floorA);

    // Subtle map-specific pattern inside the arena (viewport + arena culled)
    if (theme.pattern == PatternType::Stripes) {
        const float w = 110.0f;
        const float startX = std::floor(minX / (w * 2.0f)) * (w * 2.0f);
        for (float x = startX; x <= maxX + w; x += w * 2.0f) {
            const float dx = (x + w * 0.5f);
            if (std::fabs(dx) >= kArenaR) continue;
            const float halfH = std::sqrt(std::max(0.0f, kArenaR2 - dx * dx));
            DrawRectangleRec({x, -halfH, w, halfH * 2.0f}, withAlpha(theme.floorB, 215));
        }
    } else if (theme.pattern == PatternType::Rings) {
        for (float r = 140.0f; r < kArenaR - 8.0f; r += 160.0f) {
            DrawRing({0.0f, 0.0f}, r, r + 42.0f, 0.0f, 360.0f, 72, theme.floorB);
        }
    } else if (theme.pattern == PatternType::Checker || theme.pattern == PatternType::Tiles) {
        const float ts = (theme.pattern == PatternType::Checker) ? 98.0f : 112.0f;
        const float startX = std::floor(minX / ts) * ts;
        const float startY = std::floor(minY / ts) * ts;
        for (float x = startX; x <= maxX; x += ts) {
            for (float y = startY; y <= maxY; y += ts) {
                const int ix = static_cast<int>(std::floor(x / ts));
                const int iy = static_cast<int>(std::floor(y / ts));
                if (((ix + iy) & 1) == 0) continue;
                const float cx = x + ts * 0.5f;
                const float cy = y + ts * 0.5f;
                // Kept generous: a tile that crosses the arc is clipped by the mask ring
                // below, so the pattern reaches the wall instead of stopping short of it.
                if (cx * cx + cy * cy < kArenaR2) {
                    DrawRectangleRec({x, y, ts, ts}, theme.floorB);
                }
            }
        }
    } else if (theme.pattern == PatternType::Hex) {
        const float hs = 94.0f;
        const float startX = std::floor(minX / hs) * hs;
        const float startY = std::floor(minY / hs) * hs;
        for (float x = startX; x <= maxX; x += hs) {
            for (float y = startY; y <= maxY; y += hs) {
                const float cx = x + hs * 0.5f;
                const float cy = y + hs * 0.5f;
                if (cx * cx + cy * cy < kArenaR2) {
                    DrawRectangleLinesEx({x + 6.0f, y + 6.0f, hs - 12.0f, hs - 12.0f}, 2.0f, theme.gridLine);
                }
            }
        }
    }

    // Decorative theme props: fixed in the world, so they stay where they are as the zone closes
    for (const auto& p : props) {
        if (p.pos.x < minX - 40.0f || p.pos.x > maxX + 40.0f || p.pos.y < minY - 40.0f || p.pos.y > maxY + 40.0f) continue;
        const float dx = p.pos.x;
        const float dy = p.pos.y;
        if (dx * dx + dy * dy > (kArenaR - 60.0f) * (kArenaR - 60.0f)) continue; // kept clear of the wall

        if (theme.propType == PropType::Flower) {
            for (int k = 0; k < 5; ++k) {
                const float a = p.rot + (static_cast<float>(k) / 5.0f) * kTwoPi;
                DrawCircleV({p.pos.x + std::cos(a) * p.size * 0.4f, p.pos.y + std::sin(a) * p.size * 0.4f}, p.size * 0.25f, {255, 255, 255, 58});
            }
            DrawCircleV(p.pos, p.size * 0.22f, {253, 224, 71, 130});
        } else if (theme.propType == PropType::Bubble) {
            const float wob = std::sin(animClock * 1.4f + p.phase) * 5.0f;
            DrawCircleLines(static_cast<int>(p.pos.x + wob), static_cast<int>(p.pos.y), p.size * 0.62f, {186, 230, 253, 72});
        } else if (theme.propType == PropType::Sprinkle) {
            DrawRectanglePro({p.pos.x, p.pos.y, p.size, 8.0f}, {p.size * 0.5f, 4.0f}, p.rot * 57.2958f, withAlpha(p.color, 90));
        } else if (theme.propType == PropType::Ember) {
            const auto a = static_cast<unsigned char>(35.0f + std::sin(animClock * 2.2f + p.phase) * 18.0f);
            DrawCircleV(p.pos, p.size * 0.9f, {251, 146, 60, a});
        } else if (theme.propType == PropType::Leaf) {
            const float ang = (p.rot + std::sin(animClock * 0.8f + p.phase) * 0.16f) * 57.2958f;
            DrawRectanglePro({p.pos.x, p.pos.y, p.size, p.size * 0.45f}, {p.size * 0.5f, p.size * 0.22f}, ang, {234, 88, 12, 70});
        }
    }

    // --- The map's own edge -------------------------------------------------------------
    // The floor is a circle, but the pattern is made of squares and rings that cannot follow
    // an arc: they used to be culled a little inside the circle (leaving a band of bare floor
    // before the edge) and a tile whose centre passed the test could still poke out past it.
    // The two drawers below settle both: the mask wipes everything that crossed the arc back
    // to void, and the wall covers the ragged band, so the boundary reads as a real fence.
    DrawRing({0.0f, 0.0f}, kArenaR, kArenaR + 6000.0f, 0.0f, 360.0f, 128, theme.outside);
    {
        // Deliberately thin (10 px): the floor has to run all the way out to the wall, so this
        // is only a hairline edge on the arc - not a band that reads as blank space between
        // the map and the fence.
        constexpr float kEdge = 10.0f;
        DrawRing({0.0f, 0.0f}, kArenaR - kEdge, kArenaR + 2.0f, 0.0f, 360.0f, 128, theme.rimOuter);
        DrawRing({0.0f, 0.0f}, kArenaR - kEdge, kArenaR - kEdge + 4.0f, 0.0f, 360.0f, 128, theme.rimInner);
    }

    if (showNextZone && z.targetRadius < z.radius - 14.0f) {
        drawDashedCircle({z.targetCenter.x, z.targetCenter.y}, z.targetRadius, 4.0f, theme.nextZone, 56);
    }

    // Storm: one opaque ring covers everything outside the safe circle. Opaque on purpose -
    // a translucent storm let the grass, tiles and props show through as a dim ghost, which
    // read as a badly coloured map instead of "that part is gone". It is drawn well past the
    // arena edge so there is no seam between "storm over grass" and "storm over the void",
    // and it is a single draw call: nothing underneath is rebuilt while the zone closes.
    {
        const float innerR = z.radius + 30.0f;
        DrawRing({z.center.x, z.center.y}, innerR, innerR + 16000.0f, 0.0f, 360.0f, 128, theme.outsideDark);
    }

    // Thick cartoon bumper rim (solid deflecting wall!)
    DrawRing({z.center.x, z.center.y}, z.radius, z.radius + 32.0f, 0.0f, 360.0f, 112, theme.rimOuter);
    DrawRing({z.center.x, z.center.y}, z.radius + 2.0f, z.radius + 19.0f, 0.0f, 360.0f, 112,
             z.isShrinking ? Color{251, 113, 133, 255} : theme.rimMain);
    DrawRing({z.center.x, z.center.y}, z.radius - 2.0f, z.radius + 3.0f, 0.0f, 360.0f, 112, theme.rimInner);
}

void drawMinimap(const MapTheme& theme, const coil::World& world, int screenH) {
    const float r = 64.0f;
    const Vector2 center{14.0f + r, static_cast<float>(screenH) - 14.0f - r};
    const float scale = (r - 6.0f) / coil::kWorldInitialRadius;

    DrawCircleV(center, r + 3.0f, {255, 255, 255, 90});
    DrawCircleV(center, r, theme.outsideDark);

    const auto& z = world.zone();
    const Vector2 zPos{center.x + z.center.x * scale, center.y + z.center.y * scale};
    DrawCircleV(zPos, std::max(3.0f, z.radius * scale), withAlpha(theme.floorA, 120));
    DrawCircleLines(static_cast<int>(zPos.x), static_cast<int>(zPos.y), std::max(3.0f, z.radius * scale), z.isShrinking ? Color{251, 113, 133, 255} : theme.rimMain);

    if (z.targetRadius < z.radius - 12.0f) {
        drawDashedCircle({center.x + z.targetCenter.x * scale, center.y + z.targetCenter.y * scale},
                         std::max(2.0f, z.targetRadius * scale), 1.5f, WHITE, 24);
    }

    for (const auto& c : world.coreDrops()) {
        DrawCircleV({center.x + c.pos.x * scale, center.y + c.pos.y * scale}, 4.5f, {253, 224, 71, 255});
    }

    for (const auto& s : world.snakes()) {
        if (!s.alive) continue;
        DrawCircleV({center.x + s.head.x * scale, center.y + s.head.y * scale},
                    s.isBot ? 2.6f : 4.5f, s.isBot ? kSkins[s.skinIndex % kSkins.size()].head : WHITE);
    }
}

} // namespace

int main() {
    // FLAG_WINDOW_HIDDEN: the window is created but stays off-screen until the icon is
    // in place. Windows builds the taskbar button the moment a window is first shown and
    // keeps the icon it saw then, so showing the window before SetWindowIcon() left the
    // taskbar stuck on the generic executable glyph while the title bar looked right.
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_WINDOW_HIDDEN);
    InitWindow(1280, 720, "SNAKE ROYALE — Cartoon Snake Battle Royale");
    SetTargetFPS(144);

    // Window / taskbar / alt-tab icon. The artwork baked into the .exe wins (it works
    // from any working directory and even when assets/ is missing); otherwise fall back
    // to assets/icon.png, looked up next to the binary first.
    if (!plat::applyEmbeddedWindowIcon(GetWindowHandle())) {
        const std::string exeDir = GetApplicationDirectory();
        const std::string candidates[] = {
            std::string("assets/icon.png"),
            exeDir + "assets/icon.png",
            std::string("../assets/icon.png"),
            std::string("../../assets/icon.png"),
        };
        for (const std::string& iconPath : candidates) {
            if (!FileExists(iconPath.c_str())) continue;
            Image icon = LoadImage(iconPath.c_str());
            if (icon.data == nullptr) continue;
            ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            ImageResize(&icon, 256, 256);
            SetWindowIcon(icon);
            UnloadImage(icon);
            break;
        }
    }
    // Now the icon slots are filled — reveal the window.
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    SetExitKey(KEY_NULL); // Let Esc toggle Pause instead of quitting immediately

    // Bundled type family (Titan One / Poppins / Space Mono) with system fallbacks.
    ui::loadFonts("assets/fonts");
    aud::init("assets/audio");
    ui::onClickSound = [] { aud::play(aud::Sfx::Click); };
    ui::onHoverSound = [] {
        // One blip per selection change, whatever the input device is doing.
        static double lastBlip = -1.0;
        const double now = GetTime();
        if (now - lastBlip < 0.06) return;
        lastBlip = now;
        aud::play(aud::Sfx::Hover);
    };

    // Saved profile: name, skin, map and volumes are asked once and then remembered.
    profile::Data prof = profile::load();
    aud::setVolume(prof.sfx, prof.music);
    if (prof.muted) aud::toggleMute();

    coil::World world(2026u);
    std::size_t currentMapIdx = (prof.map >= 0) ? static_cast<std::size_t>(prof.map) % kMaps.size()
                                                : static_cast<std::size_t>(std::rand()) % kMaps.size();
    std::size_t selectedSkinIdx = static_cast<std::size_t>(std::max(0, prof.skin)) % kSkins.size();
    bool isDuoMode = false;
    std::string playerName = prof.name; // "" until the player has picked one

    // --- Modal overlays: first-run welcome, rename, settings ---
    Modal modal = playerName.empty() ? Modal::Name : Modal::None;
    bool firstRunName = playerName.empty();
    std::string nameDraft = playerName;
    std::string nameError;
    int nameFieldFocus = 1001; // the name text field grabs the caret on first run
    float sliderBlipTimer = 0.0f;

    auto saveProfile = [&]() {
        prof.name = playerName;
        prof.skin = static_cast<int>(selectedSkinIdx);
        prof.map = static_cast<int>(currentMapIdx);
        prof.music = aud::bank().musicVolume;
        prof.sfx = aud::bank().sfxVolume;
        prof.muted = aud::bank().muted;
        profile::save(prof);
    };

    // Applies the text in the name field; returns false when it is empty.
    auto acceptName = [&]() -> bool {
        const std::string clean = profile::cleanName(nameDraft);
        if (clean.empty()) {
            nameError = "PICK A NAME FIRST";
            aud::play(aud::Sfx::Error);
            return false;
        }
        playerName = clean;
        nameDraft = clean;
        nameError.clear();
        firstRunName = false;
        saveProfile();
        aud::play(aud::Sfx::Confirm);
        return true;
    };

    NetSession net;
    readServerEnv(net.host, net.port);
    bool onlineMode = false;

    // --- Lobby / room browser state ---
    LobbyView lobbyView = LobbyView::Browse;
    std::uint16_t lobbySelectedRoom = 0;
    std::string lobbyRoomName = "My Room";
    std::string lobbyPasscode;
    int lobbyMaxPlayers = 8;
    int lobbyBots = 12;
    int lobbyFocus = -1;
    std::string lobbyError;
    float lobbyErrorTimer = 0.0f;
    float lobbyRefresh = 0.0f;
    float lobbyAge = 0.0f;
    std::uint8_t lobbySeenError = 0;
    std::string menuNotice;
    float menuNoticeTimer = 0.0f;
    bool zoneWasShrinking = false;
    float zoneBannerTimer = 0.0f;
    AppState prevState = AppState::Menu;
    float sfxTrackMass = 0.0f;
    int sfxTrackKills = 0;
    float prevMenuNoticeTimer = 0.0f;
    float prevLobbyErrorTimer = 0.0f;

    std::vector<MapProp> props;
    std::vector<Particle> particles;
    std::vector<KillEntry> killFeed;
    std::vector<bool> prevAlive;

    AppState state = AppState::Menu;
    coil::SnakeId p1Id = coil::kInvalidSnakeId;
    coil::SnakeId p2Id = coil::kInvalidSnakeId;
    std::uint16_t finalPlace = 1;
    float finalPeakMass = 0.0f;
    std::uint16_t finalKills = 0;
    std::uint16_t finalNearMisses = 0;
    bool wonMatch = false;

    float animClock = 0.0f;
    float shakeMag = 0.0f;
    double accumulator = 0.0;
    Camera2D cam{};
    cam.zoom = 1.0f;

    // The arena grew to 2600 units while the zoom tuning was authored for 1900, so pull the
    // camera back by the same ratio — the player still sees the whole fight coming.
    const float viewScale = 1900.0f / coil::kWorldInitialRadius;

    // --- Title-screen attract mode ------------------------------------------------
    // The old title screen ran a single bot that ate forever: after a minute it was a
    // giant 140-segment worm coiling inside a collapsed zone. Now the backdrop is a small
    // rotating cast of bots, each with its own size ceiling, refreshed whenever the arena
    // gets small - so it always reads as a live match instead of one runaway snake.
    struct ShowcaseSnake {
        coil::SnakeId id;
        float massCap;
    };
    std::vector<ShowcaseSnake> showcase;
    constexpr std::size_t kShowcaseCast = 5;
    static constexpr const char* kShowcaseNames[kShowcaseCast] = {"Viper", "Mochi", "Noodle", "Pickles", "Ziggy"};
    static constexpr float kShowcaseMassCaps[kShowcaseCast] = {200.0f, 260.0f, 330.0f, 420.0f, 300.0f};
    static constexpr float kShowcaseRoundSeconds = 48.0f;
    float showcaseTimer = 0.0f;
    std::size_t showcaseFocusIdx = 0;
    float showcaseFocusTimer = 0.0f;
    float menuFade = 0.0f;
    float boostBlend = 0.0f;

    // Adds one showcase bot on a random ring slot and returns its id.
    auto spawnShowcaseSnake = [&]() {
        const std::size_t slot = showcase.size() % kShowcaseCast;
        const float ang = static_cast<float>(std::rand() % 628) * 0.01f;
        const float ring = world.zone().radius * (0.20f + 0.28f * static_cast<float>(std::rand() % 100) * 0.01f);
        const coil::Vec2 pos{world.zone().center.x + std::cos(ang) * ring,
                             world.zone().center.y + std::sin(ang) * ring};
        const std::uint8_t skin = (slot == 0)
            ? static_cast<std::uint8_t>(selectedSkinIdx)
            : static_cast<std::uint8_t>((selectedSkinIdx + 2 + slot * 2) % kSkins.size());
        const coil::SnakeId id = world.spawnHumanPlayer(kShowcaseNames[slot], skin, pos,
                                                        ang + kPi * 0.5f + ((slot & 1u) ? 0.8f : -0.8f));
        if (auto* s = world.findSnake(id)) {
            s->isBot = true;
            s->personality = static_cast<coil::BotPersonality>(slot % 3);
            s->aiTargetAngle = s->angle;
            s->aiDecisionTimer = 0.0f;
        }
        showcase.push_back({id, kShowcaseMassCaps[slot]});
        return id;
    };

    // Shared transient-VFX reset: every path that (re)enters a match or the title backdrop
    // clears the same state, so nothing from the previous run bleeds through.
    auto resetSceneVisuals = [&](float zoom) {
        particles.clear();
        killFeed.clear();
        generateProps(props);
        cam.target = {0.0f, 0.0f};
        cam.zoom = zoom;
        boostBlend = 0.0f;
        shakeMag = 0.0f;
    };

    // Tears the online session down from any path (timeout, lost connection, back to menu).
    auto endOnlineSession = [&]() {
        net.client.disconnect();
        net.active = false;
        net.hadFirstSnapshot = false;
        net.predInit = false;
        onlineMode = false;
    };

    auto initShowcaseMenu = [&]() {
        if (net.active) endOnlineSession();
        world.startMatch(/*botCount=*/0, kMaps[currentMapIdx].id);
        p2Id = coil::kInvalidSnakeId;
        showcase.clear();
        p1Id = coil::kInvalidSnakeId;
        for (std::size_t i = 0; i < kShowcaseCast; ++i) {
            const coil::SnakeId id = spawnShowcaseSnake();
            if (i == 0) p1Id = id; // the headliner wears the skin picked in the menu
        }
        showcaseTimer = 0.0f;
        showcaseFocusIdx = 0;
        showcaseFocusTimer = 9.0f;
        resetSceneVisuals(0.8f);
        state = AppState::Menu;
    };

    auto startMatch = [&](bool shuffleMap) {
        if (shuffleMap) {
            currentMapIdx = (currentMapIdx + 1 + static_cast<std::size_t>(std::rand()) % (kMaps.size() - 1)) % kMaps.size();
        }
        world.startMatch(/*botCount=*/isDuoMode ? 18 : 19, kMaps[currentMapIdx].id);
        p1Id = world.spawnHumanPlayer(playerName.empty() ? "Viper" : playerName,
                                      static_cast<std::uint8_t>(selectedSkinIdx),
                                      {isDuoMode ? -240.0f : 0.0f, 0.0f}, 0.0f);
        if (isDuoMode) {
            p2Id = world.spawnHumanPlayer("Player 2",
                                          static_cast<std::uint8_t>((selectedSkinIdx + 1) % kSkins.size()),
                                          {240.0f, 0.0f}, kPi);
        } else {
            p2Id = coil::kInvalidSnakeId;
        }

        prevAlive.assign(world.snakes().size(), true);
        resetSceneVisuals((isDuoMode ? 0.65f : 1.34f) * viewScale);
        wonMatch = false;
        state = AppState::Playing;
    };

    // Connects to the dedicated server; the world is then driven entirely by snapshots.
    // Online match start (shared by quick-join and by joining/creating a room).
    auto beginOnlinePlay = [&]() {
        net.hadFirstSnapshot = false;
        net.predInit = false;
        onlineMode = true;
        isDuoMode = false;
        p1Id = coil::kInvalidSnakeId;
        p2Id = coil::kInvalidSnakeId;
        prevAlive.clear();

        // Wipe the local showcase state so nothing stale is drawn while connecting.
        world.mirrorSnakes().clear();
        world.mirrorOrbs().clear();
        world.mirrorCoreDrops().clear();

        resetSceneVisuals(1.34f * viewScale);
        wonMatch = false;
        state = AppState::Playing;
    };

    // Quick join: straight into the server's Main Room (used by the autoplay hook).
    auto startOnlineMatch = [&]() {
        if (!net.client.connect(net.host, net.port, playerName.empty() ? "Viper" : playerName,
                                static_cast<std::uint8_t>(selectedSkinIdx))) {
            return;
        }
        net.active = true;
        beginOnlinePlay();
    };

    // Room browser: connect to the lobby, then pick / create a room.
    auto enterLobby = [&]() {
        if (!net.client.connectLobby(net.host, net.port, playerName.empty() ? "Viper" : playerName,
                                     static_cast<std::uint8_t>(selectedSkinIdx))) {
            menuNotice = "COULD NOT OPEN A SOCKET";
            menuNoticeTimer = 4.0f;
            return;
        }
        net.active = true;
        onlineMode = false;
        lobbyView = LobbyView::Browse;
        lobbySelectedRoom = 0;
        lobbyFocus = -1;
        lobbyError.clear();
        lobbyErrorTimer = 0.0f;
        lobbyRefresh = 0.0f;
        lobbyAge = 0.0f;
        lobbySeenError = 0;
        lobbyRoomName = "My Room";
        lobbyPasscode.clear();
        lobbyMaxPlayers = 8;
        lobbyBots = 12;
        state = AppState::Lobby;
    };

    initShowcaseMenu();

    // Dev/QA hook: jump straight into an online match (windowed smoke tests, CI screenshots).
    const char* autoPlay = std::getenv("SNAKE_AUTOPLAY");
    if (autoPlay == nullptr || autoPlay[0] == '\0') autoPlay = std::getenv("COIL_AUTOPLAY");
    if (autoPlay != nullptr && autoPlay[0] != 0) {
        // Dev hooks never wait on the welcome popup.
        if (modal == Modal::Name) {
            if (playerName.empty()) playerName = "Viper";
            modal = Modal::None;
            firstRunName = false;
        }
    }
    if (autoPlay != nullptr && autoPlay[0] == '1') {
        startOnlineMatch();
    } else if (autoPlay != nullptr && std::strcmp(autoPlay, "local") == 0) {
        startMatch(false); // offline single-player, handy for UI screenshots
    } else if (autoPlay != nullptr && (std::strcmp(autoPlay, "lobby") == 0 || std::strcmp(autoPlay, "create") == 0 ||
                                       std::strcmp(autoPlay, "wait") == 0)) {
        enterLobby(); // straight to the room browser
        if (state == AppState::Lobby && std::strcmp(autoPlay, "create") == 0) lobbyView = LobbyView::Create;
        if (state == AppState::Lobby && std::strcmp(autoPlay, "wait") == 0) {
            net.client.createRoom("My Room", "", 8, 12); // lands in the waiting room as host
        }
    }

    // Dev/QA hook: open a specific screen directly for screenshots (pause | gameover | win).
    const char* wantState = std::getenv("SNAKE_DEBUG_STATE");
    if (wantState == nullptr || wantState[0] == '\0') wantState = std::getenv("COIL_DEBUG_STATE");
    if (wantState != nullptr && wantState[0] != '\0') {
        if (std::strcmp(wantState, "pause") == 0) {
            state = AppState::Paused;
        } else if (std::strcmp(wantState, "gameover") == 0) {
            finalPlace = 3;
            finalPeakMass = 842.0f;
            finalKills = 2;
            finalNearMisses = 7;
            wonMatch = false;
            state = AppState::GameOver;
        } else if (std::strcmp(wantState, "win") == 0) {
            finalPlace = 1;
            finalPeakMass = 1620.0f;
            finalKills = 6;
            finalNearMisses = 12;
            wonMatch = true;
            state = AppState::GameOver;
        }
    }

    // Dev/QA hook: open a modal straight away (name | settings) for screenshots.
    const char* wantModal = std::getenv("COIL_DEBUG_MODAL");
    if (wantModal != nullptr && wantModal[0] != '\0') {
        if (std::strcmp(wantModal, "name") == 0) {
            modal = Modal::Name;
            nameDraft = playerName;
            firstRunName = playerName.empty();
        } else if (std::strcmp(wantModal, "settings") == 0) {
            modal = Modal::Settings;
            nameFieldFocus = -1;
        }
    }

    // Input captured this frame; the online predictor reuses it after the snapshots are polled.
    float localDesiredAngle = 0.0f;
    bool localBoosting = false;
    bool localHasInput = false;

    bool quitRequested = false;
    while (!WindowShouldClose() && !quitRequested) {
        const float rawDt = std::min(GetFrameTime(), 0.05f);
        animClock += rawDt;

        // Menu keyboard navigation: arrows hop between widgets, Enter/Space presses them.
        ui::focusBeginFrame();
        const bool modalOpen = modal != Modal::None;
        if (state != AppState::Playing && !modalOpen) {
            bool moved = false;
            if (IsKeyPressed(KEY_UP)) moved = ui::focusMove(0, -1);
            else if (IsKeyPressed(KEY_DOWN)) moved = ui::focusMove(0, 1);
            else if (IsKeyPressed(KEY_LEFT)) moved = ui::focusMove(-1, 0);
            else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_TAB)) moved = ui::focusMove(1, 0);
            if (moved && ui::onHoverSound) ui::onHoverSound();
        }
        if (menuNoticeTimer > 0.0f) menuNoticeTimer = std::max(0.0f, menuNoticeTimer - rawDt);
        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        cam.offset = {static_cast<float>(sw) * 0.5f, static_cast<float>(sh) * 0.5f};
        // Resolution factor: 1.0 at the design size 1280x720, smaller in a small window,
        // bigger in a big one. The gameplay camera is multiplied by it so a window resize
        // only changes how many pixels a world unit is worth, never how much of the arena
        // you can see. Also drives the UI in-game HUD scale (see ui::gScale below).
        const float resScale = std::clamp(std::min(static_cast<float>(sw) / 1280.0f,
                                                   static_cast<float>(sh) / 720.0f),
                                          0.30f, 4.0f);

        // F11 toggles fullscreen at any window shape; the layout below follows it.
        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();

        // Keyboard shortcuts
        if (!modalOpen && (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE))) {
            if (state == AppState::Playing) { state = AppState::Paused; aud::play(aud::Sfx::Back); }
            else if (state == AppState::Paused) { state = AppState::Playing; aud::play(aud::Sfx::Click); }
        }
        if (IsKeyPressed(KEY_M)) aud::toggleMute();

        // Input is captured fresh every frame. Without this reset the flag stayed true after
        // the last frame the player steered, so the predictor kept extrapolating the snake
        // with a mouse angle from however long ago the player died.
        localHasInput = false;

        // Low-latency live player inputs
        if (state == AppState::Playing) {
            if (const auto* p1 = world.findSnake(p1Id); p1 && p1->alive) {
                float desired = p1->targetAngle;
                const bool arrowInput = isDuoMode && (IsKeyDown(KEY_UP) || IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_RIGHT));
                if (arrowInput) {
                    const float kx = (IsKeyDown(KEY_RIGHT) ? 1.0f : 0.0f) - (IsKeyDown(KEY_LEFT) ? 1.0f : 0.0f);
                    const float ky = (IsKeyDown(KEY_DOWN) ? 1.0f : 0.0f) - (IsKeyDown(KEY_UP) ? 1.0f : 0.0f);
                    if (kx != 0.0f || ky != 0.0f) desired = std::atan2(ky, kx);
                } else {
                    const Vector2 mp = GetMousePosition();
                    const Vector2 pScreen = GetWorldToScreen2D({p1->head.x, p1->head.y}, cam);
                    const float dx = mp.x - pScreen.x;
                    const float dy = mp.y - pScreen.y;
                    if (dx * dx + dy * dy > 16.0f) desired = std::atan2(dy, dx);
                }
                const bool boost = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsKeyDown(KEY_SPACE);
                localDesiredAngle = desired;
                localBoosting = boost;
                localHasInput = true;
                if (onlineMode) {
                    net.client.sendInput(desired, boost); // authoritative server applies it
                } else {
                    world.setPlayerInput(p1Id, desired, boost);
                }
            }

            if (p2Id != coil::kInvalidSnakeId) {
                if (const auto* p2 = world.findSnake(p2Id); p2 && p2->alive) {
                    const float kx = (IsKeyDown(KEY_D) ? 1.0f : 0.0f) - (IsKeyDown(KEY_A) ? 1.0f : 0.0f);
                    const float ky = (IsKeyDown(KEY_S) ? 1.0f : 0.0f) - (IsKeyDown(KEY_W) ? 1.0f : 0.0f);
                    float desired = p2->targetAngle;
                    if (kx != 0.0f || ky != 0.0f) desired = std::atan2(ky, kx);
                    world.setPlayerInput(p2Id, desired, IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
                }
            }
        }

        // Fixed-timestep simulation keeps running on Menu AND GameOver (no weird freeze/shake!)
        // Online the server owns the simulation: we only decode snapshots and mirror them.
        if (state == AppState::Paused || onlineMode) {
            // handled below for the online branch
        } else {
            accumulator += rawDt;
            while (accumulator >= coil::kFixedDt) {
                world.step(coil::kFixedDt);
                accumulator -= coil::kFixedDt;

                // Track eliminations for bursts & kill feed during gameplay
                if (state == AppState::Playing) {
                    const auto& all = world.snakes();
                    if (prevAlive.size() != all.size()) prevAlive.assign(all.size(), true);
                    for (std::size_t i = 0; i < all.size(); ++i) {
                        if (prevAlive[i] && !all[i].alive) {
                            prevAlive[i] = false;
                            const auto& s = all[i];
                            spawnBurst(particles, {s.head.x, s.head.y}, kSkins[s.skinIndex % kSkins.size()].head, 20, 210.0f);
                            killFeed.insert(killFeed.begin(), KillEntry{s.name + " burst!", kSkins[s.skinIndex % kSkins.size()].head, 4.0f});
                            if (killFeed.size() > 5) killFeed.pop_back();
                        }
                    }

                    // Check player death / victory
                    const auto* p1 = world.findSnake(p1Id);
                    const auto* p2 = (p2Id != coil::kInvalidSnakeId) ? world.findSnake(p2Id) : nullptr;
                    const bool p1Alive = p1 && p1->alive;
                    const bool p2Alive = p2 && p2->alive;

                    if (!p1Alive && !p2Alive && p1) {
                        finalPlace = p1->placement;
                        finalPeakMass = p1->peakMass;
                        finalKills = p1->kills;
                        finalNearMisses = p1->nearMisses;
                        wonMatch = false;
                        shakeMag = 0.0f; // Calm smooth transition into death screen!
                        state = AppState::GameOver;
                    } else if (world.aliveCount() == 1 && (p1Alive || p2Alive)) {
                        const auto* winner = p1Alive ? p1 : p2;
                        finalPlace = 1;
                        finalPeakMass = winner->peakMass;
                        finalKills = winner->kills;
                        finalNearMisses = winner->nearMisses;
                        wonMatch = true;
                        shakeMag = 0.0f;
                        state = AppState::GameOver;
                    }
                }
            }
        }

        // --- Title-screen attract mode housekeeping ---
        if (state == AppState::Menu && !onlineMode) {
            showcaseTimer += rawDt;

            // Soft mass ceiling per showcase bot: they still eat, they just stop growing.
            const float capLerp = 1.0f - std::exp(-2.5f * rawDt);
            for (const auto& sc : showcase) {
                auto* s = world.findSnake(sc.id);
                if (s && s->alive && s->mass > sc.massCap) {
                    s->mass = coil::lerp(s->mass, sc.massCap, capLerp);
                }
            }

            // Collisions thin the cast out - top it back up so the backdrop never empties.
            if (world.aliveCount() < kShowcaseCast) {
                const coil::SnakeId fresh = spawnShowcaseSnake();
                const coil::Snake* headliner = world.findSnake(p1Id);
                if (headliner == nullptr || !headliner->alive) p1Id = fresh;
            }

            // The backdrop camera features one snake at a time, then drifts to the next.
            showcaseFocusTimer -= rawDt;
            if (showcaseFocusTimer <= 0.0f && !showcase.empty()) {
                for (std::size_t k = 0; k < showcase.size(); ++k) {
                    showcaseFocusIdx = (showcaseFocusIdx + 1) % showcase.size();
                    const coil::Snake* cand = world.findSnake(showcase[showcaseFocusIdx].id);
                    if (cand != nullptr && cand->alive) break;
                }
                showcaseFocusTimer = 9.0f;
            }

            // The zone keeps closing behind the menu, so roll a fresh round before the
            // showcase gets squeezed into one tiny ring.
            if (showcaseTimer > kShowcaseRoundSeconds ||
                world.zone().radius < coil::kWorldInitialRadius * 0.62f) {
                initShowcaseMenu();
                menuFade = 1.0f;
            }
        }
        if (menuFade > 0.0f) menuFade = std::max(0.0f, menuFade - rawDt * 1.6f);

        // --- Lobby (room browser) ---
        if (state == AppState::Lobby && net.active) {
            net.client.poll();
            lobbyAge += rawDt;
            lobbyRefresh -= rawDt;
            if (lobbyRefresh <= 0.0f) {
                net.client.requestRoomList();
                lobbyRefresh = 0.7f;
            }
            if (lobbyErrorTimer > 0.0f) lobbyErrorTimer = std::max(0.0f, lobbyErrorTimer - rawDt);

            const std::uint8_t err = net.client.lastJoinError();
            if (err != 0 && err != lobbySeenError) {
                lobbySeenError = err;
                if (err == static_cast<std::uint8_t>(coil::net::JoinResultCode::BadPassword)) lobbyError = "WRONG PASSCODE";
                else if (err == static_cast<std::uint8_t>(coil::net::JoinResultCode::NotFound)) lobbyError = "ROOM NOT FOUND";
                else lobbyError = "ROOM FULL OR TOO MANY ROOMS";
                lobbyErrorTimer = 2.5f;
                if (lobbyView == LobbyView::RoomWait) lobbyView = LobbyView::Browse; // kicked out
            }

            const bool unreachable = net.client.lastPacketTime() > 0.0 ? net.client.timedOut(6.0) : (lobbyAge > 4.0f);
            if (unreachable) {
                net.client.disconnect();
                net.active = false;
                state = AppState::Menu;
                menuNotice = "COULD NOT REACH " + net.host + ":" + std::to_string(net.port);
                menuNoticeTimer = 4.0f;
            } else if (net.client.inRoom()) {
                if (net.client.roomStarted()) beginOnlinePlay();
                else lobbyView = LobbyView::RoomWait;
            }
        }

        if (onlineMode && state != AppState::Paused) {
            net.client.poll();

            if (net.client.timedOut(5.0) || net.client.joinTimedOut(3.0)) {
                const bool neverJoined = !net.client.welcomed();
                endOnlineSession();
                initShowcaseMenu();
                menuNotice = neverJoined ? ("COULD NOT REACH " + net.host + ":" + std::to_string(net.port))
                                         : std::string("CONNECTION LOST");
                menuNoticeTimer = 4.0f;
            } else if (net.client.welcomed()) {
                if (p1Id == coil::kInvalidSnakeId) {
                    p1Id = net.client.yourId();
                    currentMapIdx = static_cast<std::size_t>(net.client.mapId()) % kMaps.size();
                }

                if (net.client.snapshotCount() > 0) {
                    net.hadFirstSnapshot = true;
                    // The buffer depth is measured, not guessed: two snapshot intervals plus
                    // the observed jitter (see Client::interpolationDelay).
                    const double interpDelay = net.client.interpolationDelay();
                    net.client.sample(interpDelay, net.view);
                    if (net.view.yourId != coil::kInvalidSnakeId) p1Id = net.view.yourId;

                    // Predict the local snake over the interpolation window, then hide server
                    // corrections behind an offset that decays instead of snapping. The
                    // horizon carries the measured one-way latency too, so the head lands on
                    // what the server is simulating now and not on data that is already stale.
                    if (localHasInput && net.view.yourAlive) {
                        applyLocalPrediction(net.view, localDesiredAngle, localBoosting,
                                             static_cast<float>(net.client.predictionHorizon()));
                        coil::net::NetSnake* own = nullptr;
                        for (auto& s : net.view.snakes) {
                            if (s.id == net.view.yourId) { own = &s; break; }
                        }
                        if (own != nullptr) {
                            const coil::Vec2 target{own->x, own->y};
                            if (!net.predInit) {
                                net.predInit = true;
                                net.predPos = target;
                                net.predAngle = own->angle;
                                net.predErr = {0.0f, 0.0f};
                            } else {
                                // Where the head would sit this frame if we kept the old offset.
                                const coil::Vec2 shown{target.x - net.predErr.x,
                                                       target.y - net.predErr.y};
                                // Faster than interpolation alone can explain -> the server
                                // corrected us (bounce, kill, respawn). Absorb it as an offset.
                                const float limit = 480.0f * rawDt + 3.0f;
                                if (distSq(shown, net.predPos) > limit * limit) {
                                    net.predErr = {target.x - net.predPos.x,
                                                   target.y - net.predPos.y};
                                }
                                const float decay = std::exp(-rawDt * 16.0f);
                                net.predErr.x *= decay;
                                net.predErr.y *= decay;
                                net.predPos = {target.x - net.predErr.x, target.y - net.predErr.y};
                                net.predAngle = own->angle;
                            }
                            own->x = net.predPos.x;
                            own->y = net.predPos.y;
                        }
                    } else {
                        net.predInit = false;
                    }

                    applyNetView(world, net.view, net.client, particles, killFeed);

                    if (state == AppState::Playing) {
                        const coil::Snake* me = world.findSnake(p1Id);
                        if (!net.view.yourAlive || me == nullptr || !me->alive) {
                            finalPlace = std::max<std::uint16_t>(1, net.view.aliveCount + 1);
                            finalPeakMass = me ? me->mass : 0.0f;
                            finalKills = 0;
                            finalNearMisses = 0;
                            wonMatch = false;
                            shakeMag = 0.0f;
                            state = AppState::GameOver;
                        } else if (net.view.matchOver) {
                            finalPlace = 1;
                            finalPeakMass = me ? me->mass : 0.0f;
                            finalKills = 0;
                            finalNearMisses = 0;
                            wonMatch = true;
                            shakeMag = 0.0f;
                            state = AppState::GameOver;
                        }
                    }
                }
            }
        }

        // Update particles & kill feed
        for (std::size_t i = particles.size(); i-- > 0; ) {
            particles[i].life -= rawDt;
            if (particles[i].life <= 0.0f) {
                particles[i] = particles.back();
                particles.pop_back();
                continue;
            }
            particles[i].pos.x += particles[i].vel.x * rawDt;
            particles[i].pos.y += particles[i].vel.y * rawDt;
            particles[i].vel.x *= 0.93f;
            particles[i].vel.y *= 0.93f;
        }
        for (std::size_t i = killFeed.size(); i-- > 0; ) {
            killFeed[i].life -= rawDt;
            if (killFeed[i].life <= 0.0f) killFeed.erase(killFeed.begin() + static_cast<std::ptrdiff_t>(i));
        }

        // Zone phase banner (fires the moment the wall starts closing)
        {
            const bool shrinkingNow = world.zone().isShrinking;
            if (state == AppState::Playing) {
                if (shrinkingNow && !zoneWasShrinking) { zoneBannerTimer = 2.2f; aud::play(aud::Sfx::Zone); }
                if (zoneBannerTimer > 0.0f) zoneBannerTimer = std::max(0.0f, zoneBannerTimer - rawDt);
            } else {
                zoneBannerTimer = 0.0f;
            }
            zoneWasShrinking = shrinkingNow;
        }

        // --- Sound: music scene, transitions and gameplay feedback ---
        {
            aud::setScene(state == AppState::Playing ? aud::Scene::Game : aud::Scene::Menu,
                          static_cast<int>(currentMapIdx));
            aud::update();

            if (prevState == AppState::Playing && state == AppState::GameOver) {
                aud::play(wonMatch ? aud::Sfx::Start : aud::Sfx::Death);
            }
            if (prevState == AppState::Playing && state == AppState::Paused) {
                // handled in the key handler; nothing else to do
            }
            prevState = state;

            // error toast / notice appeared -> buzzer
            if (menuNoticeTimer > prevMenuNoticeTimer + 0.5f) aud::play(aud::Sfx::Error);
            prevMenuNoticeTimer = menuNoticeTimer;
            if (lobbyErrorTimer > prevLobbyErrorTimer + 0.5f) aud::play(aud::Sfx::Error);
            prevLobbyErrorTimer = lobbyErrorTimer;

            // eating + killing feedback for the local snake (works offline and online)
            if (state == AppState::Playing) {
                if (const coil::Snake* me = world.findSnake(p1Id); me && me->alive) {
                    if (sfxTrackMass <= 0.0f) sfxTrackMass = me->mass;
                    if (me->mass > sfxTrackMass + 0.75f) {
                        aud::playEat();
                        sfxTrackMass = me->mass;
                    } else if (me->mass < sfxTrackMass - 0.75f) {
                        sfxTrackMass = me->mass; // shrank (zone burn) - resync silently
                    }
                    if (me->kills > sfxTrackKills) aud::play(aud::Sfx::Kill);
                    sfxTrackKills = static_cast<int>(me->kills);
                }
            } else {
                sfxTrackMass = 0.0f;
                sfxTrackKills = 0;
            }
        }

        // Camera tracking
        const auto* p1 = world.findSnake(p1Id);
        const auto* p2 = (p2Id != coil::kInvalidSnakeId) ? world.findSnake(p2Id) : nullptr;
        if (state == AppState::Menu || state == AppState::Lobby) {
            // Attract-mode camera: a slow drone that trails the featured snake and drifts
            // to the next one, with a gently breathing zoom.
            const coil::Snake* focus = nullptr;
            if (!onlineMode && !showcase.empty()) {
                focus = world.findSnake(showcase[showcaseFocusIdx % showcase.size()].id);
                if (focus != nullptr && !focus->alive) focus = nullptr;
            }
            if (focus != nullptr) {
                cam.target.x = coil::lerp(cam.target.x, focus->head.x, 1.0f - std::exp(-3.0f * rawDt));
                cam.target.y = coil::lerp(cam.target.y, focus->head.y, 1.0f - std::exp(-3.0f * rawDt));
            }
            const float breathe = 1.0f + 0.05f * std::sin(animClock * 0.23f);
            cam.zoom = coil::lerp(cam.zoom, 0.92f * breathe * resScale, 1.0f - std::exp(-1.4f * rawDt));
        } else if (state == AppState::Playing) {
            const bool a1 = p1 && p1->alive;
            const bool a2 = p2 && p2->alive;
            // Boost is the only thing that pulls the camera back, and it eases in/out so
            // the speed-up reads as a transition instead of a jump cut.
            const bool anyBoost = (a1 && p1->boosting) || (a2 && p2->boosting);
            boostBlend = coil::lerp(boostBlend, anyBoost ? 1.0f : 0.0f,
                                    1.0f - std::exp(-(anyBoost ? 5.5f : 2.2f) * rawDt));
            if (a1 && a2) {
                cam.target.x = coil::lerp(cam.target.x, (p1->head.x + p2->head.x) * 0.5f, 1.0f - std::exp(-12.0f * rawDt));
                cam.target.y = coil::lerp(cam.target.y, (p1->head.y + p2->head.y) * 0.5f, 1.0f - std::exp(-12.0f * rawDt));
                const float spread = std::hypot(p1->head.x - p2->head.x, p1->head.y - p2->head.y) + 420.0f;
                const float tz = coil::clampValue(std::min(static_cast<float>(sw) / spread, static_cast<float>(sh) / spread), 0.40f, 0.92f) * viewScale
                                 * coil::lerp(1.0f, 0.80f, boostBlend) * resScale;
                cam.zoom = coil::lerp(cam.zoom, tz, 1.0f - std::exp(-4.0f * rawDt));
            } else if (a1 || a2) {
                const auto* f = a1 ? p1 : p2;
                cam.target.x = coil::lerp(cam.target.x, f->head.x, 1.0f - std::exp(-20.0f * rawDt));
                cam.target.y = coil::lerp(cam.target.y, f->head.y, 1.0f - std::exp(-20.0f * rawDt));
                // Close, readable framing; only fatter snakes earn a modest pull-back.
                const float baseZoom = coil::clampValue(1.46f - (f->radius - 12.0f) * 0.020f, 0.80f, 1.44f) * viewScale * resScale;
                const float tz = baseZoom * coil::lerp(1.0f, 0.68f, boostBlend);
                cam.zoom = coil::lerp(cam.zoom, tz, 1.0f - std::exp(-5.0f * rawDt));
            }
        } else if (state == AppState::GameOver) {
            shakeMag = 0.0f; // Never shake on death screen!
            for (const auto& s : world.snakes()) {
                if (s.alive) {
                    cam.target.x = coil::lerp(cam.target.x, s.head.x, 1.0f - std::exp(-5.0f * rawDt));
                    cam.target.y = coil::lerp(cam.target.y, s.head.y, 1.0f - std::exp(-5.0f * rawDt));
                    cam.zoom = coil::lerp(cam.zoom, 0.88f * viewScale * resScale, 1.0f - std::exp(-3.0f * rawDt));
                    break;
                }
            }
        }
        shakeMag *= std::exp(-16.0f * rawDt);
        if (!prof.shake) shakeMag = 0.0f;

        const MapTheme& theme = kMaps[currentMapIdx];

        // --- Render ---
        BeginDrawing();
        ClearBackground(theme.outside);

        BeginMode2D(cam);
        const float halfW = (static_cast<float>(sw) * 0.5f) / cam.zoom + 90.0f;
        const float halfH = (static_cast<float>(sh) * 0.5f) / cam.zoom + 90.0f;
        const float minX = cam.target.x - halfW, maxX = cam.target.x + halfW;
        const float minY = cam.target.y - halfH, maxY = cam.target.y + halfH;

        drawMapArena(theme, world.zone(), props, animClock, state == AppState::Playing, minX, maxX, minY, maxY);

        // Glossy cartoon orbs
        for (const auto& o : world.orbs()) {
            if (o.pos.x < minX || o.pos.x > maxX || o.pos.y < minY || o.pos.y > maxY) continue;
            const Color col = kOrbColors[o.colorIndex % kOrbColors.size()];
            DrawCircleV({o.pos.x + 2.0f, o.pos.y + 3.0f}, o.radius, {0, 0, 0, 48});
            DrawCircleV({o.pos.x, o.pos.y}, o.radius + (o.isDeathOrb ? 2.2f : 1.5f), {15, 23, 42, 195});
            DrawCircleV({o.pos.x, o.pos.y}, o.radius, col);
            DrawCircleV({o.pos.x - o.radius * 0.28f, o.pos.y - o.radius * 0.28f}, o.radius * 0.3f, {255, 255, 255, 190});
        }

        // Golden Star Core Drops
        for (const auto& c : world.coreDrops()) {
            drawStarCore({c.pos.x, c.pos.y}, c.radius + std::sin(animClock * 4.2f) * 3.5f, animClock * 1.4f);
        }

        // Cartoon snakes
        for (const auto& s : world.snakes()) {
            if (!s.alive) continue;
            drawCartoonSnake(s, animClock, state == AppState::Playing, minX, maxX, minY, maxY);
        }

        // Particles
        for (const auto& p : particles) {
            const auto alpha = static_cast<unsigned char>(coil::clampValue(p.life / p.maxLife, 0.0f, 1.0f) * 255.0f);
            DrawCircleV(p.pos, p.r, withAlpha(p.color, alpha));
        }

        EndMode2D();

        // Soft cut when the attract-mode round restarts behind the menu.
        if (state == AppState::Menu && menuFade > 0.0f) {
            const float fadeA = menuFade * menuFade * 240.0f;
            DrawRectangle(0, 0, sw, sh, {9, 15, 28, static_cast<unsigned char>(fadeA)});
        }

        // --- UI Overlays ---
        // The UI is authored on a 1280x720 canvas and stretched to the window, so every
        // screen size gets the same layout at the right scale instead of tiny fixed pixels.
        // Inside the block below `sw`/`sh` are the virtual canvas size, and the render matrix
        // is scaled to match; mouse input is read through ui::mouse().
        ui::gScale = std::clamp(std::min(static_cast<float>(sw) / 1280.0f, static_cast<float>(sh) / 720.0f),
                                0.30f, 4.0f);
        const int uiW = static_cast<int>(std::lround(static_cast<float>(sw) / ui::gScale));
        const int uiH = static_cast<int>(std::lround(static_cast<float>(sh) / ui::gScale));
        if (std::getenv("SNAKE_RESIZE_DEBUG") != nullptr) {
            static int lastW = -1, lastH = -1;
            if (uiW != lastW || uiH != lastH) {
                lastW = uiW; lastH = uiH;
                std::fprintf(stderr, "[resize] sw=%d sh=%d scale=%.3f virtual=%dx%d resScale=%.3f\n",
                             sw, sh, ui::gScale, uiW, uiH, resScale);
            }
        }
        rlPushMatrix();
        rlScalef(ui::gScale, ui::gScale, 1.0f);
        {
        const int sw = uiW;
        const int sh = uiH;

        const float cx = static_cast<float>(sw) * 0.5f;

        ui::ButtonStyle goldStyle;
        goldStyle.top = Color{253, 224, 71, 255};
        goldStyle.bottom = Color{234, 158, 8, 255};
        goldStyle.lip = Color{146, 64, 14, 255};
        goldStyle.text = Color{28, 25, 23, 255};

        ui::ButtonStyle greenStyle;
        greenStyle.top = Color{52, 211, 153, 255};
        greenStyle.bottom = Color{16, 185, 129, 255};
        greenStyle.lip = Color{4, 120, 87, 255};
        greenStyle.text = Color{6, 36, 26, 255};

        ui::ButtonStyle slateStyle;
        slateStyle.top = Color{51, 65, 85, 255};
        slateStyle.bottom = Color{30, 41, 59, 255};
        slateStyle.lip = Color{15, 23, 42, 255};
        slateStyle.text = Color{226, 232, 240, 255};
        slateStyle.outlined = false;

        if (state == AppState::Menu && modal == Modal::None) {
            ui::vignette(sw, sh, 0.5f);
            DrawRectangle(0, 0, sw, sh, {10, 18, 30, 52});

            // --- Top-left: square arena card (the map button) ----------------------
            // A chunky square tile that *is* the map: the arena drawn in miniature with its
            // own floor colours, rim and props, its name underneath, and a "3 / 5" counter
            // where the muddy progress dots used to be. The chevrons perch on the arena edge
            // and are big enough to hit.
            {
                const MapTheme& mt = theme;
                const Vector2 mp = ui::mouse();

                static float mapPop = 0.0f; // 1 right after a change, decays to 0
                mapPop *= std::exp(-9.0f * rawDt);

                const float T = 116.0f;
                const Rectangle card{18.0f, 18.0f, T, T};
                const float discY = card.y + 46.0f;      // arena disc centre
                const float rim = 28.0f;

                const int cardId = ui::widgetId(card);
                ui::focusAdd(cardId, card);

                const bool cardFocused = ui::isFocused(cardId);
                const bool cardHover = !ui::gKeyboardMode && CheckCollisionPointRec(mp, card);
                ui::reportHover(cardId, cardHover);
                const bool cardLit = cardHover || cardFocused;
                const Color accent = mt.rimMain;

                // --- Tile: the arena itself ------------------------------------------
                const float pop = 1.0f + 0.05f * mapPop;
                const Rectangle art{card.x - (pop - 1.0f) * T * 0.5f, card.y - (pop - 1.0f) * T * 0.5f,
                                    T * pop, T * pop};
                ui::shadow(art, 0.26f, 16, 12.0f, 0.5f);
                ui::roundedGradient(art, 0.26f, 16, mt.outside, mt.outsideDark);

                const Vector2 c{art.x + art.width * 0.5f, discY - (card.y - art.y)};
                DrawCircleV({c.x, c.y + 1.5f}, rim + 1.0f, ui::alpha(Color{0, 0, 0, 255}, 0.35f));
                DrawCircleV(c, rim, mt.floorB);
                DrawCircleV(c, rim * 0.88f, ui::mix(mt.floorA, mt.floorB, 0.30f));
                DrawRing(c, rim, rim + 2.0f, 0.0f, 360.0f, 40, mt.rimMain);
                {
                    // The arena's real props, scaled from world units into the disc — this
                    // preview is the actual map, not a colour swatch.
                    const float k = (rim * 0.90f) / (coil::kWorldInitialRadius - 120.0f);
                    for (std::size_t i = 0; i < props.size() && i < 30; ++i) {
                        const Vector2 pp{c.x + props[i].pos.x * k, c.y + props[i].pos.y * k};
                        DrawCircleV(pp, 1.5f, ui::alpha(props[i].color, 0.9f));
                    }
                }
                DrawRectangleRoundedLines(art, 0.26f, 16, cardLit ? 2.0f : 1.4f,
                                          cardLit ? ui::alpha(accent, 0.95f)
                                                  : ui::alpha(ui::mix(Color{255, 255, 255, 255}, accent, 0.45f), 0.45f));
                if (cardFocused) ui::focusRing(card, 0.26f, 16);

                // --- Name + counter ---------------------------------------------------
                {
                    float nameSize = 14.0f;
                    const Vector2 nm = ui::measure(ui::g.uiBold, mt.name, nameSize, 0.2f);
                    const float maxW = T - 16.0f;
                    if (nm.x > maxW) nameSize *= maxW / nm.x;
                    ui::textShadow(ui::g.uiBold, mt.name, card.x + T * 0.5f, card.y + 79.0f, nameSize,
                                   Color{241, 245, 249, 255}, Color{6, 12, 24, 225}, 0.2f,
                                   ui::Align::Center, 1.5f);
                }
                {
                    const std::string counter = std::to_string(currentMapIdx + 1) + " / " +
                                                std::to_string(kMaps.size());
                    const Vector2 cm = ui::measure(ui::g.mono, counter, 10.0f, 0.6f);
                    const Rectangle badge{card.x + T * 0.5f - cm.x * 0.5f - 7.0f, card.y + 96.0f,
                                          cm.x + 14.0f, 15.0f};
                    ui::pill(badge, Color{8, 15, 28, 190}, ui::alpha(accent, 0.45f));
                    ui::text(ui::g.mono, counter, card.x + T * 0.5f, card.y + 97.5f, 10.0f,
                             ui::alpha(Color{186, 230, 253, 255}, 0.95f), 0.6f, ui::Align::Center);
                }

                // --- The whole tile is the button: click / Enter advances the map ------
                if ((cardHover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) ||
                    (cardFocused && ui::confirmKey())) {
                    currentMapIdx = (currentMapIdx + 1) % kMaps.size();
                    generateProps(props);
                    aud::play(aud::Sfx::Click);
                    saveProfile();
                    mapPop = 1.0f;
                }
            }
            // --- Top-right: player chip (click to rename) + settings gear ---
            {
                const float gearS = 44.0f;
                const Rectangle gear{static_cast<float>(sw) - 18.0f - gearS, 18.0f, gearS, gearS};
                const Vector2 gc{gear.x + gear.height * 0.5f, gear.y + gear.height * 0.5f};
                const int gearId = ui::widgetId(gear);
                ui::focusAdd(gearId, gear);
                const bool gearFocused = ui::isFocused(gearId);
                const bool gearHover = !ui::gKeyboardMode && CheckCollisionPointRec(ui::mouse(), gear);
                ui::reportHover(gearId, gearHover);
                const bool gearLit = gearHover || gearFocused;
                ui::shadowCircle(gc, gear.width * 0.5f, 8.0f, 0.45f); // round button, round shadow
                DrawCircleV(gc, gear.width * 0.5f, gearLit ? Color{37, 55, 92, 248} : Color{16, 25, 44, 232});
                DrawRing(gc, gear.width * 0.5f - 1.0f, gear.width * 0.5f, 0.0f, 360.0f, 32,
                         gearLit ? Color{125, 211, 252, 235} : Color{255, 255, 255, 56});
                {
                    const Color gcol = gearLit ? Color{186, 230, 253, 255} : Color{203, 213, 225, 235};
                    DrawRing(gc, 6.0f, 9.0f, 0.0f, 360.0f, 20, gcol);
                    for (int i = 0; i < 8; ++i) {
                        const float a = static_cast<float>(i) * (2.0f * PI / 8.0f);
                        DrawCircleV({gc.x + std::cos(a) * 10.6f, gc.y + std::sin(a) * 10.6f}, 2.1f, gcol);
                    }
                    DrawCircleV(gc, 3.4f, gearLit ? Color{37, 55, 92, 255} : Color{16, 25, 44, 255});
                }
                if (gearFocused) DrawRing(gc, gear.width * 0.5f + 3.0f, gear.width * 0.5f + 4.5f, 0.0f, 360.0f, 32,
                                          Color{125, 211, 252, 245});
                if ((gearHover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) || (gearFocused && ui::confirmKey())) {
                    modal = Modal::Settings;
                    nameFieldFocus = -1;
                    aud::play(aud::Sfx::Click);
                }

                const std::string shownName = playerName.empty() ? "Viper" : playerName;
                const Vector2 nm = ui::measure(ui::g.uiBold, shownName, 15.0f, 0.4f);
                const float chipW = 46.0f + nm.x + 44.0f;
                const Rectangle chip{gear.x - 10.0f - chipW, 18.0f, chipW, 44.0f};
                const int chipId = ui::widgetId(chip);
                ui::focusAdd(chipId, chip);
                const bool chipFocused = ui::isFocused(chipId);
                const bool chipHover = !ui::gKeyboardMode && CheckCollisionPointRec(ui::mouse(), chip);
                ui::reportHover(chipId, chipHover);
                const bool chipLit = chipHover || chipFocused;
                if ((chipHover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) || (chipFocused && ui::confirmKey())) {
                    nameDraft = playerName;
                    nameError.clear();
                    firstRunName = false;
                    modal = Modal::Name;
                    nameFieldFocus = 1001;
                    aud::play(aud::Sfx::Click);
                }
                ui::shadow(chip, 0.5f, 12, 8.0f, 0.42f);
                ui::pill(chip, chipLit ? Color{34, 48, 78, 245} : Color{18, 28, 48, 228},
                         chipLit ? Color{125, 211, 252, 210} : Color{255, 255, 255, 42});
                const SkinPalette& sp = kSkins[selectedSkinIdx % kSkins.size()];
                const Vector2 av{chip.x + 24.0f, chip.y + 22.0f};
                DrawCircleV(av, 15.0f, sp.outline);
                DrawCircleV(av, 12.5f, sp.head);
                DrawCircleV({av.x - 4.5f, av.y - 4.0f}, 4.0f, Color{255, 255, 255, 150});
                ui::text(ui::g.uiBold, shownName, chip.x + 44.0f, chip.y + (chip.height - nm.y) * 0.5f, 15.0f,
                         Color{226, 232, 240, 255}, 0.4f);
                {
                    const Vector2 pc{chip.x + chipW - 22.0f, chip.y + 22.0f};
                    DrawCircleV(pc, 13.0f, chipLit ? Color{56, 189, 248, 150} : Color{255, 255, 255, 26});
                    DrawLineEx({pc.x - 5.0f, pc.y + 5.0f}, {pc.x + 4.0f, pc.y - 4.0f}, 2.6f, Color{241, 245, 249, 245});
                    DrawTriangle({pc.x + 3.0f, pc.y - 6.0f}, {pc.x + 6.5f, pc.y - 2.5f}, {pc.x + 7.5f, pc.y - 7.5f},
                                 Color{241, 245, 249, 245});
                }
                if (chipFocused) ui::focusRing(chip, 0.5f, 12);
            }

            // --- Title stack ---
            const float floatY = std::sin(animClock * 1.9f) * 5.0f;
            const float titleSize = std::clamp(static_cast<float>(sw) * 0.064f, 56.0f, 92.0f);
            const float titleY = static_cast<float>(sh) * 0.105f + floatY;
            {
                const std::string title = "SNAKE ROYALE";
                const Vector2 tm = ui::measure(ui::g.display, title, titleSize, 2.0f);
                DrawTextEx(ui::g.display, title.c_str(), {cx - tm.x * 0.5f, titleY + 4.0f}, titleSize, 2.0f, Color{253, 224, 71, 42});
                ui::textOutlined(ui::g.display, title, cx, titleY, titleSize, Color{253, 224, 71, 255}, Color{12, 18, 32, 255}, 5.5f, ui::Align::Center, 2.0f);
                ui::textGradient(ui::g.display, title, cx, titleY, titleSize, Color{254, 249, 195, 255}, Color{245, 158, 11, 255}, 2.0f, ui::Align::Center);
                ui::text(ui::g.uiSemi, "SNAKE BATTLE ROYALE", cx, titleY + tm.y + 4.0f, 14.0f, Color{226, 232, 240, 190}, 4.4f, ui::Align::Center);
            }

            // --- Centered glass dock ---
            const float dw = 420.0f;
            const float dh = 408.0f;
            // Keep clear of the keycap hints row: on a 16:9 canvas (incl. fullscreen) the
            // proportional anchor alone left the dock almost touching the footer.
            const float dockY = std::min(static_cast<float>(sh) * 0.352f,
                                         static_cast<float>(sh) - dh - 84.0f);
            const Rectangle dock{cx - dw * 0.5f, dockY, dw, dh};
            ui::panel(dock, 0.075f, 16, Color{22, 33, 58, 240}, Color{9, 15, 30, 246}, Color{255, 255, 255, 52});

            const float padX = 24.0f;
            float y = dock.y + 22.0f;

            ui::text(ui::g.uiSemi, "MODE", dock.x + padX, y, 11.0f, Color{148, 163, 184, 240}, 1.9f);
            y += 18.0f;
            const int modePick = ui::segmented({dock.x + padX, y, dw - padX * 2.0f, 42.0f}, {"SINGLEPLAYER", "LOCAL CO-OP"},
                                              isDuoMode ? 1 : 0, 14.0f);
            if (modePick == 0) isDuoMode = false;
            else if (modePick == 1) isDuoMode = true;
            y += 42.0f + 16.0f;

            ui::text(ui::g.uiSemi, "SKIN", dock.x + padX, y, 11.0f, Color{148, 163, 184, 240}, 1.9f);
            ui::text(ui::g.uiSemi, kSkins[selectedSkinIdx % kSkins.size()].name, dock.x + dw - padX, y, 11.0f,
                     Color{253, 224, 71, 255}, 1.3f, ui::Align::Right);
            y += 18.0f;
            {
                const float slot = (dw - padX * 2.0f) / static_cast<float>(kSkins.size());
                for (std::size_t i = 0; i < kSkins.size(); ++i) {
                    const Vector2 c{dock.x + padX + slot * (static_cast<float>(i) + 0.5f), y + 22.0f};
                    const Rectangle swatchR{c.x - 19.0f, c.y - 19.0f, 38.0f, 38.0f};
                    const int swatchId = ui::widgetId(swatchR);
                    ui::focusAdd(swatchId, swatchR);
                    const bool focused = ui::isFocused(swatchId);
                    const bool active = (i == selectedSkinIdx);
                    const bool hover = !ui::gKeyboardMode && CheckCollisionPointCircle(ui::mouse(), c, 19.0f);
                    ui::reportHover(swatchId, hover);
                    if ((hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) || (focused && ui::confirmKey())) {
                        selectedSkinIdx = i;
                        if (auto* hero = world.findSnake(p1Id)) hero->skinIndex = static_cast<std::uint8_t>(i);
                        aud::play(aud::Sfx::Click);
                        saveProfile();
                    }
                    const float rad = active ? 18.0f : 15.0f;
                    if (active) {
                        DrawCircleV(c, rad + 7.5f, Color{253, 224, 71, 46});
                        DrawCircleV(c, rad + 4.0f, Color{253, 224, 71, 255});
                    } else if (hover) {
                        DrawCircleV(c, rad + 4.0f, Color{255, 255, 255, 92});
                    }
                    DrawCircleV(c, rad + 2.4f, kSkins[i].outline);
                    DrawCircleV(c, rad, kSkins[i].head);
                    DrawCircleV({c.x - rad * 0.28f, c.y - rad * 0.28f}, rad * 0.32f, Color{255, 255, 255, 150});
                    if (focused) DrawRing(c, rad + 5.0f, rad + 8.0f, 0.0f, 360.0f, 32, Color{125, 211, 252, 255});
                }
            }
            y += 44.0f + 18.0f;

            if (ui::button({dock.x + padX, y, dw - padX * 2.0f, 62.0f}, "PLAY", 30.0f, goldStyle, true, &ui::g.display)) {
                startMatch(false);
            }
            y += 62.0f + 16.0f;

            if (ui::button({dock.x + padX, y, dw - padX * 2.0f, 50.0f}, "PLAY ONLINE", 19.0f, greenStyle)) {
                enterLobby();
            }
            y += 50.0f + 10.0f;

            if (ui::button({dock.x + padX, y, dw - padX * 2.0f, 44.0f}, "QUIT GAME", 16.0f, slateStyle)) {
                aud::play(aud::Sfx::Back);
                quitRequested = true;
            }
            y += 44.0f + 10.0f;
            ui::text(ui::g.mono, "SERVER  " + net.host + ":" + std::to_string(net.port), cx, y, 11.5f,
                     Color{148, 163, 184, 215}, 0.6f, ui::Align::Center);

            // Toast when the last connection attempt failed.
            if (menuNoticeTimer > 0.0f) {
                const float a = std::min(1.0f, menuNoticeTimer);
                const Vector2 nm = ui::measure(ui::g.uiSemi, menuNotice, 15.0f, 0.6f);
                const Rectangle toast{cx - (nm.x + 40.0f) * 0.5f, dock.y - 52.0f, nm.x + 40.0f, 34.0f};
                ui::pill(toast, ui::alpha(Color{88, 20, 32, 235}, a), ui::alpha(Color{251, 113, 133, 170}, a));
                DrawCircleV({toast.x + 16.0f, toast.y + 17.0f}, 4.0f, ui::alpha(Color{251, 113, 133, 255}, a));
                ui::text(ui::g.uiSemi, menuNotice, toast.x + 28.0f, toast.y + (toast.height - nm.y) * 0.5f, 15.0f,
                         ui::alpha(Color{254, 205, 211, 255}, a), 0.6f);
            }

            // --- Footer keycap hints ---
            {
                struct Hint { const char* key; const char* label; };
                const Hint hints[] = {{"MOUSE", "AIM"}, {"LMB", "BOOST"}, {"SPACE", "BOOST"}, {"WASD", "PLAYER 2"}, {"ARROWS + ENTER", "MENU"}};
                const float kh = 22.0f;
                float total = 0.0f;
                for (const Hint& h : hints) {
                    total += ui::measure(ui::g.uiSemi, h.key, kh * 0.56f, 0.5f).x + kh * 0.62f + 8.0f;
                    total += ui::measure(ui::g.uiSemi, h.label, 12.5f, 0.6f).x + 20.0f;
                }
                float hx = cx - total * 0.5f;
                const float hy = static_cast<float>(sh) - 46.0f;
                for (const Hint& h : hints) {
                    ui::keycap(hx, hy, h.key, kh);
                    hx += ui::measure(ui::g.uiSemi, h.key, kh * 0.56f, 0.5f).x + kh * 0.62f + 8.0f;
                    ui::text(ui::g.uiSemi, h.label, hx, hy + 3.0f, 12.5f, Color{203, 213, 225, 205}, 0.6f);
                    hx += ui::measure(ui::g.uiSemi, h.label, 12.5f, 0.6f).x + 20.0f;
                }
            }
        } else if (state == AppState::Lobby) {
            ui::vignette(sw, sh, 0.55f);
            DrawRectangle(0, 0, sw, sh, {8, 14, 26, 130});

            const float panelW = 760.0f;
            const float panelH = 480.0f;
            const Rectangle panel{cx - panelW * 0.5f, static_cast<float>(sh) * 0.5f - panelH * 0.5f, panelW, panelH};
            ui::panel(panel, 0.055f, 16, Color{22, 33, 58, 242}, Color{9, 15, 30, 248}, Color{255, 255, 255, 52});

            ui::textGradient(ui::g.display, "ONLINE ROOMS", panel.x + 28.0f, panel.y + 20.0f, 34.0f,
                             Color{254, 249, 195, 255}, Color{245, 158, 11, 255}, 1.2f);
            ui::text(ui::g.mono, net.host + ":" + std::to_string(net.port), panel.x + panelW - 28.0f, panel.y + 30.0f,
                     13.0f, Color{148, 163, 184, 230}, 0.6f, ui::Align::Right);
            ui::text(ui::g.uiSemi, "PICK A ROOM OR HOST YOUR OWN", panel.x + 28.0f, panel.y + 64.0f, 11.0f,
                     Color{148, 163, 184, 225}, 1.6f);
            ui::divider(panel.x + 24.0f, panel.y + 90.0f, panelW - 48.0f);

            const float blink = std::fmod(animClock, 1.0f) < 0.55f ? 1.0f : 0.0f;

            // --- Room rows ---
            const auto& rooms = net.client.rooms();
            if (rooms.empty()) {
                ui::text(ui::g.uiSemi, "LOOKING FOR ROOMS...", cx, panel.y + 190.0f, 14.0f, Color{148, 163, 184, 230},
                         1.8f, ui::Align::Center);
            }
            const float rowH = 52.0f;
            for (std::size_t i = 0; i < rooms.size() && i < 5; ++i) {
                const auto& r = rooms[i];
                const Rectangle row{panel.x + 24.0f, panel.y + 102.0f + static_cast<float>(i) * (rowH + 8.0f),
                                    panelW - 48.0f, rowH};
                const int rowId = ui::widgetId(row);
                ui::focusAdd(rowId, row);
                const bool rowFocused = ui::isFocused(rowId);
                const bool hover = !ui::gKeyboardMode && CheckCollisionPointRec(ui::mouse(), row);
                ui::reportHover(rowId, hover);
                ui::pill(row, (hover || rowFocused) ? Color{32, 47, 78, 240} : Color{14, 22, 40, 215},
                         (hover || rowFocused) ? Color{125, 211, 252, 220} : Color{255, 255, 255, 28}, 0.26f);

                ui::text(ui::g.uiBold, r.name, row.x + 16.0f, row.y + 8.0f, 17.0f, Color{226, 232, 240, 255}, 0.3f);
                char meta[96];
                std::snprintf(meta, sizeof(meta), "%u/%u PLAYERS   %u BOTS", static_cast<unsigned>(r.players),
                              static_cast<unsigned>(r.maxPlayers), static_cast<unsigned>(r.bots));
                ui::text(ui::g.uiSemi, meta, row.x + 16.0f, row.y + 31.0f, 11.0f, Color{148, 163, 184, 235}, 1.1f);

                const float rx = row.x + row.width - 100.0f;
                if (r.locked) {
                    const Vector2 lc{rx + 12.0f, row.y + row.height * 0.5f};
                    DrawRing({lc.x, lc.y - 4.0f}, 4.0f, 6.0f, 180.0f, 360.0f, 12, Color{253, 224, 71, 235});
                    DrawRectangleRounded({lc.x - 7.0f, lc.y - 4.0f, 14.0f, 11.0f}, 0.3f, 6, Color{253, 224, 71, 235});
                    ui::text(ui::g.uiSemi, "LOCKED", rx + 26.0f, row.y + 18.0f, 12.0f, Color{253, 224, 71, 235}, 1.3f);
                } else {
                    ui::pill({rx, row.y + 12.0f, 74.0f, 28.0f},
                             hover ? Color{16, 185, 129, 255} : Color{6, 78, 59, 235}, Color{167, 243, 208, 120}, 0.4f);
                    ui::text(ui::g.uiSemi, "JOIN", rx + 37.0f, row.y + 18.0f, 12.0f, Color{209, 250, 229, 255}, 1.4f,
                             ui::Align::Center);
                }

                if ((hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) || (rowFocused && ui::confirmKey())) {
                    if (r.locked) {
                        aud::play(aud::Sfx::Click);
                        lobbyView = LobbyView::Passcode;
                        lobbySelectedRoom = r.id;
                        lobbyPasscode.clear();
                        lobbyFocus = 1;
                    } else {
                        aud::play(aud::Sfx::Join);
                        net.client.joinRoom(r.id, "");
                    }
                }
            }

            // --- Footer ---
            const float by = panel.y + panelH - 74.0f;
            if (ui::button({panel.x + 24.0f, by, 210.0f, 52.0f}, "CREATE ROOM", 17.0f, greenStyle)) {
                lobbyView = LobbyView::Create;
                lobbyFocus = 0;
                lobbyPasscode.clear();
            }
            if (ui::button({panel.x + panelW - 24.0f - 130.0f, by, 130.0f, 52.0f}, "BACK", 16.0f, slateStyle)) {
                net.client.disconnect();
                net.active = false;
                state = AppState::Menu;
            }
            ui::text(ui::g.uiSemi, "LIVE LIST  ·  REFRESHES AUTOMATICALLY", panel.x + 252.0f, by + 20.0f, 10.5f,
                     Color{148, 163, 184, 190}, 1.3f);

            if (lobbyErrorTimer > 0.0f) {
                const float a = std::min(1.0f, lobbyErrorTimer);
                ui::text(ui::g.uiSemi, lobbyError, cx, panel.y - 40.0f, 15.0f, ui::alpha(Color{253, 164, 175, 255}, a),
                         1.2f, ui::Align::Center);
            }

            // --- Create-room dialog ---
            if (lobbyView == LobbyView::Create) {
                DrawRectangle(0, 0, sw, sh, {4, 8, 16, 170});
                // A modal dialog owns the keyboard: drop whatever the screen behind it registered.
                ui::gFocusThisFrame.clear();
                const Rectangle d{cx - 240.0f, static_cast<float>(sh) * 0.5f - 186.0f, 480.0f, 372.0f};
                ui::panel(d, 0.07f, 16, Color{24, 36, 62, 246}, Color{10, 16, 32, 250}, Color{255, 255, 255, 60});

                ui::textGradient(ui::g.display, "HOST A ROOM", d.x + 26.0f, d.y + 20.0f, 30.0f,
                                 Color{254, 249, 195, 255}, Color{245, 158, 11, 255}, 1.0f);
                ui::divider(d.x + 24.0f, d.y + 66.0f, d.width - 48.0f);

                ui::text(ui::g.uiSemi, "ROOM NAME", d.x + 26.0f, d.y + 80.0f, 10.5f, Color{148, 163, 184, 235}, 1.5f);
                ui::textField({d.x + 26.0f, d.y + 98.0f, d.width - 52.0f, 40.0f}, lobbyRoomName, 0, lobbyFocus, 15,
                              "My Room", blink);

                ui::text(ui::g.uiSemi, "PASSCODE  (LEAVE EMPTY FOR PUBLIC)", d.x + 26.0f, d.y + 148.0f, 10.5f,
                         Color{148, 163, 184, 235}, 1.5f);
                ui::textField({d.x + 26.0f, d.y + 166.0f, d.width - 52.0f, 40.0f}, lobbyPasscode, 1, lobbyFocus, 15,
                              "no passcode = public room", blink);

                auto stepper = [&](float sx, float sy, const char* label, int& value, int lo, int hi) {
                    ui::text(ui::g.uiSemi, label, sx, sy + 6.0f, 10.5f, Color{148, 163, 184, 235}, 1.5f);
                    if (ui::button({sx + 150.0f, sy - 2.0f, 34.0f, 34.0f}, "-", 20.0f, slateStyle)) value = std::max(lo, value - 1);
                    if (ui::button({sx + 266.0f, sy - 2.0f, 34.0f, 34.0f}, "+", 20.0f, slateStyle)) value = std::min(hi, value + 1);
                    char val[8];
                    std::snprintf(val, sizeof(val), "%d", value);
                    ui::text(ui::g.mono, val, sx + 225.0f, sy + 6.0f, 16.0f, Color{226, 232, 240, 255}, 0.4f, ui::Align::Center);
                };
                stepper(d.x + 26.0f, d.y + 226.0f, "MAX PLAYERS", lobbyMaxPlayers, 2, 32);
                stepper(d.x + 26.0f, d.y + 272.0f, "BOTS", lobbyBots, 0, 24);

                if (ui::button({d.x + 26.0f, d.y + 314.0f, 190.0f, 44.0f}, "CANCEL", 15.0f, slateStyle)) {
                    lobbyView = LobbyView::Browse;
                    lobbyFocus = -1;
                }
                if (ui::button({d.x + d.width - 26.0f - 190.0f, d.y + 314.0f, 190.0f, 44.0f}, "CREATE", 17.0f, goldStyle)) {
                    aud::play(aud::Sfx::Create);
                    net.client.createRoom(lobbyRoomName, lobbyPasscode, static_cast<std::uint8_t>(lobbyMaxPlayers),
                                          static_cast<std::uint8_t>(lobbyBots), static_cast<std::uint8_t>(currentMapIdx));
                    lobbyFocus = -1;
                }
            }

            // --- Passcode dialog ---
            if (lobbyView == LobbyView::Passcode) {
                DrawRectangle(0, 0, sw, sh, {4, 8, 16, 170});
                ui::gFocusThisFrame.clear();
                const Rectangle d{cx - 220.0f, static_cast<float>(sh) * 0.5f - 110.0f, 440.0f, 220.0f};
                ui::panel(d, 0.08f, 16, Color{24, 36, 62, 246}, Color{10, 16, 32, 250}, Color{255, 255, 255, 60});

                ui::text(ui::g.display, "PASSCODE", d.x + 26.0f, d.y + 18.0f, 28.0f, Color{253, 224, 71, 255}, 1.0f);
                ui::textField({d.x + 26.0f, d.y + 68.0f, d.width - 52.0f, 42.0f}, lobbyPasscode, 1, lobbyFocus, 15,
                              "enter passcode", blink);

                if (ui::button({d.x + 26.0f, d.y + 140.0f, 170.0f, 46.0f}, "CANCEL", 15.0f, slateStyle)) {
                    lobbyView = LobbyView::Browse;
                    lobbyFocus = -1;
                }
                if (ui::button({d.x + d.width - 26.0f - 170.0f, d.y + 140.0f, 170.0f, 46.0f}, "JOIN", 17.0f, goldStyle)) {
                    aud::play(aud::Sfx::Join);
                    net.client.joinRoom(lobbySelectedRoom, lobbyPasscode);
                    lobbyFocus = -1;
                }
            }

            // --- Waiting room (host has not started yet) ---
            if (lobbyView == LobbyView::RoomWait) {
                DrawRectangle(0, 0, sw, sh, {4, 8, 16, 195});
                const float rw = 500.0f, rh = 452.0f;
                const Rectangle d{cx - rw * 0.5f, static_cast<float>(sh) * 0.5f - rh * 0.5f, rw, rh};
                ui::panel(d, 0.065f, 16, Color{22, 33, 58, 246}, Color{9, 15, 30, 250}, Color{255, 255, 255, 56});

                const bool isOwner = (net.client.roomOwnerId() == net.client.yourId());

                ui::textGradient(ui::g.display, "WAITING ROOM", d.x + 26.0f, d.y + 18.0f, 31.0f,
                                 Color{254, 249, 195, 255}, Color{245, 158, 11, 255}, 1.0f);
                ui::text(ui::g.uiSemi, isOwner ? "YOU ARE THE HOST — START WHEN READY" : "WAITING FOR THE HOST TO START",
                         d.x + 26.0f, d.y + 60.0f, 10.5f, Color{148, 163, 184, 230}, 1.5f);
                ui::divider(d.x + 24.0f, d.y + 82.0f, rw - 48.0f);

                float ry = d.y + 94.0f;
                int shown = 0;
                for (const auto& player : net.client.roster()) {
                    if (player.bot) continue;
                    if (shown >= 6) break;
                    const Rectangle row{d.x + 26.0f, ry, rw - 52.0f, 36.0f};
                    const bool self = player.id == net.client.yourId();
                    ui::pill(row, self ? Color{30, 44, 74, 235} : Color{14, 22, 40, 210}, Color{255, 255, 255, 30}, 0.3f);
                    ui::text(ui::g.uiSemi, player.name, row.x + 12.0f, row.y + 9.0f, 14.0f,
                             self ? Color{253, 224, 71, 255} : Color{226, 232, 240, 255}, 0.3f);
                    if (self) ui::text(ui::g.mono, "YOU", row.x + 104.0f, row.y + 9.0f, 12.0f, Color{148, 163, 184, 235}, 0.6f);
                    if (isOwner && !self) {
                        if (ui::button({row.x + row.width - 80.0f, row.y + 4.0f, 72.0f, 28.0f}, "KICK", 12.0f, slateStyle)) {
                            aud::play(aud::Sfx::Back);
                            net.client.kickPlayer(player.id);
                        }
                    }
                    ry += 42.0f;
                    ++shown;
                }
                if (shown == 0) {
                    ui::text(ui::g.uiSemi, "NO PLAYERS YET", d.x + 26.0f, ry + 8.0f, 12.0f, Color{148, 163, 184, 205}, 1.4f);
                }

                if (isOwner) {
                    if (ui::button({d.x + 26.0f, d.y + rh - 116.0f, rw - 52.0f, 52.0f}, "START MATCH", 20.0f, goldStyle)) {
                        aud::play(aud::Sfx::Start);
                        net.client.startRoom();
                    }
                } else {
                    ui::text(ui::g.uiSemi, "THE HOST WILL START THE MATCH", cx, d.y + rh - 96.0f, 12.0f,
                             Color{148, 163, 184, 225}, 1.5f, ui::Align::Center);
                }
                if (ui::button({d.x + 26.0f, d.y + rh - 54.0f, rw - 52.0f, 40.0f}, "LEAVE ROOM", 14.0f, slateStyle)) {
                    aud::play(aud::Sfx::Back);
                    net.client.leaveRoom();
                    lobbyView = LobbyView::Browse;
                }
            }
        } else if (state == AppState::Playing) {
            const auto st = world.stats();
            const auto& z = world.zone();
            char buf[96];

            // --- Top-left stat cluster ---
            const Rectangle statPanel{16.0f, 16.0f, 352.0f, 58.0f};
            ui::panel(statPanel, 0.26f, 12, Color{20, 31, 55, 228}, Color{9, 15, 30, 236}, Color{255, 255, 255, 42});
            auto statCell = [&](float x, const char* label, const char* value, Color valueColor) {
                ui::text(ui::g.uiSemi, label, x, statPanel.y + 10.0f, 10.5f, Color{148, 163, 184, 235}, 1.5f);
                ui::text(ui::g.mono, value, x, statPanel.y + 24.0f, 20.0f, valueColor, 0.4f);
            };
            std::snprintf(buf, sizeof(buf), "%zu", st.aliveCount);
            statCell(statPanel.x + 16.0f, "ALIVE", buf, Color{226, 232, 240, 255});
            std::snprintf(buf, sizeof(buf), "%d", p1 ? static_cast<int>(p1->mass) : 0);
            statCell(statPanel.x + 94.0f, "MASS", buf, Color{253, 224, 71, 255});
            std::snprintf(buf, sizeof(buf), "%u", p1 ? p1->kills : 0u);
            statCell(statPanel.x + 192.0f, "KILLS", buf, Color{226, 232, 240, 255});
            std::snprintf(buf, sizeof(buf), "%d", GetFPS());
            statCell(statPanel.x + 262.0f, "FPS", buf, Color{148, 163, 184, 235});
            for (float dx : {82.0f, 178.0f, 248.0f}) {
                DrawRectangle(static_cast<int>(statPanel.x + dx), static_cast<int>(statPanel.y + 13.0f), 1, 32, Color{255, 255, 255, 26});
            }

            // --- Zone phase card ---
            const Rectangle zonePanel{16.0f, 84.0f, 352.0f, 54.0f};
            ui::panel(zonePanel, 0.30f, 12, Color{20, 31, 55, 228}, Color{9, 15, 30, 236}, Color{255, 255, 255, 42});
            const bool shrinking = z.isShrinking;
            ui::text(ui::g.uiSemi, shrinking ? "WALL CLOSING" : "SAFE ZONE", zonePanel.x + 16.0f, zonePanel.y + 9.0f, 10.5f,
                     shrinking ? Color{253, 164, 175, 255} : Color{125, 211, 252, 255}, 1.5f);
            ui::text(ui::g.uiSemi, "PHASE " + std::to_string(z.phase + 1), zonePanel.x + 146.0f, zonePanel.y + 9.0f, 10.5f,
                     Color{148, 163, 184, 225}, 1.5f);
            std::snprintf(buf, sizeof(buf), "%.1fs", std::max(0.0f, z.timer));
            ui::text(ui::g.mono, buf, zonePanel.x + zonePanel.width - 16.0f, zonePanel.y + 6.0f, 16.0f,
                     shrinking ? Color{253, 164, 175, 255} : Color{226, 232, 240, 255}, 0.4f, ui::Align::Right);
            const float pct = coil::clampValue(z.timer / std::max(0.1f, z.phaseDuration), 0.0f, 1.0f);
            ui::progressBar({zonePanel.x + 16.0f, zonePanel.y + 32.0f, zonePanel.width - 32.0f, 9.0f}, pct,
                            shrinking ? Color{251, 113, 133, 255} : Color{74, 222, 128, 255},
                            shrinking ? Color{225, 29, 72, 255} : Color{22, 163, 74, 255});

            // --- Top-right leaderboard ---
            std::vector<const coil::Snake*> ranked;
            for (const auto& s : world.snakes()) if (s.alive) ranked.push_back(&s);
            std::sort(ranked.begin(), ranked.end(), [](const auto* a, const auto* b) { return a->mass > b->mass; });
            const float lbW = 246.0f;
            const std::size_t rows = std::min<std::size_t>(5, ranked.size());
            const Rectangle lb{static_cast<float>(sw) - lbW - 16.0f, 16.0f, lbW, 44.0f + static_cast<float>(rows) * 28.0f};
            ui::panel(lb, 0.16f, 12, Color{20, 31, 55, 228}, Color{9, 15, 30, 236}, Color{255, 255, 255, 42});
            ui::text(ui::g.uiSemi, "LEADERBOARD", lb.x + 14.0f, lb.y + 12.0f, 10.5f, Color{148, 163, 184, 235}, 1.6f);
            ui::text(ui::g.uiSemi, theme.name, lb.x + lb.width - 14.0f, lb.y + 12.0f, 10.5f, Color{148, 163, 184, 195}, 0.8f, ui::Align::Right);
            ui::divider(lb.x + 12.0f, lb.y + 31.0f, lb.width - 24.0f);
            for (std::size_t i = 0; i < rows; ++i) {
                const auto* s = ranked[i];
                const float ry = lb.y + 38.0f + static_cast<float>(i) * 28.0f;
                const bool isSelf = (s->id == p1Id);
                if (isSelf) {
                    DrawRectangleRounded({lb.x + 8.0f, ry - 2.0f, lb.width - 16.0f, 26.0f}, 0.35f, 8, Color{253, 224, 71, 26});
                }
                const Color rankCol = i == 0 ? Color{253, 224, 71, 255}
                                   : i == 1 ? Color{203, 213, 225, 255}
                                   : i == 2 ? Color{251, 146, 60, 255}
                                            : Color{148, 163, 184, 255};
                std::snprintf(buf, sizeof(buf), "%zu", i + 1);
                ui::text(ui::g.mono, buf, lb.x + 16.0f, ry + 3.0f, 14.0f, rankCol, 0.4f);
                DrawCircleV({lb.x + 40.0f, ry + 11.0f}, 5.0f, kSkins[s->skinIndex % kSkins.size()].head);
                // clip long names so they never run into the mass column
                std::string nm = s->name;
                const float maxName = lb.width - 52.0f - 62.0f;
                while (!nm.empty() && ui::measure(ui::g.ui, nm, 15.0f, 0.3f).x > maxName) nm.pop_back();
                ui::text(ui::g.ui, nm, lb.x + 52.0f, ry + 2.0f, 15.0f,
                         isSelf ? Color{253, 224, 71, 255} : (s->isBot ? Color{226, 232, 240, 255} : Color{125, 211, 252, 255}), 0.3f);
                std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(s->mass));
                ui::text(ui::g.mono, buf, lb.x + lb.width - 16.0f, ry + 3.0f, 14.0f, Color{253, 224, 71, 255}, 0.4f, ui::Align::Right);
            }

            // --- Kill feed ---
            for (std::size_t i = 0; i < killFeed.size(); ++i) {
                const float a = std::min(1.0f, killFeed[i].life / 0.8f);
                const Vector2 tm = ui::measure(ui::g.ui, killFeed[i].text, 13.0f, 0.3f);
                const float ky = static_cast<float>(sh) - 186.0f - static_cast<float>(i) * 32.0f;
                const Rectangle pillR{static_cast<float>(sw) - 16.0f - (tm.x + 34.0f), ky, tm.x + 34.0f, 26.0f};
                ui::pill(pillR, ui::alpha(Color{14, 21, 38, 220}, a), ui::alpha(Color{255, 255, 255, 44}, a));
                DrawRectangleRounded({pillR.x + 7.0f, pillR.y + 6.0f, 4.0f, 14.0f}, 1.0f, 4, ui::alpha(killFeed[i].accent, a));
                ui::text(ui::g.ui, killFeed[i].text, pillR.x + 17.0f, pillR.y + 5.0f, 13.0f,
                         ui::alpha(Color{226, 232, 240, 255}, a), 0.3f);
            }

            drawMinimap(theme, world, sh);

            // --- Zone banner ---
            if (zoneBannerTimer > 0.0f) {
                const float a = std::clamp(std::min(zoneBannerTimer, 0.5f) / 0.5f, 0.0f, 1.0f);
                const float bw = 430.0f;
                const Rectangle br{cx - bw * 0.5f, static_cast<float>(sh) * 0.155f, bw, 64.0f};
                ui::pill(br, ui::alpha(Color{88, 20, 32, 220}, a), ui::alpha(Color{251, 113, 133, 140}, a), 0.4f);
                ui::text(ui::g.display, "ZONE CLOSING", cx, br.y + 13.0f, 26.0f, ui::alpha(Color{254, 205, 211, 255}, a), 1.6f, ui::Align::Center);
            }

            // --- Online badge / connecting state ---
            if (onlineMode) {
                const bool connecting = !net.hadFirstSnapshot;
                const double rttMs = net.client.rttMs();
                const bool haveRtt = rttMs > 0.0;
                std::string badge = connecting ? std::string("CONNECTING...") : std::string("ONLINE");
                // Show the measured round trip next to the state so a bad link is visible
                // while playing instead of being felt as "the mouse is heavy".
                if (!connecting && haveRtt) {
                    badge += "\xC2\xB7 ";
                    badge += std::to_string(static_cast<int>(rttMs + 0.5));
                    badge += " MS";
                }
                // Green under 90 ms, amber up to 180, red beyond - the same bands the
                // prediction and interpolation buffers are sized against.
                const bool laggy = !connecting && haveRtt && rttMs > 90.0;
                const bool awful = !connecting && haveRtt && rttMs > 180.0;
                const Color face = connecting   ? Color{120, 53, 15, 215}
                                 : awful        ? Color{127, 29, 29, 220}
                                 : laggy        ? Color{120, 53, 15, 220}
                                                : Color{6, 78, 59, 220};
                const Color edge = connecting   ? Color{253, 230, 138, 110}
                                 : awful        ? Color{252, 165, 165, 110}
                                 : laggy        ? Color{253, 230, 138, 110}
                                                : Color{167, 243, 208, 110};
                const Color ink  = connecting   ? Color{253, 230, 138, 255}
                                 : awful        ? Color{254, 202, 202, 255}
                                 : laggy        ? Color{253, 230, 138, 255}
                                                : Color{167, 243, 208, 255};
                const Vector2 bm = ui::measure(ui::g.uiSemi, badge, 13.0f, 1.5f);
                const float bw = bm.x + 46.0f;
                const Rectangle br{cx - bw * 0.5f, 16.0f, bw, 32.0f};
                ui::pill(br, face, edge);
                DrawCircleV({br.x + 17.0f, br.y + 16.0f}, 4.0f, ink);
                ui::text(ui::g.uiSemi, badge, br.x + 29.0f, br.y + (br.height - bm.y) * 0.5f, 13.0f, ink, 1.5f);

                if (connecting) {
                    ui::textOutlined(ui::g.display, "CONNECTING TO SERVER", cx, static_cast<float>(sh) * 0.5f, 26.0f,
                                     Color{253, 224, 71, 255}, Color{16, 24, 40, 255}, 3.0f, ui::Align::Center, 1.0f);
                }
            }
        } else if (state == AppState::Paused && modal == Modal::None) {
            ui::vignette(sw, sh, 0.7f);
            DrawRectangle(0, 0, sw, sh, {7, 12, 22, 140});

            const float pw = 400.0f, ph = 438.0f;
            const Rectangle p{cx - pw * 0.5f, static_cast<float>(sh) * 0.5f - ph * 0.5f, pw, ph};
            ui::panel(p, 0.08f, 16, Color{22, 33, 58, 240}, Color{9, 15, 30, 246}, Color{255, 255, 255, 52});

            ui::textGradient(ui::g.display, "PAUSED", cx, p.y + 26.0f, 50.0f, Color{226, 232, 240, 255},
                             Color{148, 163, 184, 255}, 1.5f, ui::Align::Center);
            ui::text(ui::g.uiSemi, "MATCH PAUSED", cx, p.y + 88.0f, 11.0f, Color{148, 163, 184, 235}, 2.6f, ui::Align::Center);
            ui::divider(p.x + 28.0f, p.y + 112.0f, pw - 56.0f);

            // Controls sheet
            {
                struct Row { const char* keys; const char* label; };
                const Row rowsList[] = {{"MOUSE", "STEER"}, {"LMB", "BOOST"}, {"SPACE", "BOOST"}, {"WASD", "PLAYER 2"}};
                float ry = p.y + 128.0f;
                for (const Row& row : rowsList) {
                    ui::text(ui::g.uiSemi, row.keys, p.x + 34.0f, ry + 3.0f, 12.5f, Color{125, 211, 252, 255}, 1.6f);
                    ui::text(ui::g.uiSemi, row.label, p.x + pw - 34.0f, ry + 3.0f, 12.5f, Color{203, 213, 225, 220}, 1.2f, ui::Align::Right);
                    ry += 23.0f;
                }
            }

            if (ui::button({p.x + 28.0f, p.y + 238.0f, pw - 56.0f, 54.0f}, "RESUME", 22.0f, goldStyle)) {
                state = AppState::Playing;
            }
            if (ui::button({p.x + 28.0f, p.y + 304.0f, pw - 56.0f, 46.0f}, "SOUND + SETTINGS", 16.0f, greenStyle)) {
                modal = Modal::Settings;
                nameFieldFocus = -1;
                nameDraft = playerName;
                nameError.clear();
            }
            if (ui::button({p.x + 28.0f, p.y + 362.0f, pw - 56.0f, 46.0f}, "MAIN MENU", 17.0f, slateStyle)) {
                initShowcaseMenu();
            }
        } else if (state == AppState::GameOver) {
            ui::vignette(sw, sh, 0.65f);
            DrawRectangle(0, 0, sw, sh, {7, 12, 22, 120});

            const float cw = 440.0f, ch = 400.0f;
            const Rectangle card{cx - cw * 0.5f, static_cast<float>(sh) * 0.5f - ch * 0.5f, cw, ch};
            ui::panel(card, 0.07f, 16, Color{22, 33, 58, 244}, Color{9, 15, 30, 248}, Color{255, 255, 255, 56});

            // Title ribbon
            const std::string headline = wonMatch ? "VICTORY ROYALE!" : "ELIMINATED";
            const Color top = wonMatch ? Color{254, 249, 195, 255} : Color{254, 205, 211, 255};
            const Color bot = wonMatch ? Color{234, 158, 8, 255} : Color{225, 29, 72, 255};
            const float hs = wonMatch ? 40.0f : 44.0f;
            ui::textOutlined(ui::g.display, headline, cx, card.y + 26.0f, hs, bot, Color{12, 18, 32, 255}, 4.0f, ui::Align::Center, 1.2f);
            ui::textGradient(ui::g.display, headline, cx, card.y + 26.0f, hs, top, bot, 1.2f, ui::Align::Center);

            const std::string sub = wonMatch ? "LAST SNAKE STANDING" : "REST IN COILS";
            ui::text(ui::g.uiSemi, sub, cx, card.y + 86.0f, 11.0f, Color{148, 163, 184, 235}, 2.6f, ui::Align::Center);
            ui::divider(card.x + 30.0f, card.y + 112.0f, cw - 60.0f);

            // Stat tiles
            {
                struct Tile { const char* label; std::string value; Color tint; };
                char b1[32], b2[32];
                std::snprintf(b1, sizeof(b1), "#%u", finalPlace);
                std::snprintf(b2, sizeof(b2), "%d", static_cast<int>(finalPeakMass));
                const Tile tiles[] = {{"RANK", b1, wonMatch ? Color{253, 224, 71, 255} : Color{226, 232, 240, 255}},
                                      {"PEAK MASS", b2, Color{226, 232, 240, 255}},
                                      {"KILLS", std::to_string(finalKills), Color{226, 232, 240, 255}}};
                const float tw = (cw - 60.0f - 24.0f) / 3.0f;
                for (int i = 0; i < 3; ++i) {
                    const Rectangle tile{card.x + 30.0f + static_cast<float>(i) * (tw + 12.0f), card.y + 128.0f, tw, 74.0f};
                    ui::pill(tile, Color{12, 20, 38, 200}, Color{255, 255, 255, 34}, 0.28f);
                    const Vector2 tm = ui::measure(ui::g.uiSemi, tiles[i].label, 10.0f, 1.4f);
                    ui::text(ui::g.uiSemi, tiles[i].label, tile.x + tw * 0.5f, tile.y + 13.0f, 10.0f, Color{148, 163, 184, 230}, 1.4f, ui::Align::Center);
                    ui::text(ui::g.mono, tiles[i].value, tile.x + tw * 0.5f, tile.y + 33.0f, 26.0f, tiles[i].tint, 0.5f, ui::Align::Center);
                    (void)tm;
                }
            }

            if (ui::button({card.x + 30.0f, card.y + 222.0f, cw - 60.0f, 56.0f},
                           onlineMode ? "REQUEUE ONLINE" : "PLAY AGAIN", 24.0f, goldStyle)) {
                if (onlineMode) startOnlineMatch();
                else startMatch(true);
            }
            if (ui::button({card.x + 30.0f, card.y + 292.0f, cw - 60.0f, 46.0f}, "MAIN MENU", 17.0f, slateStyle)) {
                initShowcaseMenu();
            }
            ui::text(ui::g.mono, "NEAR MISSES  " + std::to_string(finalNearMisses), cx, card.y + 356.0f, 12.0f,
                     Color{148, 163, 184, 215}, 0.8f, ui::Align::Center);
        }

        // --- Modal overlays: welcome / rename popup and the settings sheet ---
        if (modal != Modal::None) {
            ui::vignette(sw, sh, 0.66f);
            DrawRectangle(0, 0, sw, sh, {6, 11, 22, 176});
            const float caretBlink = std::fmod(animClock, 1.0f) < 0.55f ? 1.0f : 0.0f;
            const SkinPalette& sp = kSkins[selectedSkinIdx % kSkins.size()];

            if (modal == Modal::Name) {
                const float mw = 540.0f, mh = 338.0f;
                const Rectangle m{cx - mw * 0.5f, static_cast<float>(sh) * 0.5f - mh * 0.5f, mw, mh};
                ui::panel(m, 0.09f, 16, Color{24, 35, 62, 250}, Color{10, 16, 32, 252}, Color{125, 211, 252, 92});

                // Snake avatar so the popup reads as "this is you".
                const Vector2 av{cx, m.y + 50.0f};
                DrawCircleV(av, 30.0f, Color{125, 211, 252, 34});
                DrawCircleV(av, 24.0f, sp.outline);
                DrawCircleV(av, 20.0f, sp.head);
                DrawCircleV({av.x - 7.0f, av.y - 6.0f}, 6.0f, Color{255, 255, 255, 150});
                DrawCircleV({av.x - 9.0f, av.y - 3.0f}, 3.2f, Color{28, 25, 23, 235});
                DrawCircleV({av.x + 7.0f, av.y - 3.0f}, 3.2f, Color{28, 25, 23, 235});

                const char* headline = firstRunName ? "WHAT'S YOUR NAME?" : "RENAME YOUR SNAKE";
                ui::textOutlined(ui::g.display, headline, cx, m.y + 88.0f, 30.0f, Color{253, 224, 71, 255},
                                 Color{12, 18, 32, 255}, 3.4f, ui::Align::Center, 1.0f);
                ui::textGradient(ui::g.display, headline, cx, m.y + 88.0f, 30.0f, Color{254, 249, 195, 255},
                                 Color{245, 158, 11, 255}, 1.0f, ui::Align::Center);
                ui::text(ui::g.uiSemi, "OTHER PLAYERS SEE THIS IN THE LOBBY AND THE KILL FEED", cx, m.y + 126.0f,
                         10.5f, Color{148, 163, 184, 235}, 1.5f, ui::Align::Center);

                ui::text(ui::g.uiSemi, "SNAKE NAME", m.x + 42.0f, m.y + 158.0f, 10.5f, Color{148, 163, 184, 240}, 1.9f);
                char countBuf[16];
                std::snprintf(countBuf, sizeof(countBuf), "%d/14", static_cast<int>(nameDraft.size()));
                ui::text(ui::g.mono, countBuf, m.x + mw - 42.0f, m.y + 158.0f, 10.5f, Color{100, 116, 139, 235}, 0.6f,
                         ui::Align::Right);

                const Rectangle field{m.x + 42.0f, m.y + 180.0f, mw - 84.0f, 54.0f};
                ui::textField(field, nameDraft, 1001, nameFieldFocus, 14, "type a name...", caretBlink);
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                    if (acceptName()) modal = Modal::None;
                }

                if (!nameError.empty()) {
                    ui::text(ui::g.uiSemi, nameError, m.x + 42.0f, m.y + 242.0f, 11.0f, Color{251, 113, 133, 255}, 1.4f);
                } else if (firstRunName) {
                    ui::text(ui::g.uiSemi, "YOU CAN CHANGE IT ANY TIME - CLICK YOUR NAME TOP RIGHT", m.x + 42.0f,
                             m.y + 242.0f, 10.0f, Color{100, 116, 139, 240}, 1.2f);
                }

                const float by = m.y + 268.0f;
                if (firstRunName) {
                    if (ui::button({m.x + 42.0f, by, mw - 84.0f, 50.0f}, "LET'S GO", 24.0f, goldStyle, true, &ui::g.display)) {
                        if (acceptName()) modal = Modal::None;
                    }
                } else {
                    const float half = (mw - 84.0f - 12.0f) * 0.5f;
                    if (ui::button({m.x + 42.0f, by, half, 50.0f}, "CANCEL", 17.0f, slateStyle)) {
                        nameDraft = playerName;
                        nameError.clear();
                        aud::play(aud::Sfx::Back);
                        modal = Modal::None;
                    }
                    if (ui::button({m.x + 42.0f + half + 12.0f, by, half, 50.0f}, "SAVE NAME", 17.0f, goldStyle)) {
                        if (acceptName()) modal = Modal::None;
                    }
                }
            } else if (modal == Modal::Settings) {
                const float mw = 560.0f, mh = 476.0f;
                const Rectangle m{cx - mw * 0.5f, static_cast<float>(sh) * 0.5f - mh * 0.5f, mw, mh};
                ui::panel(m, 0.07f, 16, Color{24, 35, 62, 250}, Color{10, 16, 32, 252}, Color{255, 255, 255, 56});

                ui::textGradient(ui::g.display, "SETTINGS", m.x + 34.0f, m.y + 22.0f, 34.0f,
                                 Color{254, 249, 195, 255}, Color{245, 158, 11, 255}, 1.2f);
                ui::text(ui::g.uiSemi, "SOUND + PROFILE", m.x + mw - 34.0f, m.y + 34.0f, 10.5f, Color{148, 163, 184, 230},
                         1.6f, ui::Align::Right);
                ui::divider(m.x + 28.0f, m.y + 72.0f, mw - 56.0f);

                // --- Sound ---
                ui::text(ui::g.uiSemi, "SOUND", m.x + 34.0f, m.y + 88.0f, 10.5f, Color{148, 163, 184, 240}, 2.0f);
                {
                    const float sx = m.x + 34.0f, sw2 = mw - 68.0f;
                    auto rowLabel = [&](const char* label, float value, float y) {
                        ui::text(ui::g.uiSemi, label, sx, y, 11.5f, Color{203, 213, 225, 240}, 1.4f);
                        char pct[16];
                        std::snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(value * 100.0f + 0.5f));
                        ui::text(ui::g.mono, pct, sx + sw2, y, 11.5f, Color{125, 211, 252, 240}, 0.6f, ui::Align::Right);
                    };

                    /**/
                    float music = aud::bank().musicVolume;
                    rowLabel("MUSIC", music, m.y + 112.0f);
                    if (ui::slider({sx, m.y + 132.0f, sw2, 22.0f}, music, 2001)) {
                        aud::setVolume(aud::bank().sfxVolume, music);
                    }

                    float sfx = aud::bank().sfxVolume;
                    rowLabel("SOUND EFFECTS", sfx, m.y + 168.0f);
                    if (ui::slider({sx, m.y + 188.0f, sw2, 22.0f}, sfx, 2002)) {
                        aud::setVolume(sfx, aud::bank().musicVolume);
                        sliderBlipTimer -= rawDt;
                        if (sliderBlipTimer <= 0.0f) {
                            aud::play(aud::Sfx::Hover);
                            sliderBlipTimer = 0.11f;
                        }
                    }

                    // Mute + screen shake switches.
                    const float ty = m.y + 232.0f;
                    const float colW = (sw2 - 16.0f) * 0.5f;
                    ui::text(ui::g.uiSemi, "MUTE", sx, ty, 11.5f, Color{203, 213, 225, 240}, 1.4f);
                    bool muteOn = aud::muted();
                    if (ui::toggle({sx, ty + 20.0f, 78.0f, 34.0f}, muteOn, 2003)) {
                        if (muteOn != aud::muted()) aud::toggleMute();
                        saveProfile();
                    }
                    ui::text(ui::g.uiSemi, "SCREEN SHAKE", sx + colW + 16.0f, ty, 11.5f, Color{203, 213, 225, 240}, 1.4f);
                    bool shakeOn = prof.shake;
                    if (ui::toggle({sx + colW + 16.0f, ty + 20.0f, 78.0f, 34.0f}, shakeOn, 2004)) {
                        prof.shake = shakeOn;
                        saveProfile();
                    }
                }

                // --- Profile ---
                ui::divider(m.x + 28.0f, m.y + 300.0f, mw - 56.0f);
                ui::text(ui::g.uiSemi, "YOUR NAME", m.x + 34.0f, m.y + 312.0f, 10.5f, Color{148, 163, 184, 240}, 2.0f);
                {
                    const Rectangle field{m.x + 34.0f, m.y + 334.0f, mw - 68.0f - 124.0f, 46.0f};
                    ui::textField(field, nameDraft, 1001, nameFieldFocus, 14, "type a name...", caretBlink);
                    const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
                    if (ui::button({field.x + field.width + 10.0f, field.y, 114.0f, 46.0f}, "SAVE", 15.0f, greenStyle) ||
                        (enter && nameFieldFocus == 1001)) {
                        if (acceptName()) {
                            nameDraft = playerName;
                            nameError.clear();
                        }
                    }
                    if (!nameError.empty()) {
                        ui::text(ui::g.uiSemi, nameError, m.x + 34.0f, m.y + 386.0f, 10.5f, Color{251, 113, 133, 255}, 1.2f);
                    }
                }

                if (ui::button({m.x + 34.0f, m.y + 408.0f, mw - 68.0f, 48.0f}, "DONE", 20.0f, goldStyle) ||
                    IsKeyPressed(KEY_ESCAPE)) {
                    saveProfile();
                    modal = Modal::None;
                    aud::play(aud::Sfx::Back);
                }
            }
        }

        ui::focusEndFrame();
        }
        rlPopMatrix();
        EndDrawing();
    }

    saveProfile();
    ui::unloadFonts();
    aud::shutdown();
    CloseWindow();
    return 0;
}
