#include "scene.hpp"

#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace mesa {

static Color to_color(Rgb c, unsigned char a = 255) { return {c.r, c.g, c.b, a}; }
static Vector3 gl(V3 p) { return to_rl(p.x, p.y, p.z); }

static Color lerp_color(Color a, Color b, float t) {
    t = clampf(t, 0, 1);
    return {static_cast<unsigned char>(a.r + (b.r - a.r) * t), static_cast<unsigned char>(a.g + (b.g - a.g) * t),
            static_cast<unsigned char>(a.b + (b.b - a.b) * t), 255};
}

SceneLighting scene_lighting(const Game& g) {
    SceneLighting L;
    if (g.zone_kind() == ZoneKind::Interior) {
        L.sky = {34, 28, 26, 255};
        L.ambient = {0.92f, 0.82f, 0.70f};
        L.sun = {0.95f, 0.85f, 0.70f};
        L.sun_dir = {0.3f, 0.9f, 0.2f};
        L.fog_near = 40;
        L.fog_far = 120;
        return L;
    }
    if (g.zone_kind() == ZoneKind::Tomb) {
        std::string th = g.tomb() ? g.tomb()->theme : "";
        L.sky = th == "astral_realm" ? Color{18, 12, 40, 255} : th == "smugglers_grotto" ? Color{14, 26, 34, 255} : Color{20, 16, 14, 255};
        L.ambient = {0.80f, 0.72f, 0.66f};
        L.sun = {1.0f, 0.82f, 0.62f};
        L.sun_dir = {0.25f, 0.92f, 0.3f};
        L.fog_near = 22;
        L.fog_far = 60;
        return L;
    }
    // overworld day/night (one game hour per real minute)
    float h = g.day_time;
    float day = clampf(std::sin((h - 6.f) / 12.f * kPi) * 1.6f, 0.f, 1.f);  // 0 night .. 1 noon
    float dusk = clampf(1.f - std::fabs(h - 18.5f) / 1.6f, 0, 1) + clampf(1.f - std::fabs(h - 5.8f) / 1.4f, 0, 1);
    Color day_sky{142, 188, 226, 255}, night_sky{22, 30, 58, 255}, dusk_sky{236, 150, 110, 255};
    L.sky = lerp_color(lerp_color(night_sky, day_sky, day), dusk_sky, dusk * 0.55f);
    float sun_i = 0.30f + 0.70f * day;
    L.sun = {sun_i, sun_i * (0.92f + 0.04f * day), sun_i * (0.82f + 0.06f * day)};
    L.ambient = {0.38f + 0.24f * day, 0.42f + 0.24f * day, 0.60f + 0.14f * day};
    float az = (h / 24.f) * 2.f * kPi;
    L.sun_dir = {std::sin(az) * 0.5f + 0.25f, 0.55f + 0.4f * day, std::cos(az) * 0.4f - 0.3f};
    L.fog_near = 70;
    L.fog_far = 190;
    // biome tints for fog (a hint of the Python per-biome atmosphere)
    std::string b = g.overworld.biome_at(g.player.x, g.player.z);
    if (b == "fen" || b == "dark_forest") L.sky = lerp_color(L.sky, {86, 104, 88, 255}, 0.35f);
    else if (b == "caldera" || b == "badlands") L.sky = lerp_color(L.sky, {200, 140, 110, 255}, 0.25f);
    else if (b == "alpine" || b == "taiga") L.sky = lerp_color(L.sky, {200, 214, 232, 255}, 0.25f);
    else if (b == "hollow") L.sky = lerp_color(L.sky, {120, 98, 150, 255}, 0.3f);
    return L;
}

void draw_sky(const Game& g, const SceneLighting& L) {
    int w = GetScreenWidth(), h = GetScreenHeight();
    ClearBackground(L.sky);  // also clears the depth buffer
    if (g.zone_kind() != ZoneKind::Overworld) return;
    Color top{static_cast<unsigned char>(L.sky.r * 0.72f), static_cast<unsigned char>(L.sky.g * 0.80f),
              static_cast<unsigned char>(std::min(255.f, L.sky.b * 1.02f)), 255};
    DrawRectangleGradientV(0, 0, w, h, top, L.sky);
}

bool world_to_screen(const Renderer& r, V3 p, Vector2& out) {
    Camera3D c = r.camera();
    Vector3 q = to_rl(p.x, p.y, p.z);
    Vector3 f = Vector3Normalize(Vector3Subtract(c.target, c.position));
    if (Vector3DotProduct(Vector3Subtract(q, c.position), f) < 0.1f) return false;
    out = GetWorldToScreen(q, c);
    return true;
}

