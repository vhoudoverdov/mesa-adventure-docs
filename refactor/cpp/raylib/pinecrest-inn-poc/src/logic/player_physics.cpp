#include "player_physics.hpp"

#include <algorithm>
#include <cmath>

namespace mesa::logic {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

constexpr float kIndoorIsoDist = 9.0f;
constexpr float kIndoorIsoMaxPitchDeg = 30.0f;

float wrap_deg(float a) {
    float r = std::fmod(a + 180.0f, 360.0f);
    if (r < 0.0f) {
        r += 360.0f;
    }
    return r - 180.0f;
}

/**
 * Convert Ursina `(pitch_deg, yaw_deg, 0)` camera orientation into a unit forward vector
 * in logical world coordinates (+X East, +Y Up, +Z North; +pitch looks downward).
 */
Vec3f forward_from_angles(float pitch_deg, float yaw_deg) {
    const float pr = pitch_deg * kDegToRad;
    const float yr = yaw_deg * kDegToRad;
    const float cp = std::cos(pr);
    return {
        cp * std::sin(yr),
        -std::sin(pr),
        cp * std::cos(yr),
    };
}

} // namespace

IndoorIsoPose indoor_isometric_pose(
    Vec3f focus,
    float yaw_deg,
    float pitch_deg,
    float zoom,
    const CameraBounds& bounds
) {
    const float dist = kIndoorIsoDist / std::max(0.85f, zoom);
    const float pitch_r = std::min(pitch_deg, kIndoorIsoMaxPitchDeg) * kDegToRad;
    const float yaw_r = yaw_deg * kDegToRad;
    const float horiz = dist * std::cos(pitch_r);

    const float px = std::clamp(focus.x - horiz * std::sin(yaw_r), bounds.min_x, bounds.max_x);
    const float pz = std::clamp(focus.z - horiz * std::cos(yaw_r), bounds.min_z, bounds.max_z);
    float py = std::min(bounds.max_y, focus.y + 0.8f + dist * std::sin(pitch_r));

    const float aim_y = focus.y + 0.9f;
    const float h = std::hypot(focus.x - px, focus.z - pz);
    py = std::min(py, aim_y + std::max(h, 0.5f) * 1.43f);

    const float look_yaw = (h > 0.05f) ? (std::atan2(focus.x - px, focus.z - pz) * kRadToDeg) : yaw_deg;
    const float look_pitch = std::atan2(py - aim_y, std::max(h, 0.1f)) * kRadToDeg;
    return {{px, py, pz}, look_pitch, look_yaw};
}

ExplorerPhysics::ExplorerPhysics(const IWorldData& world) : world_(&world) {}

void ExplorerPhysics::teleport(float nx, float nz, float nfacing_deg, float start_y) {
    x = nx;
    z = nz;
    const GroundSample gs = world_->sample_ground(nx, nz, start_y);
    y = gs.y;
    ground_y = gs.y;
    vx = vy = vz = 0.0f;
    grounded = true;
    in_water = gs.in_water;
    facing_deg = nfacing_deg;
}

