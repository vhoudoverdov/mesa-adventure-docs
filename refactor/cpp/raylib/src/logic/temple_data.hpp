#pragma once

#include "world_interface.hpp"

#include <array>
#include <string>
#include <vector>

namespace mesa::logic {

inline constexpr float TEMPLE_HALF_X = 8.5f;
inline constexpr float TEMPLE_HALF_Z = 12.0f;
inline constexpr float TEMPLE_CEIL_Y = 6.2f;

struct SpawnPose {
    float x;
    float z;
    float facing_deg;
};

inline constexpr SpawnPose TEMPLE_ENTRY_SPAWN{0.0f, -8.8f, 0.0f};
inline constexpr Vec2f TEMPLE_EXIT_POS{0.0f, -11.2f};
inline constexpr Vec2f TEMPLE_ALTAR_POS{0.0f, 7.6f};

struct PewSpec {
    float cx;
    float cz;
    float half_w;
    float half_d;
};

struct AABB2D {
    float min_x;
    float max_x;
    float min_z;
    float max_z;
};

/**
 * Direct C++17 port of `world/temple_data.py::TempleWorldData` (minus NPCs per POC scope).
 * Pure geometry and collision math; zero graphics-engine dependencies.
 */
class TempleWorldData final : public IWorldData {
public:
    TempleWorldData();

    GroundSample sample_ground(float x, float z, float current_y = 0.0f) const override;
    Vec2f resolve_collisions(float x, float z, float player_radius = 0.36f, float y = 0.0f) const override;
    std::optional<CameraBounds> camera_bounds_for_pos(float x, float y, float z) const override;

    bool is_near_exit(float x, float z, float radius = 2.1f) const;
    bool is_near_altar(float x, float z, float radius = 2.6f) const;

    const std::string& name() const { return name_; }
    const std::array<PewSpec, 6>& pews() const { return pews_; }

private:
    std::string name_ = "Crownwatch Temple";
    Vec2f exit_pos_ = TEMPLE_EXIT_POS;
    Vec2f altar_pos_ = TEMPLE_ALTAR_POS;
    std::array<PewSpec, 6> pews_;
    std::vector<AABB2D> aabbs_;
};

} // namespace mesa::logic