static RigAnim monster_anim(const Monster& m, float t) {
    RigAnim a;
    a.time_s = t + static_cast<float>(std::hash<std::string>{}(m.id) % 97) * 0.13f;
    a.walk_phase = m.walk_phase;
    a.speed_ratio = m.speed_ratio;
    if (!m.alive()) a.ko_t = clampf(m.death_timer / 0.42f, 0, 1);
    else if (m.cast_anim_timer >= 0) a.cast_t = m.cast_anim_timer;
    else if (m.attack_swing_timer > 0) a.attack_t = clampf(1.f - m.attack_swing_timer / 0.32f, 0, 1);
    return a;
}

static void draw_monsters(Renderer& r, const Game& g) {
    for (const auto& m : g.monsters) {
        const RigDef* rig = r.rig("monster:" + m.def->id);
        if (!rig) continue;
        Vector3 c = to_rl(m.x, m.y + 1.f, m.z);
        if (!r.visible(c, 3.f, 140.f)) continue;
        float s = 1.f;
        if (m.materialize_timer > 0) s = 1.f - m.materialize_timer / 0.8f;
        if (m.dissipating) s = clampf(m.dissipate_timer / 0.9f, 0.05f, 1.f);
        Mat4 root = ursina_local(m.x, m.y, m.z, 0, m.facing_deg, 0, s, s, s);
        Color tint = WHITE;
        float amt = 0;
        if (m.hit_flash_timer > 0) {
            tint = {255, 255, 255, 255};
            amt = 0.55f * (m.hit_flash_timer / 0.24f);
        } else if (m.stopped()) {
            tint = {150, 150, 160, 255};
            amt = 0.6f;
        } else if (m.enrage_timer > 0) {
            tint = {255, 60, 40, 255};
            amt = 0.25f;
        } else if (m.slow_timer > 0) {
            tint = {120, 140, 255, 255};
            amt = 0.25f;
        } else if (m.heal_fx_timer > 0) {
            tint = {140, 255, 160, 255};
            amt = 0.25f * (m.heal_fx_timer / 1.6f);
        } else if (m.is_locked) {
            tint = {120, 110, 90, 255};
            amt = 0.15f;
        }
        float alpha = 1.f;
        if (!m.alive() && m.death_timer > 0.8f) alpha = clampf(1.f - (m.death_timer - 0.8f) / 0.45f, 0, 1);
        if (m.dissipating) alpha = clampf(m.dissipate_timer / 0.9f, 0, 1);
        r.draw_rig(*rig, root, monster_anim(m, g.time_s), tint, amt, nullptr, alpha);
        if (m.alive() && !m.def->floats) r.draw_blob_shadow(to_rl(m.x, m.y, m.z), m.def->collision_radius * 1.4f, 0.8f);
        if (m.is_player_ally && m.alive())
            DrawCircle3D(to_rl(m.x, m.y + 0.05f, m.z), m.def->collision_radius + 0.25f, {1, 0, 0}, 90.f, {120, 230, 140, 200});
    }
}

