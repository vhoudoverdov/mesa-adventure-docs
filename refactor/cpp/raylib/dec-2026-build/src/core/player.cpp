#include "player.hpp"

#include <cmath>

namespace mesa {

static constexpr float SIT_TRANSITION_DURATION = 1.0f, SIT_STAND_DURATION = 0.35f, BOW_DURATION = 2.0f,
                       WAVE_DURATION = 2.0f;

float emote_duration(const std::string& e) {
    if (e == "bow") return BOW_DURATION;
    if (e == "wave") return WAVE_DURATION;
    if (e == "cheer") return 2.2f;
    return 0.f;  // sit / dance loop
}

float compute_sit_progress(float cur, bool active, float dt) {
    float step = std::max(0.f, dt);
    return active ? std::min(1.f, cur + step / SIT_TRANSITION_DURATION) : std::max(0.f, cur - step / SIT_STAND_DURATION);
}

static float bow_amount(float timer) {
    float u = clampf(timer / BOW_DURATION, 0.f, 1.f);
    if (u < 0.42f) return smoothstep01(u / 0.42f);
    if (u <= 0.58f) return 1.f;
    return 1.f - smoothstep01((u - 0.58f) / 0.42f);
}

static void wave_pose(float timer, float& env, float& osc) {
    float u = clampf(timer / WAVE_DURATION, 0.f, 1.f);
    if (u < 0.20f) { env = smoothstep01(u / 0.20f); osc = 0; }
    else if (u <= 0.80f) { env = 1; osc = std::sin(((u - 0.20f) / 0.60f) * kPi * 4.f) * 24.f; }
    else { env = 1.f - smoothstep01((u - 0.80f) / 0.20f); osc = 0; }
}

void Explorer::teleport(const IWorld& w, float nx, float nz, float facing) {
    active_emote.clear();
    emote_timer = 0;
    sit_progress = 0;
    x = nx;
    z = nz;
    // Indoors, entries are always on the ground storey: probe from just above the floor, not from the sky.
    GroundSample g = w.sample_ground(x, z, w.indoor() ? 0.6f : 1e6f);
    y = ground_y = g.y;
    vx = vy = vz = 0;
    grounded = true;
    in_water = g.water;
    facing_deg = facing;
}

void Explorer::update_physics(const IWorld& w, float dt, float move_fwd, float move_right, float cam_yaw, bool sprint,
                              bool jump, float speed_mult, bool frozen) {
    dt = std::min(dt, 0.05f);
    if (frozen) {
        vx = vy = vz = 0;
        return;
    }
    if ((!active_emote.empty() || sit_progress > 0) && (std::fabs(move_fwd) > 1e-3f || std::fabs(move_right) > 1e-3f || jump)) {
        active_emote.clear();
        emote_timer = 0;
        sit_progress = 0;
    }
    sit_progress = compute_sit_progress(sit_progress, active_emote == "sit" && grounded, dt);
    if (!active_emote.empty()) {
        emote_timer += dt;
        float dur = emote_duration(active_emote);
        if (dur > 0 && emote_timer >= dur) {
            active_emote.clear();
            emote_timer = 0;
        }
    }
    float rad = cam_yaw * kDeg2Rad;
    float fwd_x = std::sin(rad), fwd_z = std::cos(rad), right_x = std::cos(rad), right_z = -std::sin(rad);
    float wish_x = fwd_x * move_fwd + right_x * move_right, wish_z = fwd_z * move_fwd + right_z * move_right;
    float wlen = std::hypot(wish_x, wish_z);
    if (wlen > 1e-4f) { wish_x /= wlen; wish_z /= wlen; }
    float base_speed = (sprint ? 7.2f : 4.5f) * std::max(0.15f, speed_mult);
    if (in_water) base_speed *= 0.65f;
    float accel = grounded ? 16.f : 6.5f;
    float blend = 1.f - std::exp(-accel * dt);
    vx += (wish_x * base_speed - vx) * blend;
    vz += (wish_z * base_speed - vz) * blend;
    if (jump && grounded) {
        vy = 6.9f;
        grounded = false;
    }
    vy -= 18.f * dt;

    float nx = x + vx * dt, nz = z + vz * dt;
    w.resolve(nx, nz, 0.35f, y);
    GroundSample ng = w.sample_ground(nx, nz, y);
    if (ng.y > y + 0.72f) {
        float gx_only = w.sample_ground(nx, z, y).y, gz_only = w.sample_ground(x, nz, y).y;
        if (gx_only <= y + 0.72f) { nz = z; vz = 0; }
        else if (gz_only <= y + 0.72f) { nx = x; vx = 0; }
        else { nx = x; nz = z; vx = vz = 0; }
        ng = w.sample_ground(nx, nz, y);
    }
    x = nx;
    z = nz;
    ground_y = ng.y;
    in_water = ng.water;
    y += vy * dt;
    if (y <= ng.y) {
        y = ng.y;
        if (vy < 0) vy = 0;
        grounded = true;
    } else if (grounded && vy <= 0 && (y - ng.y) < 0.45f) {
        y = ng.y;
    } else {
        grounded = false;
    }
    float h_spd = std::hypot(vx, vz);
    speed_ratio = std::min(1.f, h_spd / 6.5f);
    if (h_spd > 0.25f) {
        float target = yaw_to(vx, vz);
        float diff = wrap_deg(target - facing_deg);
        facing_deg = wrap_deg(facing_deg + diff * (1.f - std::exp(-13.f * dt)));
        if (grounded) walk_phase += dt * (4.8f + h_spd * 1.45f);
    } else {
        walk_phase *= std::exp(-6.f * dt);
    }
}

ExplorerPose Explorer::pose() const {
    ExplorerPose p;
    if (!ko_style.empty()) {
        // core/ko_pose.py compute_ko_pose (hip_h 0.50, prone 0.20)
        const float hip_h = 0.5f, prone = 0.2f;
        float dur = ko_style == "fallback" ? 1.5f : 2.4f;
        float u = clampf(ko_time / dur, 0, 1);
        float final_drop = std::max(0.f, hip_h - prone);
        auto hinge = [&](float th, float drop, float& by, float& bz) {
            float r = th * kDeg2Rad;
            by = hip_h * (1 - std::cos(r)) - drop;
            bz = -hip_h * std::sin(r);
        };
        if (ko_style == "fallback") {
            final_drop = std::max(0.f, hip_h - prone - 0.10f);
            float g = smoothstep01(u), th = -90.f * g, by, bz;
            hinge(th, final_drop * g, by, bz);
            bz -= 0.30f * g;
            p.body = {{th, 0, 0}, {0, by, bz}};
            p.leg_l.rot = {-12 * g, 0, -7 * g};
            p.leg_r.rot = {10 * g, 0, 7 * g};
            p.arm_l.rot = {-22 * g, 0, -52 * g};
            p.arm_r.rot = {-14 * g, 0, 52 * g};
            return p;
        }
        float k = smoothstep01(u / 0.5f), f = smoothstep01((u - 0.5f) / 0.5f);
        float kneel_hip = hip_h * std::cos(65.f * kDeg2Rad) + 0.03f;
        float kneel_drop = std::max(0.f, hip_h - kneel_hip);
        float drop = kneel_drop * k + (final_drop - kneel_drop) * f;
        float th = 10.f * k + 80.f * f, by, bz;
        hinge(th, drop, by, bz);
        float leg_x = 65.f * k * (1 - f), arm_x = -12.f * k - 153.f * f, arm_z = 6.f * k + 19.f * f;
        p.body = {{th, 0, 0}, {0, by, bz}};
        p.leg_l.rot = {leg_x, -4.f * k * (1 - f), 0};
        p.leg_r.rot = {leg_x, 4.f * k * (1 - f), 0};
        p.arm_l.rot = {arm_x, 0, -arm_z};
        p.arm_r.rot = {arm_x, 0, arm_z};
        return p;
    }
    if (sit_progress > 1e-3f && grounded) {
        float s = smoothstep01(sit_progress);
        p.body.pos = {0, -0.34f * s, 0};
        p.body.rot.x = 12.f * std::sin(s * kPi) + 5.f * s;
        float k = std::min(1.f, s / 0.72f);
        p.leg_l.rot = {-68.f * k, -16.f * k, 0};
        p.leg_r.rot = {-68.f * k, 16.f * k, 0};
        if (s >= 0.72f) {  // cross-legged: fold legs flat forward
            p.leg_l.rot = {-90.f, -30.f, 0};
            p.leg_r.rot = {-90.f, 30.f, 0};
        }
        p.arm_l.rot = {-34.f * s, 20.f * s, -10.f * s};
        p.arm_r.rot = {-34.f * s, -20.f * s, 10.f * s};
        return p;
    }
    if (active_emote == "bow" && grounded) {
        float a = bow_amount(emote_timer), deg = 42.f * a, r = deg * kDeg2Rad;
        p.body.pos = {0, 0.5f * (1 - std::cos(r)), -0.5f * std::sin(r)};
        p.body.rot.x = deg;
        p.leg_l.rot = {-deg, 0, 0};
        p.leg_r.rot = {-deg, 0, 0};
        p.arm_r.rot = {-38.f * a, -32.f * a, 26.f * a};
        p.arm_l.rot = {14.f * a, 0, -10.f * a};
        return p;
    }
    if ((active_emote == "wave" || active_emote == "cheer") && grounded) {
        float env, osc;
        wave_pose(emote_timer, env, osc);
        p.arm_r.rot = {-148.f * env, 0, (14.f + osc) * env};
        p.arm_l.rot = active_emote == "cheer" ? V3{-148.f * env, 0, (-14.f - osc) * env} : V3{0, 0, -6.f * env};
        return p;
    }
    if (active_emote == "dance" && grounded) {
        float t = emote_timer * 6.f;
        p.body.pos.y = std::fabs(std::sin(t)) * 0.12f;
        p.body.rot.z = std::sin(t * 0.5f) * 10.f;
        p.arm_l.rot = {-90.f + std::sin(t) * 40.f, 0, -40.f};
        p.arm_r.rot = {-90.f - std::sin(t) * 40.f, 0, 40.f};
        p.leg_l.rot.x = std::sin(t) * 25.f;
        p.leg_r.rot.x = -std::sin(t) * 25.f;
        return p;
    }
    float swing = grounded ? std::sin(walk_phase) * 32.f * speed_ratio : 18.f;
    float bob = grounded ? std::fabs(std::sin(walk_phase)) * 0.06f * speed_ratio : 0.f;
    p.body.pos.y = bob;
    p.leg_l.rot.x = swing;
    p.leg_r.rot.x = -swing;
    if (two_handed_grip) {
        float sway = grounded ? std::sin(walk_phase) * 4.5f * speed_ratio : 0.f;
        p.arm_l.rot = {-56.f + sway, 28.f, -14.f};
        p.arm_r.rot = {-50.f + sway, -28.f, 14.f};
    } else if (dual_wield_grip) {
        p.arm_l.rot = {-26.f - swing * 0.55f, 8.f, 4.f};
        p.arm_r.rot = {-26.f + swing * 0.55f, -8.f, -4.f};
    } else {
        p.arm_l.rot = {-swing * 0.85f, 0, 0};
        p.arm_r.rot = {swing * 0.85f, 0, 0};
    }
    if (shield_raise > 1e-3f) {  // core/blocking.apply_raised_arm_pose
        float k = smoothstep01(shield_raise);
        V3 c = p.arm_l.rot;
        p.arm_l.rot = {c.x * (1 - k), c.y * (1 - k) + 90.f * k, c.z * (1 - k)};
        p.arm_l.pos = {(-0.12f - -0.40f) * k, 0.10f * k, 0.31f * k};
    }
    if (swing_t > 1e-4f) {  // overhead chop for the sword arm (CombatVisualManager swing)
        float s = std::sin(swing_t * kPi);
        float wind = swing_t < 0.35f ? swing_t / 0.35f : 1.f;
        p.arm_r.rot = {-150.f * wind + 140.f * std::max(0.f, (swing_t - 0.35f) / 0.65f), -10.f * s, 12.f * s};
        p.body.rot.y = -12.f * s;
    }
    if (thrust_t > 1e-4f && grounded) {
        float s = std::sin(thrust_t * kPi);
        p.body.pos.z = 0.22f * s;
        p.body.rot.x = 8.f * s;
        p.leg_r.rot.x = -30.f * s;
        p.leg_l.rot.x = 24.f * s;
        p.arm_r.rot = {-90.f * s, 0, 0};
        p.arm_l.rot = {30.f * s, 0, -20.f * s};
    }
    return p;
}

// ------------------------------------------------------------------ camera
CameraState indoor_isometric_pose(V3 f, float yaw_deg, float pitch_deg, float zoom, const CamBounds& b) {
    const float INDOOR_ISO_DIST = 17.f, INDOOR_ISO_MAX_PITCH = 48.f;
    float dist = INDOOR_ISO_DIST / std::max(0.85f, zoom);
    float pr = std::min(pitch_deg, INDOOR_ISO_MAX_PITCH) * kDeg2Rad, yr = yaw_deg * kDeg2Rad;
    float horiz = dist * std::cos(pr);
    float px = clampf(f.x - horiz * std::sin(yr), b.min_x, b.max_x);
    float pz = clampf(f.z - horiz * std::cos(yr), b.min_z, b.max_z);
    float py = std::min(b.max_y, f.y + 0.8f + dist * std::sin(pr));
    float aim_y = f.y + 0.9f;
    float h = std::hypot(f.x - px, f.z - pz);
    py = std::min(py, aim_y + std::max(h, 0.5f) * 1.43f);
    CameraState cs;
    cs.position = {px, py, pz};
    cs.yaw_deg = h > 0.05f ? yaw_to(f.x - px, f.z - pz) : yaw_deg;
    cs.pitch_deg = std::atan2(py - aim_y, std::max(h, 0.1f)) * kRad2Deg;
    cs.fov_h = CameraRig::ISO_FOV;
    return cs;
}

static void room_entry_framing(float facing, const CamBounds& b, float& yaw, float& pitch, float& zoom) {
    float extent = std::max(b.max_x - b.min_x, b.max_z - b.min_z);
    zoom = std::max(0.85f, std::min(1.f, 22.f / std::max(extent, 1e-3f)));
    yaw = facing + 28.f;
    pitch = 44.f;
}

void CameraRig::snap_to(const Explorer& p, const IWorld& w, std::optional<float> yaw, bool frame_room) {
    if (yaw) yaw_deg = target_yaw_deg = *yaw;
    pitch_deg = target_pitch_deg = DEFAULT_PITCH;
    zoom = target_zoom;
    focus = {p.x, p.y, p.z};
    initialized = true;
    auto b = frame_room ? w.camera_bounds(p.x, p.y, p.z) : std::nullopt;
    if (b) {
        float fy, fp, fz;
        room_entry_framing(yaw ? *yaw : p.facing_deg, *b, fy, fp, fz);
        target_yaw_deg = fy;
        yaw_deg = fy - 38.f;
        target_pitch_deg = fp;
        pitch_deg = std::min(PITCH_MAX, fp + 8.f);
        target_zoom = zoom = fz;
    }
}

void CameraRig::reframe(const Explorer& p, const IWorld& w) {
    float gy = p.facing_deg, gp = DEFAULT_PITCH, gz = target_zoom;
    auto b = w.camera_bounds(p.x, p.y, p.z);
    if (b) room_entry_framing(p.facing_deg, *b, gy, gp, gz);
    target_yaw_deg = yaw_deg + wrap_deg(gy - yaw_deg);
    target_pitch_deg = gp;
    target_zoom = gz;
    reframe_timer = 1.1f;
}

void CameraRig::orbit(float dyaw, float dpitch) {
    target_yaw_deg += dyaw;
    target_pitch_deg = clampf(target_pitch_deg + dpitch, PITCH_MIN, PITCH_MAX);
}

CameraState CameraRig::update(float dt, const Explorer& p, const IWorld& w, float yaw_in, float pitch_in, float mdx,
                              float mdy, bool mouse_orbit) {
    dt = std::min(dt, 0.05f);
    if (!initialized) snap_to(p, w);
    if (yaw_in != 0 || pitch_in != 0) {
        reframe_timer = 0;
        orbit(yaw_in * 88.f * dt, pitch_in * 44.f * dt);
    }
    if (mouse_orbit) {
        reframe_timer = 0;
        orbit(mdx * 200.f, -mdy * 140.f);
    }
    target_pitch_deg = clampf(target_pitch_deg, PITCH_MIN, PITCH_MAX);
    float ang_rate = reframe_timer > 0 ? 4.f : 12.f;
    reframe_timer = std::max(0.f, reframe_timer - dt);
    float k_ang = 1.f - std::exp(-ang_rate * dt), k_pos = 1.f - std::exp(-10.f * dt);
    yaw_deg += (target_yaw_deg - yaw_deg) * k_ang;
    pitch_deg = clampf(pitch_deg + (target_pitch_deg - pitch_deg) * k_ang, PITCH_MIN, PITCH_MAX);
    zoom += (target_zoom - zoom) * k_ang;
    focus = focus + (V3{p.x, p.y, p.z} - focus) * k_pos;
    auto b = w.camera_bounds(focus.x, focus.y, focus.z);
    if (b) return indoor_isometric_pose(focus, yaw_deg, pitch_deg, zoom, *b);
    float yr = yaw_deg * kDeg2Rad, pr = pitch_deg * kDeg2Rad;
    float dist = ISO_DIST / zoom, horiz = dist * std::cos(pr);
    CameraState cs;
    cs.position = {focus.x - horiz * std::sin(yr), focus.y + 0.8f + dist * std::sin(pr), focus.z - horiz * std::cos(yr)};
    cs.pitch_deg = std::atan2(cs.position.y - (focus.y + 0.55f), std::max(0.1f, horiz)) * kRad2Deg;
    cs.yaw_deg = yaw_deg;
    cs.fov_h = ISO_FOV;
    return cs;
}

}  // namespace mesa
