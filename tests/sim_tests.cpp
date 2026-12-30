// made by Tangsang rai
#include "coil/net/Protocol.hpp"
#include "coil/sim/World.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    // Test 1: Solid wall NEVER kills snake and smoothly clamps/deflects inside
    {
        coil::World world(99u);
        world.startMatch(/*botCount=*/0, coil::MapId::CoralReef);
        const float edgeX = world.zone().radius - 5.0f;
        const coil::SnakeId pid = world.spawnHumanPlayer("WallTester", 0, {edgeX, 0.0f}, 0.0f);

        for (int i = 0; i < 60; ++i) {
            world.setPlayerInput(pid, 0.0f, true); // Drive straight into the solid wall!
            world.step(coil::kFixedDt);
        }

        const coil::Snake* p = world.findSnake(pid);
        assert(p != nullptr);
        assert(p->alive && "Snake must NOT die when hitting the shrinking solid wall!");
        assert(p->head.length() < world.zone().radius && "Snake must stay clamped inside the wall!");
        std::cout << "[PASS] Solid wall deflection test\n";
    }

    // Test 2: Full battle royale match simulation with 19 bots runs cleanly
    {
        coil::World world(2026u);
        world.startMatch(/*botCount=*/19, coil::MapId::CandyCloudland);
        (void)world.spawnHumanPlayer("Hero", 2, {0.0f, 0.0f}, 0.0f);

        for (int i = 0; i < 1800; ++i) {
            world.step(coil::kFixedDt);
        }

        const auto st = world.stats();
        assert(st.tick == 1800);
        assert(st.aliveCount >= 1);
        assert(world.zone().radius < coil::kWorldInitialRadius && "zone must start closing within 30 s");
        std::cout << "[PASS] 1800-tick battle royale simulation (" << st.aliveCount
                  << " alive, r=" << static_cast<int>(world.zone().radius) << ")\n";
    }

    // Test 4: The shrinking wall drags the WHOLE body inside — not only the head
    {
        coil::World world(4242u);
        world.startMatch(/*botCount=*/0, coil::MapId::SunlitMeadow);
        const coil::SnakeId pid = world.spawnHumanPlayer("TailTester", 0, {0.0f, 0.0f}, 0.0f);

        // Drive hard into the right-hand wall and hold there while the zone closes in.
        for (int i = 0; i < 4200; ++i) {
            world.setPlayerInput(pid, 0.0f, false);
            world.step(coil::kFixedDt);
        }

        const coil::Snake* p = world.findSnake(pid);
        assert(p != nullptr && p->alive);
        assert(world.zone().radius < coil::kWorldInitialRadius);

        const float limit = world.zone().radius + 1.5f;
        bool allInside = true;
        float worst = 0.0f;
        for (const auto& seg : p->segments) {
            const float d = (seg - world.zone().center).length();
            worst = std::max(worst, d);
            if (d > limit) allInside = false;
        }
        for (const auto& tp : p->trail) {
            const float d = (tp - world.zone().center).length();
            worst = std::max(worst, d);
            if (d > limit) allInside = false;
        }
        assert(allInside && "no part of the snake may stay outside the shrinking wall");
        std::cout << "[PASS] Whole body follows the shrinking wall (worst r=" << static_cast<int>(worst)
                  << " vs wall r=" << static_cast<int>(world.zone().radius) << ")\n";
    }

    // Test 5: Body segments are evenly spaced by arc length (smooth, non-vibrating trail)
    {
        coil::World world(777u);
        world.startMatch(/*botCount=*/0, coil::MapId::CoralReef);
        const coil::SnakeId pid = world.spawnHumanPlayer("SmoothTester", 0, {0.0f, 0.0f}, 0.0f);

        // Curve around so the trail is a real polyline, not a straight line.
        for (int i = 0; i < 240; ++i) {
            world.setPlayerInput(pid, static_cast<float>(i) * 0.01f, true);
            world.step(coil::kFixedDt);
        }

        const coil::Snake* p = world.findSnake(pid);
        assert(p != nullptr && p->segments.size() > 12);

        float maxGapError = 0.0f;
        for (std::size_t i = 1; i < p->segments.size(); ++i) {
            const float gap = (p->segments[i] - p->segments[i - 1]).length();
            maxGapError = std::max(maxGapError, std::fabs(gap - coil::kSegmentSpacing));
        }
        assert(maxGapError < 0.75f && "segments must sit at a constant arc-length spacing");
        std::cout << "[PASS] Segments are arc-length resampled (max gap error " << maxGapError << ")\n";
    }

    // Test 3: Binary protocol round-trip & angle quantization
    {
        coil::net::InputPacket in{};
        in.sequence = 42;
        in.quantizedAngle = coil::net::quantizeAngle(1.2345f);
        in.flags = 0x01u;

        std::vector<std::byte> buf;
        coil::net::appendPod(buf, in);

        coil::net::InputPacket out{};
        std::size_t offset = 0;
        assert(coil::net::readPod(buf.data(), buf.size(), offset, out));
        assert(out.sequence == 42);
        assert(out.flags == 0x01u);
        assert(std::fabs(coil::net::dequantizeAngle(out.quantizedAngle) - 1.2345f) < 0.001f);
        std::cout << "[PASS] Binary protocol round-trip test\n";
    }

    std::cout << "All SNAKE ROYALE C++20 tests passed!\n";
    return 0;
}
