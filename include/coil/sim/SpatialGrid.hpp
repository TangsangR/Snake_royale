// made by Tangsang rai
#pragma once

#include "coil/core/Types.hpp"
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace coil {

// Cache-friendly uniform spatial hash grid that reuses bucket memory across frames
// to avoid per-tick heap allocations on hot collision loops.
class SpatialGrid {
public:
    struct Entry {
        float x;
        float y;
        float radius;
        SnakeId snakeId;
    };

    explicit SpatialGrid(float cellSize = kSpatialCellSize) noexcept
        : cellSize_(cellSize), invCellSize_(1.0f / cellSize) {}

    void clear() noexcept {
        for (auto& [key, bucket] : buckets_) {
            bucket.clear();
        }
    }

    void insert(float x, float y, float radius, SnakeId snakeId) {
        const auto cx = static_cast<std::int32_t>(std::floor(x * invCellSize_));
        const auto cy = static_cast<std::int32_t>(std::floor(y * invCellSize_));
        buckets_[packKey(cx, cy)].push_back(Entry{x, y, radius, snakeId});
    }

    void queryNeighborhood(float x, float y, std::vector<Entry>& out) const {
        out.clear();
        const auto cx = static_cast<std::int32_t>(std::floor(x * invCellSize_));
        const auto cy = static_cast<std::int32_t>(std::floor(y * invCellSize_));

        for (std::int32_t dx = -1; dx <= 1; ++dx) {
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                if (const auto it = buckets_.find(packKey(cx + dx, cy + dy)); it != buckets_.end()) {
                    const auto& bucket = it->second;
                    out.insert(out.end(), bucket.begin(), bucket.end());
                }
            }
        }
    }

private:
    static constexpr std::int64_t packKey(std::int32_t cx, std::int32_t cy) noexcept {
        return (static_cast<std::int64_t>(cx) << 32) ^ static_cast<std::uint32_t>(cy);
    }

    float cellSize_;
    float invCellSize_;
    std::unordered_map<std::int64_t, std::vector<Entry>> buckets_;
};

} // namespace coil
