#pragma once

#include "../logic/world_interface.hpp"

#include <cmath>
#include <raylib.h>

namespace mesa::render {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kRadToDeg = 180.0f / kPi;

/**
 * Coordinate-system seam between Mesa-Adventure logic (Ursina/Panda3D left-handed:
 * +X East/Right, +Y Up, +Z North/Forward) and OpenGL/raylib (right-handed:
 * +X East/Right, +Y Up, -Z North/Forward).
 *
 * Isolating `z -> -z` and right-hand angle negation here keeps 100% of `src/logic/`
 * identical to the original Python formulas without mirroring the room or controls.
 */
inline Vector3 to_rl_pos(float x, float y, float z) {
    return Vector3{x, y, -z};
}

inline Vector3 to_rl_pos(const logic::Vec3f& v) {
    return Vector3{v.x, v.y, -v.z};
}

inline float to_rl_angle_rad(float ursina_deg) {
    return -ursina_deg * kDegToRad;
}

/**
 * Convert Panda3D/Ursina horizontal FOV (`camera.fov = 64`) to raylib vertical `fovy`
 * for the active viewport aspect ratio.
 */
inline float hfov_to_vfov_deg(float hfov_deg, float aspect) {
    const float safe_aspect = (aspect > 0.1f) ? aspect : (16.0f / 9.0f);
    const float half_h = 0.5f * hfov_deg * kDegToRad;
    const float half_v = std::atan(std::tan(half_h) / safe_aspect);
    return 2.0f * half_v * kRadToDeg;
}

} // namespace mesa::render