void ExplorerPhysics::update_physics(float dt, const PlayerInput& input, float cam_yaw_deg, float speed_multiplier) {
    dt = std::min(dt, 0.05f);

    const float rad = cam_yaw_deg * kDegToRad;
    const float fwd_x = std::sin(rad);
    const float fwd_z = std::cos(rad);
    const float right_x = std::cos(rad);
    const float right_z = -std::sin(rad);

    float wish_x = fwd_x * input.move_fwd + right_x * input.move_right;
    float wish_z = fwd_z * input.move_fwd + right_z * input.move_right;
    const float wlen = std::hypot(wish_x, wish_z);
    if (wlen > 1e-4f) {
        wish_x /= wlen;
        wish_z /= wlen;
    }

    float base_speed = (input.sprint ? 7.2f : 4.5f) * std::max(0.15f, speed_multiplier);
    if (in_water) {
        base_speed *= 0.65f;
    }

    const float accel = grounded ? 16.0f : 6.5f;
    const float blend = 1.0f - std::exp(-accel * dt);
    vx += (wish_x * base_speed - vx) * blend;
    vz += (wish_z * base_speed - vz) * blend;

    if (input.jump && grounded) {
        vy = 6.9f;
        grounded = false;
    }

    vy -= 18.0f * dt;

    float nx = x + vx * dt;
    float nz = z + vz * dt;
    const Vec2f resolved = world_->resolve_collisions(nx, nz, 0.36f, y);
    nx = resolved.x;
    nz = resolved.z;

    GroundSample ng = world_->sample_ground(nx, nz, y);
    if (ng.y > y + 0.72f) {
        const GroundSample gx_only = world_->sample_ground(nx, z, y);
        const GroundSample gz_only = world_->sample_ground(x, nz, y);
        if (gx_only.y <= y + 0.72f) {
            nz = z;
            vz = 0.0f;
            ng = world_->sample_ground(nx, nz, y);
        } else if (gz_only.y <= y + 0.72f) {
            nx = x;
            vx = 0.0f;
            ng = world_->sample_ground(nx, nz, y);
        } else {
            nx = x;
            nz = z;
            vx = vz = 0.0f;
            ng = world_->sample_ground(nx, nz, y);
        }
    }

    x = nx;
    z = nz;
    ground_y = ng.y;
    in_water = ng.in_water;

    y += vy * dt;
    if (y <= ng.y) {
        y = ng.y;
        if (vy < 0.0f) {
            vy = 0.0f;
        }
        grounded = true;
    } else {
        if (grounded && vy <= 0.0f && (y - ng.y) < 0.45f) {
            y = ng.y;
        } else {
            grounded = false;
        }
    }

    const float h_spd = std::hypot(vx, vz);
    speed_ratio = std::min(1.0f, h_spd / 6.5f);
    if (h_spd > 0.25f) {
        const float target_deg = std::atan2(vx, vz) * kRadToDeg;
        const float diff = wrap_deg(target_deg - facing_deg);
        facing_deg = wrap_deg(facing_deg + diff * (1.0f - std::exp(-13.0f * dt)));
        if (grounded) {
            walk_phase += dt * (4.8f + h_spd * 1.45f);
        }
    } else {
        walk_phase *= std::exp(-6.0f * dt);
    }
}

ExplorerLimbPose ExplorerPhysics::compute_limb_pose() const {
    const float swing = grounded ? (std::sin(walk_phase) * 32.0f * speed_ratio) : 18.0f;
    const float bob = grounded ? (std::abs(std::sin(walk_phase)) * 0.06f * speed_ratio) : 0.0f;
    const float jump_h = std::max(0.0f, y - ground_y);
    const float sc = std::max(0.40f, 1.0f - jump_h * 0.20f);
    return {
        bob,
        swing,
        -swing,
        -swing * 0.85f,
        swing * 0.85f,
        sc,
    };
}

CameraRigLogic::CameraRigLogic(float yaw_deg, CameraMode mode)
    : mode_(mode),
      yaw_deg_(yaw_deg),
      target_yaw_deg_(yaw_deg),
      pitch_deg_(default_pitch()),
      target_pitch_deg_(pitch_deg_) {}

std::string_view CameraRigLogic::mode_label() const {
    switch (mode_) {
        case CameraMode::FirstPerson: return "1ST-PERSON";
        case CameraMode::Isometric:   return "ISOMETRIC";
        default:                      return "3RD-PERSON";
    }
}

float CameraRigLogic::default_pitch() const {
    switch (mode_) {
        case CameraMode::FirstPerson: return 4.0f;
        case CameraMode::Isometric:   return 34.0f;
        default:                      return 14.5f;
    }
}

void CameraRigLogic::pitch_bounds(float& min_p, float& max_p) const {
    switch (mode_) {
        case CameraMode::FirstPerson:
            min_p = -28.0f;
            max_p = 38.0f;
            return;
        case CameraMode::Isometric:
            min_p = 22.0f;
            max_p = 56.0f;
            return;
        default:
            min_p = 8.0f;
            max_p = 42.0f;
            return;
    }
}

std::string_view CameraRigLogic::cycle_mode() {
    mode_ = static_cast<CameraMode>((static_cast<int>(mode_) + 1) % 3);
    target_pitch_deg_ = default_pitch();
    return mode_label();
}

void CameraRigLogic::snap_to(const ExplorerPhysics& player, std::optional<float> new_yaw_deg) {
    if (new_yaw_deg.has_value()) {
        yaw_deg_ = target_yaw_deg_ = *new_yaw_deg;
    }
    pitch_deg_ = target_pitch_deg_ = default_pitch();
    zoom_ = target_zoom_;
    focus_ = {player.x, player.y, player.z};
    initialized_ = true;
}

void CameraRigLogic::orbit(float dyaw_deg, float dpitch_deg) {
    target_yaw_deg_ += dyaw_deg;
    float min_p = 0.0f, max_p = 0.0f;
    pitch_bounds(min_p, max_p);
    target_pitch_deg_ = std::clamp(target_pitch_deg_ + dpitch_deg, min_p, max_p);
}

void CameraRigLogic::adjust_zoom(float factor) {
    target_zoom_ = std::clamp(target_zoom_ * factor, 0.65f, 1.75f);
}