// Held weapon / shield, placed exactly like assets/combat/visuals.py `_update_third_person_sword` (world-space
// sword pivot) and core/player.py `shield_l_piv` (child of the left arm pivot). Hidden while sheathed [Z].
static void draw_held_gear(Renderer& r, const Game& g, const RigDef& prig, const Mat4& root, const RigAnim& a,
                           const std::map<std::string, PivotPose>& ov, Color tint, float amt) {
    const Explorer& p = g.player;
    if (g.ko) return;
    if (auto sh = g.inventory.get_equipped("offhand")) {
        if (const RigDef* srig = r.rig("shield:" + sh->item_id)) {
            Mat4 arm = r.rig_node_world(prig, root, a, "arm_l_piv", &ov);
            r.draw_rig(*srig, arm * ursina_local(-0.02f, -0.34f, 0.04f, 0, 0, 0, 1, 1, 1), a, tint, amt);
        }
    }
    auto wi = g.inventory.get_equipped("weapon");
    bool busy = !g.gather.kind.empty() || g.fishing.phase != FishingState::Idle;
    if (!wi || !g.weapon_drawn || busy || !g.weapon) return;
    const RigDef* wrig = r.rig("weapon:" + wi->item_id);
    if (!wrig) return;
    const WeaponStats& w = *g.weapon;
    float t = g.time_s, f = p.facing_deg, rad = f * kDeg2Rad;
    float rx_ = std::cos(rad), rz_ = -std::sin(rad), fx = std::sin(rad), fz = std::cos(rad);
    bool dual = w.dual_wield, two_h = w.two_handed && !dual, swinging = g.swing_timer > 0;
    float prog = swinging ? 1.f - g.swing_timer / std::max(0.05f, g.swing_duration) : 0.f;
    float ease = 1.f - (1.f - prog) * (1.f - prog);
    auto place = [&](float side, float up, float fwd, float pitch, float yaw, float roll) {
        r.draw_rig(*wrig, ursina_local(p.x + rx_ * side + fx * fwd, p.y + up, p.z + rz_ * side + fz * fwd, pitch, yaw, roll, 1, 1, 1), a, tint, amt);
    };
    if (dual) {
        if (swinging) {
            place(0.28f, 0.90f, 0.42f, 6.f - 14.f * prog, f + 72.f - 152.f * ease, 16.f);
            place(-0.28f, 0.86f, 0.42f, 6.f - 14.f * prog, f - 72.f + 152.f * ease, -16.f);
        } else {
            float bob = std::sin(t * 3.2f) * 0.025f;
            place(0.40f, 0.76f + bob, 0.24f, 18.f, f + 8.f, 0.f);
            place(-0.40f, 0.76f - bob, 0.24f, 18.f, f - 8.f, 0.f);
        }
        return;
    }
    if (w.ranged) {
        if (swinging) {
            float kick = std::sin(prog * kPi);
            place(two_h ? 0.12f : 0.28f, 0.96f + 0.03f * kick, 0.42f - 0.10f * kick, -8.f * kick, f, 0.f);
        } else {
            float bob = std::sin(t * 3.f) * 0.025f;
            place(two_h ? 0.14f : 0.36f, 0.82f + bob, 0.26f, 12.f, f + (two_h ? 0.f : 4.f), 0.f);
        }
        return;
    }
    if (swinging) {
        if (w.is_mace) {
            place(two_h ? 0.05f : 0.26f, (two_h ? 1.42f : 1.36f) - 0.56f * ease, 0.22f + 0.34f * ease, -102.f + 140.f * ease, f + 6.f - 10.f * ease, 4.f);
        } else {
            place(two_h ? 0.04f : 0.28f, two_h ? 0.94f : 0.92f, 0.42f, 8.f - 18.f * prog, f - 78.f + 162.f * ease, 18.f);
        }
    } else if (two_h) {
        float bob = std::sin(t * 3.f) * 0.025f;
        place(0.f, 0.84f + bob, 0.40f, -88.f, f, 0.f);
    } else {
        float bob = std::sin(t * 3.f) * 0.03f;
        place(0.42f, 0.72f + bob, 0.16f, 34.f, f + 10.f, 0.f);
    }
}

// Explorer camps pitched with [B]: a little ridge tent + campfire (port stand-in for world_scene.spawn_player_camp).
static void draw_camps(Renderer& r, const Game& g) {
    if (g.zone_kind() != ZoneKind::Overworld) return;
    for (const auto& c : g.camps) {
        if (!r.visible(to_rl(c.x, c.y + 1, c.z), 3.f, 120.f)) continue;
        Mat4 base = ursina_local(c.x, c.y, c.z, 0, c.yaw, 0, 1, 1, 1);
        // tent behind the fire (two pitched canvas panels + ridge pole)
        r.draw_box(base * ursina_local(-0.55f, 0.62f, 1.4f, 0, 0, 38.f, 0.08f, 1.45f, 1.9f), {196, 160, 104, 255});
        r.draw_box(base * ursina_local(0.55f, 0.62f, 1.4f, 0, 0, -38.f, 0.08f, 1.45f, 1.9f), {176, 140, 88, 255});
        r.draw_box(base * ursina_local(0.f, 1.2f, 1.4f, 0, 0, 0, 0.08f, 0.08f, 2.0f), {92, 64, 40, 255});
        // fire ring + logs + flame
        for (int k = 0; k < 8; ++k) {
            float an = k * 0.785398f;
            r.draw_box(base * ursina_local(std::sin(an) * 0.42f, 0.08f, std::cos(an) * 0.42f, 0, an * 57.29578f, 0, 0.2f, 0.16f, 0.2f), {120, 116, 112, 255});
        }
        r.draw_box(base * ursina_local(0, 0.1f, 0, 0, 30.f, 0, 0.7f, 0.1f, 0.12f), {98, 62, 36, 255});
        r.draw_box(base * ursina_local(0, 0.12f, 0, 0, -40.f, 0, 0.7f, 0.1f, 0.12f), {90, 56, 32, 255});
        float fl = 0.85f + 0.15f * std::sin(g.time_s * 9.f + c.x);
        r.draw_box(base * ursina_local(0, 0.32f * fl, 0, 0, g.time_s * 40.f, 0, 0.28f, 0.42f * fl, 0.28f), {255, 150, 48, 255}, true);
        r.draw_box(base * ursina_local(0, 0.36f * fl, 0, 0, -g.time_s * 50.f, 0, 0.14f, 0.5f * fl, 0.14f), {255, 226, 120, 255}, true);
    }
}

