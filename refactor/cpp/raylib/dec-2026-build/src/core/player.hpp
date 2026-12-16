// Port of core/player.py: ExplorerController physics (walk/sprint/jump/wade, step-up guard, facing
// damping, walk phase) + articulated pose (body/leg/arm pivots) + the isometric CameraRig.
#pragma once
#include <optional>
#include <string>

#include "mathx.hpp"
#include "world.hpp"

namespace mesa {

struct PivotPose {  // Ursina-space local rotation (deg) + position offset for one pivot
    V3 rot, pos;
};
struct ExplorerPose {
    PivotPose body, leg_l, leg_r, arm_l, arm_r;
};

struct Explorer {
    float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;
    float facing_deg = 0;
    bool grounded = true, in_water = false;
    float ground_y = 0, walk_phase = 0, speed_ratio = 0;
    bool two_handed_grip = false, dual_wield_grip = false, has_shield = false, guarding = false;
    float shield_raise = 0;
    float swing_t = 0;          // melee swing progress 0..1 (0 = idle)
    float thrust_t = 0;
    std::string active_emote;   // "", "sit", "wave", "bow", "dance", "cheer"
    float emote_timer = 0, sit_progress = 0;
    std::string ko_style;       // "", "kneel", "fallback"
    float ko_time = 0;

    void teleport(const IWorld& w, float nx, float nz, float facing);
    void update_physics(const IWorld& w, float dt, float move_fwd, float move_right, float cam_yaw_deg, bool sprint,
                        bool jump, float speed_mult = 1.f, bool frozen = false);
    ExplorerPose pose() const;
};

float emote_duration(const std::string& emote);  // 0 = looping
float compute_sit_progress(float cur, bool sitting_active, float dt);

struct CameraState {
    V3 position;     // Ursina space
    float pitch_deg = 34, yaw_deg = 0;  // look rotation
    float fov_h = 48;
};

class CameraRig {
public:
    static constexpr float ISO_FOV = 48.f, ISO_DIST = 20.5f, DEFAULT_PITCH = 34.f, PITCH_MIN = 22.f, PITCH_MAX = 56.f;
    float yaw_deg = -14, target_yaw_deg = -14, pitch_deg = DEFAULT_PITCH, target_pitch_deg = DEFAULT_PITCH;
    float zoom = 1, target_zoom = 1;
    V3 focus;
    bool initialized = false;
    float reframe_timer = 0;

    void snap_to(const Explorer& p, const IWorld& w, std::optional<float> yaw = std::nullopt, bool frame_room = true);
    void reframe(const Explorer& p, const IWorld& w);
    void orbit(float dyaw, float dpitch);
    void adjust_zoom(float factor) { target_zoom = clampf(target_zoom * factor, 0.65f, 1.75f); }
    CameraState update(float dt, const Explorer& p, const IWorld& w, float yaw_in, float pitch_in, float mouse_dx,
                       float mouse_dy, bool mouse_orbit);
};

CameraState indoor_isometric_pose(V3 focus, float yaw_deg, float pitch_deg, float zoom, const CamBounds& b);

}  // namespace mesa
