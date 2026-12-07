#include "temple_data.hpp"

#include <algorithm>
#include <cmath>

namespace mesa::logic {

TempleWorldData::TempleWorldData()
    : pews_{{
          {-4.2f, -5.2f, 2.0f, 0.42f},
          { 4.2f, -5.2f, 2.0f, 0.42f},
          {-4.2f, -1.6f, 2.0f, 0.42f},
          { 4.2f, -1.6f, 2.0f, 0.42f},
          {-4.2f,  2.0f, 2.0f, 0.42f},
          { 4.2f,  2.0f, 2.0f, 0.42f},
      }} {
    aabbs_.reserve(1 + pews_.size());
    // Marble sanctuary altar dais
    aabbs_.push_back({
        TEMPLE_ALTAR_POS.x - 1.65f,
        TEMPLE_ALTAR_POS.x + 1.65f,
        TEMPLE_ALTAR_POS.z - 0.65f,
        TEMPLE_ALTAR_POS.z + 0.65f,
    });
    for (const auto& p : pews_) {
        aabbs_.push_back({
            p.cx - p.half_w,
            p.cx + p.half_w,
            p.cz - p.half_d,
            p.cz + p.half_d,
        });
    }
}

GroundSample TempleWorldData::sample_ground(float /*x*/, float /*z*/, float /*current_y*/) const {
    return {0.0f, false};
}

Vec2f TempleWorldData::resolve_collisions(float x, float z, float player_radius, float /*y*/) const {
    const float r = player_radius;
    x = std::clamp(x, -TEMPLE_HALF_X + r, TEMPLE_HALF_X - r);
    z = std::clamp(z, -TEMPLE_HALF_Z + r, TEMPLE_HALF_Z - r);

    for (const auto& box : aabbs_) {
        const float cx = std::clamp(x, box.min_x, box.max_x);
        const float cz = std::clamp(z, box.min_z, box.max_z);
        const float dx = x - cx;
        const float dz = z - cz;
        const float d2 = dx * dx + dz * dz;
        if (d2 < r * r) {
            if (d2 > 1e-8f) {
                const float d = std::sqrt(d2);
                const float push = r - d;
                x += (dx / d) * push;
                z += (dz / d) * push;
            } else {
                const float pen_l = std::abs(x - box.min_x);
                const float pen_r = std::abs(box.max_x - x);
                const float pen_b = std::abs(z - box.min_z);
                const float pen_t = std::abs(box.max_z - z);
                const float m = std::min({pen_l, pen_r, pen_b, pen_t});
                if (m == pen_l) {
                    x = box.min_x - r;
                } else if (m == pen_r) {
                    x = box.max_x + r;
                } else if (m == pen_b) {
                    z = box.min_z - r;
                } else {
                    z = box.max_z + r;
                }
            }
        }
    }

    x = std::clamp(x, -TEMPLE_HALF_X + r, TEMPLE_HALF_X - r);
    z = std::clamp(z, -TEMPLE_HALF_Z + r, TEMPLE_HALF_Z - r);
    return {x, z};
}

std::optional<CameraBounds> TempleWorldData::camera_bounds_for_pos(float /*x*/, float /*y*/, float /*z*/) const {
    return CameraBounds{
        -TEMPLE_HALF_X + 0.75f,
         TEMPLE_HALF_X - 0.75f,
        -TEMPLE_HALF_Z + 0.65f,
         TEMPLE_HALF_Z - 0.65f,
         TEMPLE_CEIL_Y - 0.45f,
    };
}

bool TempleWorldData::is_near_exit(float x, float z, float radius) const {
    return std::hypot(x - exit_pos_.x, z - exit_pos_.z) <= radius;
}

bool TempleWorldData::is_near_altar(float x, float z, float radius) const {
    return std::hypot(x - altar_pos_.x, z - altar_pos_.z) <= radius;
}

} // namespace mesa::logic
