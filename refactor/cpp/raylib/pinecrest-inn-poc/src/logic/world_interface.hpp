#pragma once

#include <optional>

namespace mesa::logic {

struct Vec2f {
    float x = 0.0f;
    float z = 0.0f;
};

struct Vec3f {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct GroundSample {
    float y = 0.0f;
    bool in_water = false;
};

struct CameraBounds {
    float min_x = 0.0f;
    float max_x = 0.0f;
    float min_z = 0.0f;
    float max_z = 0.0f;
    float max_y = 0.0f;
};

/**
 * Engine-agnostic spatial contract shared by interior rooms and outdoor worlds.
 * Contains zero rendering or windowing dependencies.
 */
class IWorldData {
public:
    virtual ~IWorldData() = default;

    virtual GroundSample sample_ground(float x, float z, float current_y = 0.0f) const = 0;
    virtual Vec2f resolve_collisions(float x, float z, float player_radius = 0.36f, float y = 0.0f) const = 0;
    virtual std::optional<CameraBounds> camera_bounds_for_pos(float x, float y, float z) const = 0;
};

} // namespace mesa::logic
