#pragma once

#include "world_interface.hpp"

#include <string_view>

namespace mesa::logic {

struct PlayerInput {
    float move_fwd = 0.0f;    // [-1, +1] W/S
    float move_right = 0.0f;  // [-1, +1] D/A
    bool sprint = false;
    bool jump = false;
};

struct ExplorerLimbPose {
    float body_bob_y = 0.0f;
    float leg_l_pitch_deg = 0.0f;
    float leg_r_pitch_deg = 0.0f;
    float arm_l_pitch_deg = 0.0f;
    float arm_r_pitch_deg = 0.0f;
    float shadow_scale = 1.0f;
};

/**
 * Engine-free explorer movement, jump physics, and stride animation state
 * ported from `core/player.py::ExplorerController`.
 *
 * Logical coordinates match Mesa-Adventure's world convention:
 *   +X = East, +Y = Up, +Z = North, facing_deg = 0 faces +Z.
 */
class ExplorerPhysics {
public:
    explicit ExplorerPhysics(const IWorldData& world);

    void teleport(float x, float z, float facing_deg, float start_y = 0.0f);
    void update_physics(float dt, const PlayerInput& input, float cam_yaw_deg, float speed_multiplier = 1.0f);

    ExplorerLimbPose compute_limb_pose() const;

    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float vz = 0.0f;
    float facing_deg = 0.0f;
    bool grounded = true;
    bool in_water = false;
    float ground_y = 0.0f;
    float walk_phase = 0.0f;
    float speed_ratio = 0.0f;

private:
    const IWorldData* world_;
};

enum class CameraMode {
    ThirdPerson = 0,
    FirstPerson = 1,
    Isometric = 2,
};

struct CameraPose {
    Vec3f position;
    Vec3f target;
    float fov_deg = 64.0f; // Horizontal FOV matching Ursina/Panda3D `camera.fov`
    bool show_player = true;
};

struct IndoorIsoPose {
    Vec3f position;
    float look_pitch_deg = 0.0f;
    float look_yaw_deg = 0.0f;
};

IndoorIsoPose indoor_isometric_pose(
    Vec3f focus,
    float yaw_deg,
    float pitch_deg,
    float zoom,
    const CameraBounds& bounds
);

/**
 * Engine-free 3-mode exponential-damped camera rig ported from `core/player.py::CameraRig`.
 */
class CameraRigLogic {
public:
    explicit CameraRigLogic(float yaw_deg = 0.0f, CameraMode mode = CameraMode::ThirdPerson);

    CameraMode mode() const { return mode_; }
    std::string_view mode_label() const;
    float yaw_deg() const { return yaw_deg_; }
    float pitch_deg() const { return pitch_deg_; }
    float zoom() const { return zoom_; }

    std::string_view cycle_mode();
    void snap_to(const ExplorerPhysics& player, std::optional<float> new_yaw_deg = std::nullopt);
    void orbit(float dyaw_deg, float dpitch_deg = 0.0f);
    void adjust_zoom(float factor);

    CameraPose update(float dt, const ExplorerPhysics& player, const IWorldData& world);

private:
    float default_pitch() const;
    void pitch_bounds(float& min_p, float& max_p) const;

    CameraMode mode_ = CameraMode::ThirdPerson;
    float yaw_deg_ = 0.0f;
    float target_yaw_deg_ = 0.0f;
    float pitch_deg_ = 14.5f;
    float target_pitch_deg_ = 14.5f;
    float zoom_ = 1.0f;
    float target_zoom_ = 1.0f;
    Vec3f focus_{0.0f, 0.0f, 0.0f};
    bool initialized_ = false;
};

} // namespace mesa::logic
