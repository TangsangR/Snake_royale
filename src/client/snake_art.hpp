// made by Tangsang rai
// SNAKE ROYALE — the in-game snake artwork, shared by the game and the icon generator.
// Anything that draws a snake lives here so the app icon is made from the exact same art.
#pragma once

#include "coil/core/Math.hpp"
#include "coil/sim/Snake.hpp"
#include "raylib.h"
#include "ui.hpp"

#include <array>
#include <numbers>
#include <cmath>
#include <string>

namespace art {

inline constexpr float kPi = std::numbers::pi_v<float>;

struct SkinPalette {
    const char* name;
    Color head;
    Color body;
    Color belly;
    Color outline;
    Color cheek;
};

constexpr std::array<SkinPalette, 7> kSkins{{
    {"Aqua Pop",   {56, 189, 248, 255},  {2, 132, 199, 255},  {186, 230, 253, 255}, {8, 47, 73, 255},  {251, 113, 133, 175}},
    {"Berry Rush", {251, 113, 133, 255}, {225, 29, 72, 255},  {254, 205, 211, 255}, {76, 5, 25, 255},  {253, 224, 71, 175}},
    {"Kiwi Snap",  {74, 222, 128, 255},  {22, 163, 74, 255},  {220, 252, 231, 255}, {5, 46, 22, 255},  {251, 113, 133, 175}},
    {"Mango Pop",  {251, 191, 36, 255},  {217, 119, 6, 255},  {254, 243, 199, 255}, {69, 26, 3, 255},  {251, 113, 133, 175}},
    {"Grape Fizz", {192, 132, 252, 255}, {126, 34, 206, 255}, {243, 232, 255, 255}, {46, 16, 101, 255},{253, 164, 175, 175}},
    {"Mint Gem",   {45, 212, 191, 255},  {13, 148, 136, 255}, {204, 251, 241, 255}, {4, 47, 46, 255},  {251, 191, 36, 175}},
    {"Peach Boom", {251, 146, 60, 255},  {234, 88, 12, 255},  {255, 237, 213, 255}, {67, 20, 7, 255},  {253, 164, 175, 175}},
}};

constexpr std::array<Color, 7> kOrbColors{{
    {251, 113, 133, 255}, {251, 191, 36, 255}, {74, 222, 128, 255},
    {56, 189, 248, 255},  {192, 132, 252, 255},{251, 146, 60, 255},
    {45, 212, 191, 255}
}};

void drawCartoonSnake(const coil::Snake& s, float animClock, bool showName, float minX, float maxX, float minY, float maxY) {
    const SkinPalette& skin = kSkins[s.skinIndex % kSkins.size()];
    const float r = s.radius;
    const std::size_t n = s.segments.size();

    // 1. Grounded drop shadow
    const Color shadowCol{0, 0, 0, 56};
    for (std::size_t k = n; k-- > 0; ) {
        if (k % 2 != 0) continue;
        const auto& pt = s.segments[k];
        if (pt.x < minX || pt.x > maxX || pt.y < minY || pt.y > maxY) continue;
        DrawCircleV({pt.x + 5.0f, pt.y + 7.0f}, r * 0.96f, shadowCol);
    }
    DrawCircleV({s.head.x + 5.0f, s.head.y + 7.0f}, r * 1.12f, shadowCol);

    // 2. Boost / Slingshot glow aura
    if (s.boosting || s.slingshotTimer > 0.0f) {
        const Color aura = (s.slingshotTimer > 0.0f) ? Color{253, 224, 71, 110} : Color{255, 255, 255, 85};
        for (std::size_t k = n; k-- > 0; ) {
            if (k % 2 != 0) continue;
            const auto& pt = s.segments[k];
            DrawCircleV({pt.x, pt.y}, r * 1.48f, aura);
        }
        DrawCircleV({s.head.x, s.head.y}, r * 1.56f, aura);
    }

    // 3. Thick dark cartoon silhouette outline
    for (std::size_t k = n; k-- > 0; ) {
        const auto& pt = s.segments[k];
        if (pt.x < minX || pt.x > maxX || pt.y < minY || pt.y > maxY) continue;
        const float taper = (k + 8 > n) ? (static_cast<float>(n - k) / 8.0f) : 1.0f;
        const float sr = r * (0.7f + 0.3f * taper);
        DrawCircleV({pt.x, pt.y}, sr + 4.0f, skin.outline);
    }
    DrawCircleV({s.head.x, s.head.y}, r * 1.12f + 4.0f, skin.outline);

    // 4. Inner vibrant segments, belly stripes, glossy shine
    for (std::size_t k = n; k-- > 0; ) {
        const auto& pt = s.segments[k];
        if (pt.x < minX || pt.x > maxX || pt.y < minY || pt.y > maxY) continue;
        const float taper = (k + 8 > n) ? (static_cast<float>(n - k) / 8.0f) : 1.0f;
        const float sr = r * (0.7f + 0.3f * taper);
        DrawCircleV({pt.x, pt.y}, sr, (k % 3 == 0) ? skin.body : skin.head);
        if (k % 4 == 1) {
            DrawCircleV({pt.x, pt.y}, sr * 0.42f, skin.belly);
        }
        DrawCircleV({pt.x - sr * 0.25f, pt.y - sr * 0.28f}, sr * 0.26f, {255, 255, 255, 72});
    }

    // 5. Flickering forked tongue
    const bool showTongue = s.boosting || std::sin(animClock * 6.5f + static_cast<float>(s.id) * 1.7f) > 0.72f;
    if (showTongue) {
        const float tl = r * (s.boosting ? 1.85f : 1.55f);
        const Vector2 base{s.head.x + std::cos(s.angle) * r * 0.9f, s.head.y + std::sin(s.angle) * r * 0.9f};
        const Vector2 tip{s.head.x + std::cos(s.angle) * tl, s.head.y + std::sin(s.angle) * tl};
        const float thick = std::max(2.5f, r * 0.16f);
        DrawLineEx(base, tip, thick, {239, 68, 68, 255});
        DrawLineEx(tip, {tip.x + std::cos(s.angle + 0.5f) * 6.5f, tip.y + std::sin(s.angle + 0.5f) * 6.5f}, thick * 0.85f, {239, 68, 68, 255});
        DrawLineEx(tip, {tip.x + std::cos(s.angle - 0.5f) * 6.5f, tip.y + std::sin(s.angle - 0.5f) * 6.5f}, thick * 0.85f, {239, 68, 68, 255});
    }

    // 6. Plump glossy cartoon head
    DrawCircleV({s.head.x, s.head.y}, r * 1.12f, skin.head);
    DrawCircleV({s.head.x + std::cos(s.angle - 0.65f) * r * 0.42f, s.head.y + std::sin(s.angle - 0.65f) * r * 0.42f}, r * 0.34f, {255, 255, 255, 110});

    // Rosy cheeks
    const float cheekFwd = r * 0.12f;
    const float cheekSide = r * 0.72f;
    DrawCircleV({s.head.x + std::cos(s.angle) * cheekFwd + std::cos(s.angle + kPi * 0.5f) * cheekSide,
                 s.head.y + std::sin(s.angle) * cheekFwd + std::sin(s.angle + kPi * 0.5f) * cheekSide}, r * 0.22f, skin.cheek);
    DrawCircleV({s.head.x + std::cos(s.angle) * cheekFwd + std::cos(s.angle - kPi * 0.5f) * cheekSide,
                 s.head.y + std::sin(s.angle) * cheekFwd + std::sin(s.angle - kPi * 0.5f) * cheekSide}, r * 0.22f, skin.cheek);

    // Big expressive eyes (tracking player targetAngle or bot heading, plus periodic blink!)
    const float eyeFwd = r * 0.48f;
    const float eyeSide = r * 0.48f;
    const Vector2 e1{s.head.x + std::cos(s.angle) * eyeFwd + std::cos(s.angle + kPi * 0.5f) * eyeSide,
                     s.head.y + std::sin(s.angle) * eyeFwd + std::sin(s.angle + kPi * 0.5f) * eyeSide};
    const Vector2 e2{s.head.x + std::cos(s.angle) * eyeFwd + std::cos(s.angle - kPi * 0.5f) * eyeSide,
                     s.head.y + std::sin(s.angle) * eyeFwd + std::sin(s.angle - kPi * 0.5f) * eyeSide};
    const float er = r * 0.34f;
    const bool blinking = std::fmod(animClock + static_cast<float>(s.id) * 1.13f, 4.4f) > 4.28f;

    if (blinking) {
        DrawLineEx({e1.x - er * 0.6f, e1.y}, {e1.x + er * 0.6f, e1.y}, 3.0f, skin.outline);
        DrawLineEx({e2.x - er * 0.6f, e2.y}, {e2.x + er * 0.6f, e2.y}, 3.0f, skin.outline);
    } else {
        DrawCircleV(e1, er + 2.0f, skin.outline);
        DrawCircleV(e2, er + 2.0f, skin.outline);
        DrawCircleV(e1, er, WHITE);
        DrawCircleV(e2, er, WHITE);

        const float lookAng = s.isBot ? s.angle : s.targetAngle;
        const Vector2 pOff{std::cos(lookAng) * er * 0.3f, std::sin(lookAng) * er * 0.3f};
        DrawCircleV({e1.x + pOff.x, e1.y + pOff.y}, er * 0.56f, {15, 23, 42, 255});
        DrawCircleV({e2.x + pOff.x, e2.y + pOff.y}, er * 0.56f, {15, 23, 42, 255});
        DrawCircleV({e1.x + pOff.x - er * 0.18f, e1.y + pOff.y - er * 0.2f}, er * 0.2f, WHITE);
        DrawCircleV({e2.x + pOff.x - er * 0.18f, e2.y + pOff.y - er * 0.2f}, er * 0.2f, WHITE);
    }

    if (showName) {
        // Floating name plate instead of bare text — keeps labels readable over the arena.
        const float fs = 16.0f;
        const Vector2 tm = ui::measure(ui::g.uiBold, s.name, fs, 0.4f);
        const Rectangle plate{s.head.x - tm.x * 0.5f - 9.0f, s.head.y - r - 38.0f, tm.x + 18.0f, tm.y + 8.0f};
        DrawRectangleRounded({plate.x, plate.y + 2.0f, plate.width, plate.height}, 0.5f, 8, Color{0, 0, 0, 90});
        DrawRectangleRounded(plate, 0.5f, 8, Color{10, 16, 30, 190});
        DrawRectangleRoundedLines(plate, 0.5f, 8, 1.2f,
                                  s.isBot ? Color{255, 255, 255, 70} : Color{253, 224, 71, 170});
        ui::text(ui::g.uiBold, s.name, s.head.x, plate.y + 4.0f, fs,
                 s.isBot ? WHITE : Color{253, 224, 71, 255}, 0.4f, ui::Align::Center);
    }
}

} // namespace art
