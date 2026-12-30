// made by Tangsang rai
// SNAKE ROYALE — app icon generator.
//
//   make_icon <out-icon.png> <out-raw-256.bin>
//
// Renders the icon with the game's OWN snake art (src/client/snake_art.hpp), so the
// icon shows the real in-game snakes — same skins, same eyes, same segment rings —
// instead of an unrelated drawing. tools/make_icon.py packs the result into icon.ico.
#include "../src/client/snake_art.hpp"

#include "raylib.h"

#include <cmath>
#include <cstdio>

namespace {

constexpr int kSize = 1024;
constexpr float kPi = 3.14159265358979323846f;

// A snake laid out along a circle: the head leads at headDeg and the body trails
// clockwise behind it, exactly like a snake that has curled up into a ring.
coil::Snake ringSnake(std::uint8_t skin, unsigned id, float ringR, float headDeg, float spanDeg,
                      int count, float segRadius, Vector2 center) {
    coil::Snake s;
    s.id = id;
    s.name = "Snake";
    s.skinIndex = skin;
    s.radius = segRadius;
    s.isBot = true;
    s.mass = 520.0f;
    s.alive = true;

    const float step = spanDeg * (kPi / 180.0f) / static_cast<float>(std::max(1, count - 1));
    const float head = headDeg * (kPi / 180.0f);
    for (int k = 0; k < count; ++k) {
        const float a = head - step * static_cast<float>(k);
        s.segments.push_back({center.x + std::cos(a) * ringR, center.y + std::sin(a) * ringR});
    }
    s.head = s.segments.front();
    s.angle = head + kPi * 0.5f; // clockwise tangent
    s.targetAngle = s.angle;
    return s;
}

void orb(Vector2 pos, float r, Color c) {
    DrawCircleV({pos.x, pos.y + r * 0.35f}, r, Color{0, 0, 0, 46});
    DrawCircleV(pos, r, c);
    DrawCircleV({pos.x - r * 0.28f, pos.y - r * 0.3f}, r * 0.34f, Color{255, 255, 255, 150});
}

void drawnStar(Vector2 pos, float r, int points, float rot, Color fill, Color edge) {
    for (int i = 0; i < points * 2; ++i) {
        const float a0 = rot + (static_cast<float>(i) / (points * 2)) * 2.0f * kPi;
        const float a1 = rot + (static_cast<float>(i + 1) / (points * 2)) * 2.0f * kPi;
        const float r0 = (i % 2 == 0) ? r : r * 0.46f;
        const float r1 = (i % 2 == 0) ? r * 0.46f : r;
        DrawTriangle(pos, {pos.x + std::cos(a0) * r0, pos.y + std::sin(a0) * r0},
                     {pos.x + std::cos(a1) * r1, pos.y + std::sin(a1) * r1}, fill);
        DrawTriangle(pos, {pos.x + std::cos(a1) * r1, pos.y + std::sin(a1) * r1},
                     {pos.x + std::cos(a0) * r0, pos.y + std::sin(a0) * r0}, fill);
    }
    (void)edge;
}

void drawIcon() {
    const Vector2 c{kSize * 0.5f, kSize * 0.5f};
    ClearBackground(Color{0, 0, 0, 0});

    // Deep navy backdrop with a warm glow behind the snake ring.
    DrawRectangleGradientV(0, 0, kSize, kSize, Color{20, 32, 56, 255}, Color{7, 12, 24, 255});
    for (int i = 0; i < 26; ++i) {
        const float t = static_cast<float>(i) / 25.0f;
        DrawCircleV(c, 620.0f - 330.0f * t, Color{253, 200, 110, static_cast<unsigned char>(3.0f + 4.0f * t)});
    }

    // Safe-zone ring (the gold circle from the HUD) + dashed outer ring.
    DrawRing(c, 438.0f, 452.0f, 0.0f, 360.0f, 96, Color{253, 224, 71, 60});
    for (int i = 0; i < 34; ++i) {
        const float a = (static_cast<float>(i) / 34.0f) * 2.0f * kPi;
        const Vector2 p{c.x + std::cos(a) * 470.0f, c.y + std::sin(a) * 470.0f};
        DrawCircleV(p, 8.0f, Color{253, 224, 71, 130});
    }

    // Orbs scattered inside the zone.
    const Color orbCols[] = {{251, 113, 133, 255}, {251, 191, 36, 255}, {74, 222, 128, 255},
                             {56, 189, 248, 255}, {192, 132, 252, 255}, {251, 146, 60, 255}};
    orb({176.0f, 236.0f}, 26.0f, orbCols[3]);
    orb({846.0f, 268.0f}, 22.0f, orbCols[0]);
    orb({250.0f, 806.0f}, 22.0f, orbCols[2]);
    orb({812.0f, 742.0f}, 26.0f, orbCols[1]);
    orb({126.0f, 560.0f}, 18.0f, orbCols[4]);
    orb({900.0f, 540.0f}, 19.0f, orbCols[5]);

    // Rival snake (Berry Rush) sneaking in from the bottom-left, behind the hero.
    const coil::Snake rival = ringSnake(1, 2, 372.0f, 158.0f, 96.0f, 15, 34.0f, c);
    art::drawCartoonSnake(rival, 0.0f, false, -1e6f, 1e6f, -1e6f, 1e6f);

    // Hero snake (Kiwi Snap) — the chunky ring that frames the whole icon.
    const coil::Snake hero = ringSnake(2, 1, 232.0f, -96.0f, 330.0f, 30, 47.0f, c);
    art::drawCartoonSnake(hero, 0.35f, false, -1e6f, 1e6f, -1e6f, 1e6f);

    // The star core the snakes are fighting over.
    DrawCircleV(c, 168.0f, Color{251, 191, 36, 46});
    DrawCircleV(c, 124.0f, Color{253, 224, 71, 62});
    drawnStar(c, 98.0f, 5, -kPi * 0.5f, Color{253, 224, 71, 255}, Color{180, 83, 9, 255});
    DrawCircleV({c.x - 20.0f, c.y - 24.0f}, 22.0f, Color{255, 255, 255, 175});
}

// Rounds the outer corners to transparency so the icon floats like a modern app tile.
unsigned char cornerCoverage(float x, float y, float size, float radius) {
    const float half = size * 0.5f;
    const float dx = std::fabs(x - half) - (half - radius);
    const float dy = std::fabs(y - half) - (half - radius);
    const float ax = std::fmax(dx, 0.0f);
    const float ay = std::fmax(dy, 0.0f);
    const float dist = std::sqrt(ax * ax + ay * ay) + std::fmin(std::fmax(dx, dy), 0.0f) - radius;
    return static_cast<unsigned char>(std::fmin(1.0f, std::fmax(0.0f, 0.5f - dist)) * 255.0f);
}

void roundCorners(Image& image) {
    const float radius = static_cast<float>(image.width) * 0.215f;
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            const unsigned char cov = cornerCoverage(static_cast<float>(x) + 0.5f,
                                                     static_cast<float>(y) + 0.5f,
                                                     static_cast<float>(image.width), radius);
            Color* px = static_cast<Color*>(image.data) + (y * image.width + x);
            px->a = static_cast<unsigned char>(px->a * cov / 255);
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    const char* outPng = (argc > 1) ? argv[1] : "assets/icon.png";
    const char* outRaw = (argc > 2) ? argv[2] : ".build/icon_256.raw";

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(kSize, kSize, "icon");
    RenderTexture2D rt = LoadRenderTexture(kSize, kSize);
    BeginTextureMode(rt);
    drawIcon();
    EndTextureMode();

    Image img = LoadImageFromTexture(rt.texture);
    ImageFlipVertical(&img);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    roundCorners(img);

    Image big = ImageCopy(img);
    while (big.width > 512) ImageResize(&big, big.width / 2, big.height / 2);
    roundCorners(big);
    ExportImage(big, outPng);

    Image small = ImageCopy(img);
    while (small.width > 256) ImageResize(&small, small.width / 2, small.height / 2);
    roundCorners(small);
    if (FILE* f = std::fopen(outRaw, "wb")) {
        std::fwrite(small.data, 1, static_cast<std::size_t>(256 * 256 * 4), f);
        std::fclose(f);
    }
    std::printf("wrote %s (%dx%d) and %s\n", outPng, big.width, big.height, outRaw);

    UnloadImage(small);
    UnloadImage(big);
    UnloadImage(img);
    UnloadRenderTexture(rt);
    CloseWindow();
    return 0;
}
