// made by Tangsang rai
#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace coil {

struct Vec2 {
    float x{0.0f};
    float y{0.0f};

    constexpr Vec2 operator+(const Vec2& o) const noexcept { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const noexcept { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const noexcept { return {x * s, y * s}; }

    constexpr Vec2& operator+=(const Vec2& o) noexcept {
        x += o.x;
        y += o.y;
        return *this;
    }

    constexpr float lengthSq() const noexcept { return x * x + y * y; }
    float length() const noexcept { return std::sqrt(lengthSq()); }
};

inline constexpr float distSq(const Vec2& a, const Vec2& b) noexcept {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    return dx * dx + dy * dy;
}

inline constexpr float lerp(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

inline float wrapAngle(float angle) noexcept {
    constexpr float kPi = std::numbers::pi_v<float>;
    constexpr float kTwoPi = 2.0f * kPi;
    while (angle > kPi) angle -= kTwoPi;
    while (angle <= -kPi) angle += kTwoPi;
    return angle;
}

inline constexpr float clampValue(float v, float lo, float hi) noexcept {
    return std::clamp(v, lo, hi);
}

} // namespace coil