static void draw_player(Renderer& r, const Game& g) {
    const RigDef* rig = r.rig("player");
    if (!rig) return;
    const Explorer& p = g.player;
    ExplorerPose ep = p.pose();
    std::map<std::string, PivotPose> ov{{"body_pivot", ep.body}, {"leg_l_piv", ep.leg_l}, {"leg_r_piv", ep.leg_r},
                                        {"arm_l_piv", ep.arm_l}, {"arm_r_piv", ep.arm_r}};
    if (g.cast_anim > 0) ov["arm_r_piv"].rot = {-120.f * std::sin(g.cast_anim / 0.45f * kPi), 0, 0};
    Mat4 root = ursina_local(p.x, p.y, p.z, 0, p.facing_deg, 0, 1, 1, 1);
    Color tint = WHITE;
    float amt = 0;
    if (g.hurt_grace > 0.35f && !g.ko) {
        tint = {255, 80, 70, 255};
        amt = 0.35f;
    } else if (g.effects.is_stopped()) {
        tint = {150, 150, 160, 255};
        amt = 0.55f;
    }
    RigAnim a;
    a.time_s = g.time_s;
    r.draw_rig(*rig, root, a, tint, amt, &ov);
    r.draw_blob_shadow(to_rl(p.x, p.ground_y, p.z), 0.45f, 0.9f);
    draw_held_gear(r, g, *rig, root, a, ov, tint, amt);
    // held shield indicator / weapon glint for equipped staves
    if (g.shield_raised) DrawCircle3D(to_rl(p.x, p.y + 0.06f, p.z), 0.9f, {1, 0, 0}, 90.f, {130, 190, 255, 160});
    // active ward / buff auras
    int ring = 0;
    for (const auto& kv : g.effects.active()) {
        const ActiveEffect& e = kv.second;
        float ph = std::fmod(g.time_s * 0.8f + ring * 0.33f, 1.f);
        Color c = to_color(e.color, static_cast<unsigned char>(170 * (1.f - ph)));
        DrawCircle3D(to_rl(p.x, p.y + 0.1f + ph * 2.0f, p.z), 0.75f - ph * 0.2f, {1, 0, 0}, 90.f, c);
        if (++ring > 3) break;
    }
}

static void draw_npcs(Renderer& r, const Game& g) {
    if (g.zone_kind() != ZoneKind::Overworld) return;
    for (const auto& n : g.npcs) {
        const RigDef* rig = r.rig(n.rig);
        if (!rig || !r.visible(to_rl(n.x, n.y + 1, n.z), 2.f, 120.f)) continue;
        RigAnim a;
        a.time_s = g.time_s;
        r.draw_rig(*rig, ursina_local(n.x, n.y, n.z, 0, n.facing, 0, 1, 1, 1), a);
        r.draw_blob_shadow(to_rl(n.x, n.y, n.z), 0.45f, 0.8f);
    }
    for (const auto& w : g.wanderers) {
        const RigDef* rig = r.rig(w.rig);
        if (!rig || !r.visible(to_rl(w.x, w.y + 1, w.z), 2.f, 110.f)) continue;
        RigAnim a;
        a.time_s = g.time_s;
        a.walk_phase = w.walk_phase;
        a.speed_ratio = w.speed_ratio;
        r.draw_rig(*rig, ursina_local(w.x, w.y, w.z, 0, w.facing, 0, 1, 1, 1), a);
        r.draw_blob_shadow(to_rl(w.x, w.y, w.z), 0.42f, 0.8f);
    }
}