CameraPose CameraRigLogic::update(float dt, const ExplorerPhysics& player, const IWorldData& world) {
    dt = std::min(dt, 0.05f);
    if (!initialized_) {
        snap_to(player);
    }

    float min_p = 0.0f, max_p = 0.0f;
    pitch_bounds(min_p, max_p);
    target_pitch_deg_ = std::clamp(target_pitch_deg_, min_p, max_p);

    const float k_ang = 1.0f - std::exp(-12.0f * dt);
    const float k_pos = 1.0f - std::exp(-10.0f * dt);
    yaw_deg_ += (target_yaw_deg_ - yaw_deg_) * k_ang;
    pitch_deg_ = std::clamp(pitch_deg_ + (target_pitch_deg_ - pitch_deg_) * k_ang, min_p, max_p);
    zoom_ += (target_zoom_ - zoom_) * k_ang;

    focus_.x += (player.x - focus_.x) * k_pos;
    focus_.y += (player.y - focus_.y) * k_pos;
    focus_.z += (player.z - focus_.z) * k_pos;

    if (mode_ == CameraMode::FirstPerson) {
        const Vec3f pos{focus_.x, focus_.y + 1.48f, focus_.z};
        const Vec3f fwd = forward_from_angles(pitch_deg_, yaw_deg_);
        const Vec3f tgt{pos.x + fwd.x * 10.0f, pos.y + fwd.y * 10.0f, pos.z + fwd.z * 10.0f};
        return {pos, tgt, 72.0f, false};
    }

    const auto bounds = world.camera_bounds_for_pos(focus_.x, focus_.y, focus_.z);
    const float yaw_r = yaw_deg_ * kDegToRad;
    const float pitch_r = pitch_deg_ * kDegToRad;

    if (mode_ == CameraMode::Isometric) {
        if (bounds.has_value()) {
            const IndoorIsoPose iso = indoor_isometric_pose(focus_, yaw_deg_, pitch_deg_, zoom_, *bounds);
            const Vec3f fwd = forward_from_angles(iso.look_pitch_deg, iso.look_yaw_deg);
            const Vec3f tgt{
                iso.position.x + fwd.x * 10.0f,
                iso.position.y + fwd.y * 10.0f,
                iso.position.z + fwd.z * 10.0f,
            };
            return {iso.position, tgt, 48.0f, true};
        }
        const float dist = 20.5f / zoom_;
        const float horiz = dist * std::cos(pitch_r);
        const Vec3f pos{
            focus_.x - horiz * std::sin(yaw_r),
            focus_.y + 0.8f + dist * std::sin(pitch_r),
            focus_.z - horiz * std::cos(yaw_r),
        };
        const float look_p = std::atan2(pos.y - (focus_.y + 0.55f), std::max(0.1f, horiz)) * kRadToDeg;
        const Vec3f fwd = forward_from_angles(look_p, yaw_deg_);
        const Vec3f tgt{pos.x + fwd.x * 10.0f, pos.y + fwd.y * 10.0f, pos.z + fwd.z * 10.0f};
        return {pos, tgt, 48.0f, true};
    }

    // Grounded, horizon-locked 3rd-person follow camera
    const float dist = 5.9f / zoom_;
    const float horiz = dist * std::cos(pitch_r);
    float pos_x = focus_.x - horiz * std::sin(yaw_r);
    float pos_z = focus_.z - horiz * std::cos(yaw_r);
    float pos_y = focus_.y + 1.55f + dist * std::sin(pitch_r);

    const GroundSample cam_g = world.sample_ground(pos_x, pos_z, focus_.y);
    pos_y = std::max(pos_y, cam_g.y + 0.95f);

    if (bounds.has_value()) {
        pos_x = std::clamp(pos_x, bounds->min_x, bounds->max_x);
        pos_z = std::clamp(pos_z, bounds->min_z, bounds->max_z);
        pos_y = std::min(pos_y, bounds->max_y);
    }

    const Vec3f pos{pos_x, pos_y, pos_z};
    const float aim_y = focus_.y + 1.05f;
    const float aim_horiz = horiz + 3.2f;
    float look_pitch = std::atan2(pos_y - aim_y, std::max(0.5f, aim_horiz)) * kRadToDeg;
    look_pitch = std::clamp(look_pitch, -12.0f, 48.0f);
    const Vec3f fwd = forward_from_angles(look_pitch, yaw_deg_);
    const Vec3f tgt{pos.x + fwd.x * 10.0f, pos.y + fwd.y * 10.0f, pos.z + fwd.z * 10.0f};
    return {pos, tgt, 64.0f, true};
}

} // namespace mesa::logic
