// made by Tangsang rai
#pragma once

#include "coil/core/Math.hpp"
#include "coil/core/Types.hpp"
#include <algorithm>
#include <cmath>

namespace coil::net {

// Client-side prediction for the local snake.
//
// The server is authoritative and the client renders the world ~100 ms in the past so that
// snapshots can be interpolated - which, on your own snake, reads as "the mouse feels heavy".
// This marches the local head forward across that interpolation window with the input we are
// sending right now, using the server's own turn-rate / speed constants, so steering answers
// immediately while every other snake stays on the smoothed server view.
//
// Nothing here decides collisions or pickups: the server still owns those, and its next
// snapshot wins. Callers fold the difference into a decaying offset to avoid a visible snap.
struct PredictedHead {
    float x{0.0f};
    float y{0.0f};
    float angle{0.0f};
};

inline PredictedHead predictHead(float x, float y, float angle, float desiredAngle, bool boosting,
                                 float horizonSeconds, const SnakeConfig& cfg = SnakeConfig{}) {
    PredictedHead out{x, y, angle};
    float remaining = std::clamp(horizonSeconds, 0.0f, 0.35f);
    while (remaining > 1e-4f) {
        const float h = std::min(remaining, kFixedDt);
        const float maxTurn = (boosting ? cfg.boostTurnRate : cfg.normalTurnRate) * h;
        out.angle += clampValue(wrapAngle(desiredAngle - out.angle), -maxTurn, maxTurn);
        const float speed = boosting ? cfg.boostSpeed : cfg.baseSpeed;
        out.x += std::cos(out.angle) * speed * h;
        out.y += std::sin(out.angle) * speed * h;
        remaining -= h;
    }
    return out;
}

} // namespace coil::net