static void draw_nodes(Renderer& r, const Game& g) {
    RigAnim a;
    a.time_s = g.time_s;
    if (g.zone_kind() == ZoneKind::Overworld) {
        for (const auto& h : g.herbs) {
            if (h.depleted) continue;
            const RigDef* rig = r.rig("herb:" + h.herb_id);
            if (!rig || !r.visible(to_rl(h.x, h.y, h.z), 1.f, 90.f)) continue;
            r.draw_rig(*rig, ursina_local(h.x, h.y, h.z, 0, h.rot, 0, h.scale, h.scale, h.scale), a);
        }
        for (const auto& o : g.ores) {
            const RigDef* rig = r.rig("ore:" + o.type);
            if (!rig || !r.visible(to_rl(o.x, o.y, o.z), 2.f, 110.f)) continue;
            bool dep = o.depleted_timer > 0;
            r.draw_rig(*rig, ursina_local(o.x, o.y, o.z, 0, o.rot, 0, o.scale, o.scale, o.scale), a, dep ? Color{60, 56, 52, 255} : WHITE,
                       dep ? 0.55f : 0.f);
        }
    } else if (g.zone_kind() == ZoneKind::Tomb && g.tomb()) {
        const TombRoom& room = g.tomb()->rooms[static_cast<size_t>(g.tomb_room())];
        for (const auto& o : room.ores)
            if (const RigDef* rig = r.rig("ore:" + o.type)) r.draw_rig(*rig, ursina_local(o.x, o.y, o.z, 0, o.rot, 0, o.scale, o.scale, o.scale), a);
    }
}

static void draw_effects(Renderer& r, const Game& g) {
    for (const auto& p : g.projectiles) {
        Vector3 c = gl(p.pos);
        r.draw_sphere(c, p.radius * 1.35f, to_color(p.color, 150));
        r.draw_sphere(c, p.radius * 0.7f, to_color(p.core));
        Vector3 tail = gl(p.pos - p.vel * 0.04f);
        r.draw_sphere(tail, p.radius * 0.8f, to_color(p.color, 90));
    }
    for (const auto& h : g.hazards) {
        float life = h.burst ? h.age / h.max_age : std::fmod(h.age * 0.8f, 1.f);
        float rad = h.burst ? h.radius * clampf(life * 1.6f, 0.1f, 1.f) : h.radius;
        Vector3 c = gl({h.pos.x, h.pos.y + 0.04f, h.pos.z});
        DrawCylinder(c, rad, rad, 0.03f, 28, to_color(h.color, h.burst ? static_cast<unsigned char>(200 * (1 - life)) : 200));
        DrawCircle3D({c.x, c.y + 0.05f, c.z}, rad * (0.4f + 0.6f * life), {1, 0, 0}, 90.f, to_color(h.core, 220));
        DrawCircle3D({c.x, c.y + 0.06f, c.z}, rad, {1, 0, 0}, 90.f, to_color(h.core, 255));
    }
    for (const auto& b : g.beams) {
        Vector3 a = gl(b.origin), t = gl(b.target);
        // jagged lightning: 5 jittered segments
        Vector3 prev = a;
        for (int i = 1; i <= 5; ++i) {
            float u = i / 5.f;
            Vector3 q = Vector3Lerp(a, t, u);
            if (i < 5) {
                float jx = std::sin(g.time_s * 41.f + i * 3.1f) * 0.25f, jy = std::cos(g.time_s * 37.f + i * 1.7f) * 0.25f;
                q.x += jx;
                q.y += jy;
            }
            DrawCylinderEx(prev, q, 0.05f, 0.05f, 5, to_color(b.core));
            DrawCylinderEx(prev, q, 0.12f, 0.12f, 6, to_color(b.color, 110));
            prev = q;
        }
    }
    for (const auto& d : g.item_drops) {
        Color c = d.item.rarity == "sacred" ? Color{255, 214, 96, 255}
                  : d.item.rarity == "renowned" ? Color{238, 136, 255, 255}
                  : d.item.rarity == "magic" ? Color{108, 188, 255, 255}
                                             : Color{226, 226, 226, 255};
        float bob = std::sin(g.time_s * 3.f + d.pos.x) * 0.06f;
        Mat4 m = ursina_local(d.pos.x, d.pos.y + 0.15f + bob, d.pos.z, 0, g.time_s * 90.f, 0, 0.34f, 0.34f, 0.34f);
        r.draw_box(m, c, true);
        DrawCircle3D(to_rl(d.pos.x, d.pos.y - 0.12f, d.pos.z), 0.42f, {1, 0, 0}, 90.f, {c.r, c.g, c.b, 160});
    }
    for (const auto& c : g.coin_drops) {
        Mat4 m = ursina_local(c.pos.x, c.pos.y + 0.05f, c.pos.z, 90, g.time_s * 240.f, 0, 0.22f, 0.04f, 0.22f);
        r.draw_box(m, {255, 206, 72, 255}, true);
    }
    if (g.fishing.phase != FishingState::Idle) {
        V3 b = g.fishing.bobber;
        float bob = g.fishing.phase == FishingState::Bite ? std::sin(g.time_s * 22.f) * 0.08f - 0.05f : std::sin(g.time_s * 2.f) * 0.03f;
        Vector3 bp = to_rl(b.x, b.y + 0.05f + bob, b.z);
        r.draw_sphere(bp, 0.09f, {230, 40, 40, 255}, false);
        float yaw = g.player.facing_deg * kDeg2Rad;
        DrawLine3D(to_rl(g.player.x + std::sin(yaw) * 0.9f, g.player.y + 2.1f, g.player.z + std::cos(yaw) * 0.9f), bp, {240, 240, 240, 200});
    }
}

void draw_game_world(Renderer& r, const Game& g, const Json& art_meta) {
    (void)art_meta;
    if (g.zone_kind() != ZoneKind::Overworld) {
        Camera3D c = r.camera();
        Vector3 pp = to_rl(g.player.x, g.player.y + 1.0f, g.player.z);
        float d = Vector3Distance(c.position, pp);
        r.set_near_cut(std::max(0.f, d - 3.2f), g.player.ground_y + 0.35f);
    } else {
        r.set_near_cut(0.f, 0.f);
    }
    switch (g.zone_kind()) {
        case ZoneKind::Overworld:
            r.draw_bundle_prefix(r.overworld, "terrain_", 330);
            r.draw_bundle_prefix(r.overworld, "prop_gnd_", 150);
            r.draw_bundle_prefix(r.overworld, "prop_lit_", 175);
            r.draw_bundle_prefix(r.overworld, "prop_unlit_", 175);
            r.draw_bundle_prefix(r.overworld, "static_", 1e9f);
            r.draw_bundle_prefix(r.overworld, "water_", 330);
            break;
        case ZoneKind::Interior:
            // Cutaway like the Python interiors' isometric camera: hide the storey above the player and the roof.
            r.set_clip_y(g.player.ground_y + 4.4f);
            r.draw_bundle_prefix(r.zones, g.zone_id() + "_", 1e9f);
            r.flush_transparent();
            r.set_clip_y(1e9f);
            break;
        case ZoneKind::Tomb:
            if (g.tomb()) {
                Bundle& b = r.tomb_bundle(g.tomb()->art_file);
                r.draw_bundle_prefix(b, "room_" + std::to_string(g.tomb_room()) + "_", 1e9f);
            }
            break;
    }
    draw_nodes(r, g);
    draw_npcs(r, g);
    draw_monsters(r, g);
    draw_player(r, g);
    draw_camps(r, g);
    draw_effects(r, g);
    r.flush_transparent();
    r.set_near_cut(0.f, 0.f);
    // tomb doors: sealed doors glow red, open ones green; overworld exit gold
    if (g.zone_kind() == ZoneKind::Tomb && g.tomb()) {
        const TombRoom& room = g.tomb()->rooms[static_cast<size_t>(g.tomb_room())];
        for (const auto& d : room.doors) {
            V2 w = room.door_world_pos(d.first);
            Color c = d.second == OVERWORLD_EXIT_ID ? Color{255, 214, 96, 200} : g.tomb_door_blocked(d.first) ? Color{255, 70, 60, 200} : Color{110, 230, 150, 200};
            float pulse = 0.85f + 0.15f * std::sin(g.time_s * 3.f);
            DrawCircle3D(to_rl(w.x, 0.05f, w.z), 1.1f * pulse, {1, 0, 0}, 90.f, c);
        }
        if (room.portal) {
            float pulse = 0.8f + 0.2f * std::sin(g.time_s * 2.f);
            DrawCylinder(to_rl(room.portal->x, 0.02f, room.portal->z), 1.6f * pulse, 1.6f * pulse, 0.04f, 32, {150, 110, 255, 170});
        }
    }
}

}  // namespace mesa
