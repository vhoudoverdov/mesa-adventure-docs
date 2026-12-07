#include "tavern_renderer.hpp"
#include "coord_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <raymath.h>
#include <rlgl.h>
#include <string>

namespace mesa::render {

namespace {

RGB to_rgb(logic::ColorRGB c) {
    return {c.r, c.g, c.b};
}

RGB darken(RGB c, int delta) {
    return {
        static_cast<uint8_t>(std::max(0, static_cast<int>(c.r) - delta)),
        static_cast<uint8_t>(std::max(0, static_cast<int>(c.g) - delta)),
        static_cast<uint8_t>(std::max(0, static_cast<int>(c.b) - delta)),
    };
}

RGB scale_rgb(RGB c, float mul, int min_v = 0, int max_v = 255) {
    auto cl = [&](float v) {
        return static_cast<uint8_t>(std::clamp(static_cast<int>(v), min_v, max_v));
    };
    return {cl(c.r * mul), cl(c.g * mul), cl(c.b * mul)};
}

} // namespace

void TavernRenderer::init(const logic::TavernWorldData& data) {
    lit_rig_.init();

    BoxBatchBuilder lit_b;
    BoxBatchBuilder unlit_b;
    lit_b.reserve_boxes(1100);
    unlit_b.reserve_boxes(220);

    build_architecture(data, lit_b, unlit_b);
    build_hinged_doors(data, lit_b);
    build_window_dioramas(data, lit_b, unlit_b);
    build_darts_and_dice_props(lit_b, unlit_b);

    lit_mesh_ = lit_b.upload_mesh();
    unlit_mesh_ = unlit_b.upload_mesh();

    BoxBatchBuilder cube_b;
    cube_b.reserve_boxes(1);
    cube_b.add_box_logical(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, {255, 255, 255}, 255);
    unit_cube_mesh_ = cube_b.upload_mesh();

    lit_mat_ = LoadMaterialDefault();
    lit_mat_.shader = lit_rig_.shader;

    unlit_mat_ = LoadMaterialDefault();
}

void TavernRenderer::unload() {
    UnloadMesh(lit_mesh_);
    UnloadMesh(unlit_mesh_);
    UnloadMesh(unit_cube_mesh_);
    lit_mat_.shader = Shader{};
    UnloadMaterial(lit_mat_);
    UnloadMaterial(unlit_mat_);
    lit_rig_.unload();
}

void TavernRenderer::build_architecture(
    const logic::TavernWorldData& data,
    BoxBatchBuilder& lit_b,
    BoxBatchBuilder& unlit_b
) {
    const float hx = logic::TAVERN_HALF_X;
    const float hz = logic::TAVERN_HALF_Z;
    const float y1 = logic::FLOOR1_Y;
    const float y2 = logic::FLOOR2_Y;
    const float cy = logic::CEIL_Y;

    constexpr RGB wood_plank_alt{ 98,  64,  40};
    constexpr RGB timber_dark   { 68,  44,  28};
    constexpr RGB timber_mid    {118,  78,  48};
    constexpr RGB timber_warm   {146,  98,  58};
    constexpr RGB plaster_warm  {218, 202, 174};
    constexpr RGB stone_dark    { 76,  78,  86};
    constexpr RGB stone_mid     {102, 106, 114};
    constexpr RGB iron_col      { 44,  46,  52};
    constexpr RGB candle_glow   {255, 212, 102};
    constexpr RGB win_glow      {255, 206, 112};

    // 1. Ground floor slab & crimson tartan pub carpet
    lit_b.add_box_logical(0.0f, y1 - 0.25f, 0.0f, hx * 2.0f + 1.2f, 0.50f, hz * 2.0f + 1.2f, timber_dark);
    lit_b.add_box_logical(0.0f, y1 + 0.006f, 0.0f, hx * 2.0f - 0.1f, 0.02f, hz * 2.0f - 0.1f, wood_plank_alt);
    add_tartan_carpet(lit_b, 0.0f, y1 + 0.022f, 0.0f, hx * 2.0f - 1.1f, hz * 2.0f - 1.1f);

    // 2. Outer 2-story perimeter walls, wainscoting, exit door, pilasters, ceiling beams
    const float wall_h = cy + 0.4f;
    lit_b.add_box_logical(0.0f, wall_h * 0.5f,  hz + 0.3f, hx * 2.0f + 1.2f, wall_h, 0.6f, plaster_warm);
    lit_b.add_box_logical(0.0f, wall_h * 0.5f, -hz - 0.3f, hx * 2.0f + 1.2f, wall_h, 0.6f, plaster_warm);
    lit_b.add_box_logical( hx + 0.3f, wall_h * 0.5f, 0.0f, 0.6f, wall_h, hz * 2.0f + 1.2f, plaster_warm);
    lit_b.add_box_logical(-hx - 0.3f, wall_h * 0.5f, 0.0f, 0.6f, wall_h, hz * 2.0f + 1.2f, plaster_warm);

    lit_b.add_box_logical(0.0f, 0.65f,  hz - 0.02f, hx * 2.0f, 1.3f, 0.14f, timber_dark);
    lit_b.add_box_logical(0.0f, 0.65f, -hz + 0.02f, hx * 2.0f, 1.3f, 0.14f, timber_dark);
    lit_b.add_box_logical( hx - 0.02f, 0.65f, 0.0f, 0.14f, 1.3f, hz * 2.0f, timber_dark);
    lit_b.add_box_logical(-hx + 0.02f, 0.65f, 0.0f, 0.14f, 1.3f, hz * 2.0f, timber_dark);

    // Heavy Front Exit Door on South Wall
    lit_b.add_box_logical(0.0f, 1.55f, -hz + 0.08f, 2.40f, 3.10f, 0.24f, timber_dark);
    lit_b.add_box_logical(0.0f, 1.48f, -hz + 0.16f, 1.92f, 2.86f, 0.16f, {94, 58, 34});
    lit_b.add_box_logical(0.62f, 1.35f, -hz + 0.26f, 0.14f, 0.18f, 0.10f, {222, 182, 74});
    unlit_b.add_box_logical(0.0f, 3.25f, -hz + 0.35f, 0.52f, 0.32f, 0.22f, win_glow);

    // Ground-floor warm interior windows on South wall
    for (float wx : {-6.5f, 6.5f}) {
        lit_b.add_box_logical(wx, 2.25f, -hz + 0.06f, 2.20f, 1.35f, 0.14f, timber_dark);
        unlit_b.add_box_logical(wx, 2.25f, -hz + 0.12f, 1.85f, 1.05f, 0.08f, win_glow);
    }

    // Exposed vertical timber pilasters
    for (float px : {-11.8f, -6.0f, 0.0f, 6.0f, 11.8f}) {
        lit_b.add_box_logical(px, wall_h * 0.5f,  hz - 0.08f, 0.34f, wall_h, 0.30f, timber_dark);
        lit_b.add_box_logical(px, wall_h * 0.5f, -hz + 0.08f, 0.34f, wall_h, 0.30f, timber_dark);
    }

    // Roof ceiling slab & rafters at CEIL_Y
    lit_b.add_box_logical(0.0f, cy + 0.25f, 0.0f, hx * 2.0f + 1.2f, 0.50f, hz * 2.0f + 1.2f, timber_dark);
    for (float bx : {-9.0f, -4.5f, 0.0f, 4.5f, 9.0f}) {
        lit_b.add_box_logical(bx, cy - 0.18f, 0.0f, 0.34f, 0.36f, hz * 2.0f, timber_mid);
    }

    // 3. Ground floor: East Tavern Bar Counter, barstools, mugs, back-bar kegs & bottles
    lit_b.add_box_logical(7.30f, 0.56f, 0.0f, 0.95f, 1.12f, 9.4f, timber_mid);
    lit_b.add_box_logical(7.30f, 1.15f, 0.0f, 1.22f, 0.12f, 9.7f, timber_dark);
    lit_b.add_box_logical(9.60f, 0.56f, -4.55f, 4.4f, 1.12f, 0.85f, timber_mid);
    lit_b.add_box_logical(9.60f, 1.15f, -4.55f, 4.5f, 0.12f, 1.08f, timber_dark);
    lit_b.add_box_logical(9.60f, 0.56f,  4.55f, 4.4f, 1.12f, 0.85f, timber_mid);
    lit_b.add_box_logical(9.60f, 1.15f,  4.55f, 4.5f, 0.12f, 1.08f, timber_dark);

    for (float sz : {-3.2f, -1.6f, 0.0f, 1.6f, 3.2f}) {
        lit_b.add_box_logical(6.25f, 0.36f, sz, 0.14f, 0.72f, 0.14f, timber_dark);
        lit_b.add_box_logical(6.25f, 0.74f, sz, 0.48f, 0.10f, 0.48f, timber_warm);
    }
    for (float mz : {-2.8f, -0.9f, 1.2f, 2.7f}) {
        lit_b.add_box_logical(7.18f, 1.32f, mz, 0.16f, 0.22f, 0.16f, {178, 146, 86});
    }
    lit_b.add_box_logical(11.35f, 1.45f, 0.0f, 0.95f, 2.90f, 7.6f, timber_dark);
    for (float kz : {-2.4f, -0.8f, 0.8f, 2.4f}) {
        lit_b.add_box_logical(11.15f, 0.62f, kz, 0.68f, 0.86f, 0.68f, timber_warm);
        lit_b.add_box_logical(11.15f, 0.44f, kz, 0.72f, 0.07f, 0.72f, iron_col);
        lit_b.add_box_logical(11.15f, 0.82f, kz, 0.72f, 0.07f, 0.72f, iron_col);
        lit_b.add_box_logical(11.12f, 1.78f, kz - 0.22f, 0.16f, 0.34f, 0.16f, {72, 148, 92});
        lit_b.add_box_logical(11.12f, 1.76f, kz + 0.20f, 0.16f, 0.30f, 0.16f, {192, 124, 54});
    }
    unlit_b.add_box_logical(10.95f, 2.65f, -2.0f, 0.18f, 0.24f, 0.18f, candle_glow);
    unlit_b.add_box_logical(10.95f, 2.65f,  2.0f, 0.18f, 0.24f, 0.18f, candle_glow);

    // Roaring Stone Hearth on North wall
    lit_b.add_box_logical(0.0f, 2.10f, 8.95f, 4.8f, 4.20f, 1.10f, stone_mid);
    lit_b.add_box_logical(0.0f, 0.95f, 8.46f, 2.5f, 1.85f, 0.20f, {26, 20, 18});
    lit_b.add_box_logical(0.0f, 2.05f, 8.22f, 5.1f, 0.24f, 1.55f, timber_dark);
    lit_b.add_box_logical(0.0f, 0.16f, 8.05f, 5.2f, 0.32f, 1.65f, stone_dark);
    lit_b.add_box_logical(-0.38f, 0.34f, 8.18f, 0.95f, 0.22f, 0.24f, timber_dark, 255, {0.0f,  18.0f, 0.0f});
    lit_b.add_box_logical( 0.38f, 0.34f, 8.18f, 0.95f, 0.22f, 0.24f, timber_mid,  255, {0.0f, -22.0f, 0.0f});
    for (float cx_m : {-1.6f, 1.6f}) {
        lit_b.add_box_logical(cx_m, 2.30f, 8.05f, 0.12f, 0.26f, 0.12f, {242, 232, 206});
        unlit_b.add_box_logical(cx_m, 2.48f, 8.05f, 0.10f, 0.14f, 0.10f, candle_glow);
    }

    // Wooden Tavern Notice Board just East of hearth
    const float nb_x = 4.6f, nb_y = 1.85f, nb_z = hz - 0.10f;
    lit_b.add_box_logical(nb_x, nb_y, nb_z, 2.20f, 1.38f, 0.12f, timber_dark);
    lit_b.add_box_logical(nb_x, nb_y, nb_z - 0.05f, 1.96f, 1.14f, 0.06f, {138, 96, 58});
    constexpr float flyers[3][3] = {{-0.58f, 0.06f, -4.0f}, {0.0f, -0.04f, 3.0f}, {0.58f, 0.04f, -2.0f}};
    for (const auto& fl : flyers) {
        lit_b.add_box_logical(nb_x + fl[0], nb_y + fl[1], nb_z - 0.09f, 0.48f, 0.62f, 0.03f, {242, 228, 194}, 255, {0.0f, 0.0f, fl[2]});
        lit_b.add_box_logical(nb_x + fl[0], nb_y + fl[1] + 0.24f, nb_z - 0.11f, 0.09f, 0.09f, 0.04f, {198, 48, 44});
    }
    unlit_b.add_box_logical(nb_x, nb_y + 0.80f, nb_z - 0.14f, 0.28f, 0.14f, 0.14f, candle_glow);

    // 4 Communal Dining Tables & Benches
    for (const auto& t : data.tables()) {
        lit_b.add_box_logical(t.cx, 0.84f, t.cz, t.half_w * 2.0f, 0.12f, t.half_d * 2.0f, timber_warm);
        for (float lx : {-t.half_w + 0.2f, t.half_w - 0.2f}) {
            for (float lz : {-t.half_d + 0.2f, t.half_d - 0.2f}) {
                lit_b.add_box_logical(t.cx + lx, 0.40f, t.cz + lz, 0.14f, 0.80f, 0.14f, timber_dark);
            }
        }
        for (float bside : {-t.half_d - 0.38f, t.half_d + 0.38f}) {
            lit_b.add_box_logical(t.cx, 0.44f, t.cz + bside, t.half_w * 1.85f, 0.09f, 0.36f, timber_mid);
            lit_b.add_box_logical(t.cx - t.half_w * 0.7f, 0.22f, t.cz + bside, 0.12f, 0.44f, 0.30f, timber_dark);
            lit_b.add_box_logical(t.cx + t.half_w * 0.7f, 0.22f, t.cz + bside, 0.12f, 0.44f, 0.30f, timber_dark);
        }
        if (std::abs(t.cx - (-3.6f)) < 0.2f && std::abs(t.cz - 1.8f) < 0.2f) {
            lit_b.add_box_logical(t.cx - 1.08f, 0.99f, t.cz - 0.50f, 0.16f, 0.20f, 0.16f, {176, 148, 92});
            lit_b.add_box_logical(t.cx + 1.08f, 0.99f, t.cz + 0.46f, 0.16f, 0.20f, 0.16f, {168, 172, 180});
            lit_b.add_box_logical(t.cx + 1.08f, 1.02f, t.cz - 0.52f, 0.10f, 0.22f, 0.10f, {242, 232, 206});
            unlit_b.add_box_logical(t.cx + 1.08f, 1.18f, t.cz - 0.52f, 0.11f, 0.14f, 0.11f, candle_glow);
        } else {
            lit_b.add_box_logical(t.cx - 0.55f, 0.99f, t.cz + 0.18f, 0.16f, 0.20f, 0.16f, {176, 148, 92});
            lit_b.add_box_logical(t.cx + 0.62f, 0.99f, t.cz - 0.22f, 0.16f, 0.20f, 0.16f, {168, 172, 180});
            lit_b.add_box_logical(t.cx + 0.08f, 0.93f, t.cz + 0.05f, 0.44f, 0.06f, 0.34f, {214, 178, 112});
            lit_b.add_box_logical(t.cx - 0.05f, 1.02f, t.cz - 0.05f, 0.10f, 0.22f, 0.10f, {242, 232, 206});
            unlit_b.add_box_logical(t.cx - 0.05f, 1.18f, t.cz - 0.05f, 0.11f, 0.14f, 0.11f, candle_glow);
        }
    }

    // 3 Ground-Floor Hanging Wrought-Iron Chandeliers
    constexpr float ch_pos[3][2] = {{-1.8f, -1.8f}, {2.0f, 0.4f}, {-1.5f, 4.2f}};
    for (const auto& ch : ch_pos) {
        lit_b.add_box_logical(ch[0], y2 - 0.62f, ch[1], 0.08f, 0.85f, 0.08f, iron_col);
        lit_b.add_box_logical(ch[0], y2 - 1.02f, ch[1], 1.55f, 0.10f, 0.14f, iron_col);
        lit_b.add_box_logical(ch[0], y2 - 1.02f, ch[1], 0.14f, 0.10f, 1.55f, iron_col);
        constexpr float offs[4][2] = {{-0.70f, 0.0f}, {0.70f, 0.0f}, {0.0f, -0.70f}, {0.0f, 0.70f}};
        for (const auto& o : offs) {
            unlit_b.add_box_logical(ch[0] + o[0], y2 - 0.86f, ch[1] + o[1], 0.14f, 0.20f, 0.14f, candle_glow);
        }
    }

    // 4. 14-Step West Timber Staircase (y = 0.0 at z = -2.2 -> y = 4.2 at z = +6.2)
    constexpr int n_steps = 14;
    const float stair_cx = (logic::STAIR_X_MIN + logic::STAIR_X_MAX) * 0.5f;
    const float stair_w = (logic::STAIR_X_MAX - logic::STAIR_X_MIN);
    const float dz_step = (logic::STAIR_Z_TOP - logic::STAIR_Z_BOTTOM) / static_cast<float>(n_steps);
    const float dy_step = (y2 - y1) / static_cast<float>(n_steps);
    for (int s = 0; s < n_steps; ++s) {
        const float sy = y1 + (static_cast<float>(s) + 0.5f) * dy_step;
        const float sz = logic::STAIR_Z_BOTTOM + (static_cast<float>(s) + 0.5f) * dz_step;
        lit_b.add_box_logical(stair_cx, sy * 0.5f, sz, stair_w, sy, dz_step + 0.04f, timber_dark);
        lit_b.add_box_logical(stair_cx, static_cast<float>(s + 1) * dy_step - 0.04f, sz, stair_w + 0.08f, 0.09f, dz_step + 0.08f, timber_warm);
    }
    for (int s : {0, 4, 8, 12, 14}) {
        const float py = y1 + static_cast<float>(s) * dy_step;
        const float pz = logic::STAIR_Z_BOTTOM + static_cast<float>(s) * dz_step;
        lit_b.add_box_logical(logic::STAIR_X_MAX + 0.04f, py + 0.55f, pz, 0.14f, 1.10f, 0.14f, timber_dark);
    }

    // 5. Second-Floor Decks, Guardrails, Tartan Hallway Runner, Lanterns & 6 Guest Rooms
    const float east_w = (hx + 0.2f) - logic::STAIR_X_MAX;
    const float east_cx = (logic::STAIR_X_MAX + hx + 0.2f) * 0.5f;
    lit_b.add_box_logical(east_cx, y2 - 0.14f, 0.0f, east_w, 0.28f, hz * 2.0f, timber_mid);

    const float land_w = logic::STAIR_X_MAX - (-hx);
    const float land_cx = (-hx + logic::STAIR_X_MAX) * 0.5f;
    const float land_d = hz - logic::STAIR_Z_TOP;
    const float land_cz = (logic::STAIR_Z_TOP + hz) * 0.5f;
    lit_b.add_box_logical(land_cx, y2 - 0.14f, land_cz, land_w, 0.28f, land_d, timber_mid);

    const float rail_len = logic::STAIR_Z_TOP - (-2.0f);
    const float rail_cz = (-2.0f + logic::STAIR_Z_TOP) * 0.5f;
    lit_b.add_box_logical(logic::STAIR_X_MAX + 0.06f, y2 + 0.92f, rail_cz, 0.14f, 0.12f, rail_len, timber_dark);
    for (float rz : {-2.0f, 0.0f, 2.0f, 4.0f, 6.2f}) {
        lit_b.add_box_logical(logic::STAIR_X_MAX + 0.06f, y2 + 0.46f, rz, 0.14f, 0.92f, 0.14f, timber_dark);
    }
    lit_b.add_box_logical(-7.8f, y2 + 0.92f, -2.0f, 2.40f, 0.12f, 0.14f, timber_dark);
    for (float rx_r : {-8.4f, -7.2f}) {
        lit_b.add_box_logical(rx_r, y2 + 0.46f, -2.0f, 0.12f, 0.92f, 0.12f, timber_dark);
    }

    add_tartan_carpet(lit_b, 1.4f, y2 + 0.022f, 0.0f, 19.0f, 1.95f, 1.35f);

    for (float hlx : {-7.8f, -3.6f, 2.6f, 8.8f}) {
        lit_b.add_box_logical(hlx, cy - 0.42f, 0.0f, 0.08f, 0.55f, 0.08f, iron_col);
        unlit_b.add_box_logical(hlx, cy - 0.72f, 0.0f, 0.28f, 0.28f, 0.28f, candle_glow);
    }

    const float rm_h = cy - y2;
    const float rm_cy = y2 + rm_h * 0.5f;
    for (float wx : {-6.6f, -0.5f, 5.7f}) {
        lit_b.add_box_logical(wx, rm_cy,  5.75f, 0.22f, rm_h, 7.5f, plaster_warm);
        lit_b.add_box_logical(wx, rm_cy, -5.75f, 0.22f, rm_h, 7.5f, plaster_warm);
    }

    const float door_h = 2.65f;
    for (const auto& rm : data.rooms()) {
        const float wz = rm.door_z;
        const float dl = rm.door_x - 0.90f;
        const float dr = rm.door_x + 0.90f;
        if (dl > rm.min_x + 0.05f) {
            lit_b.add_box_logical((rm.min_x + dl) * 0.5f, rm_cy, wz, dl - rm.min_x, rm_h, 0.22f, plaster_warm);
        }
        if (rm.max_x > dr + 0.05f) {
            lit_b.add_box_logical((dr + rm.max_x) * 0.5f, rm_cy, wz, rm.max_x - dr, rm_h, 0.22f, plaster_warm);
        }
        const float hdr_h = std::max(0.4f, rm_h - door_h);
        lit_b.add_box_logical(rm.door_x, y2 + door_h + hdr_h * 0.5f, wz, 1.84f, hdr_h, 0.22f, plaster_warm);
        lit_b.add_box_logical(dl, y2 + door_h * 0.5f, wz, 0.14f, door_h, 0.28f, timber_dark);
        lit_b.add_box_logical(dr, y2 + door_h * 0.5f, wz, 0.14f, door_h, 0.28f, timber_dark);
        lit_b.add_box_logical(rm.door_x, y2 + door_h + 0.07f, wz, 2.02f, 0.16f, 0.30f, timber_dark);
        const float plaque_z = (rm.door_facing == 'S') ? (wz - 0.16f) : (wz + 0.16f);
        lit_b.add_box_logical(rm.door_x, y2 + door_h + 0.28f, plaque_z, 0.58f, 0.24f, 0.06f, {212, 174, 72});

        // Room Bed (frame, headboard, footboard, mattress, colorful quilt, pillow)
        const float bx = rm.bed_pos.x;
        const float bz = rm.bed_pos.z;
        const float head_z = (rm.door_facing == 'S') ? (bz + 1.05f) : (bz - 1.05f);
        const float foot_z = (rm.door_facing == 'S') ? (bz - 1.05f) : (bz + 1.05f);
        const float pillow_z = (rm.door_facing == 'S') ? (bz + 0.72f) : (bz - 0.72f);
        const float quilt_z = (rm.door_facing == 'S') ? (bz - 0.20f) : (bz + 0.20f);
        const RGB quilt_col = to_rgb(rm.quilt_rgb);

        lit_b.add_box_logical(bx, y2 + 0.24f, bz, 1.58f, 0.32f, 2.25f, timber_dark);
        lit_b.add_box_logical(bx, y2 + 0.72f, head_z, 1.64f, 1.15f, 0.14f, timber_mid);
        lit_b.add_box_logical(bx, y2 + 0.44f, foot_z, 1.62f, 0.62f, 0.12f, timber_mid);
        lit_b.add_box_logical(bx, y2 + 0.46f, bz, 1.44f, 0.22f, 2.04f, {238, 232, 218});
        lit_b.add_box_logical(bx, y2 + 0.54f, quilt_z, 1.48f, 0.16f, 1.50f, quilt_col);
        lit_b.add_box_logical(bx, y2 + 0.62f, pillow_z, 1.02f, 0.18f, 0.44f, {248, 244, 236});

        // Room Traveler's Chest
        const float cx_c = rm.chest_pos.x;
        const float cz_c = rm.chest_pos.z;
        lit_b.add_box_logical(cx_c, y2 + 0.34f, cz_c, 1.06f, 0.66f, 0.70f, timber_warm);
        lit_b.add_box_logical(cx_c, y2 + 0.70f, cz_c, 1.10f, 0.14f, 0.74f, timber_mid);
        lit_b.add_box_logical(cx_c - 0.36f, y2 + 0.38f, cz_c, 0.09f, 0.74f, 0.76f, iron_col);
        lit_b.add_box_logical(cx_c + 0.36f, y2 + 0.38f, cz_c, 0.09f, 0.74f, 0.76f, iron_col);
        const float clasp_z = (rm.door_facing == 'S') ? (cz_c - 0.38f) : (cz_c + 0.38f);
        lit_b.add_box_logical(cx_c, y2 + 0.58f, clasp_z, 0.16f, 0.18f, 0.06f, {226, 186, 74});

        // Room Bedside Nightstand + Candle
        const float nx_t = rm.nightstand_pos.x;
        const float nz_t = rm.nightstand_pos.z;
        lit_b.add_box_logical(nx_t, y2 + 0.34f, nz_t, 0.66f, 0.68f, 0.66f, timber_mid);
        lit_b.add_box_logical(nx_t, y2 + 0.70f, nz_t, 0.72f, 0.08f, 0.72f, timber_dark);
        lit_b.add_box_logical(nx_t, y2 + 0.84f, nz_t, 0.10f, 0.22f, 0.10f, {242, 232, 206});
        unlit_b.add_box_logical(nx_t, y2 + 1.00f, nz_t, 0.11f, 0.14f, 0.11f, candle_glow);

        // Room Center Rug
        lit_b.add_box_logical((rm.min_x + rm.max_x) * 0.5f, y2 + 0.02f, (rm.min_z + rm.max_z) * 0.5f, 2.4f, 0.025f, 2.2f, quilt_col);
    }

    // 6. Old-World Pub Wall Curiosities, Moose Trophy, Shelves, Plates, Sconces, Garlands & Paintings
    add_antler_trophy(lit_b, {0.0f, y1 + 3.12f, 8.42f});

    add_curio_shelf(lit_b, {-7.8f, y1 + 3.18f,  hz - 0.14f}, 'S', 4.6f, 1);
    add_curio_shelf(lit_b, { 8.6f, y1 + 3.18f,  hz - 0.14f}, 'S', 4.4f, 2);
    add_curio_shelf(lit_b, {-3.4f, y1 + 3.12f, -hz + 0.14f}, 'N', 3.4f, 3);
    add_curio_shelf(lit_b, { 3.4f, y1 + 3.12f, -hz + 0.14f}, 'N', 3.4f, 4);
    add_curio_shelf(lit_b, {-hx + 0.14f, y1 + 3.12f, -5.6f}, 'E', 4.2f, 5);
    add_curio_shelf(lit_b, { hx - 0.14f, y1 + 3.12f, -6.8f}, 'W', 3.6f, 6);
    add_curio_shelf(lit_b, { hx - 0.14f, y1 + 3.12f,  6.8f}, 'W', 3.6f, 7);

    add_curio_shelf(lit_b, {-4.6f, y1 + 2.88f,  hz - 0.14f}, 'S', 2.2f, 11, true);
    add_curio_shelf(lit_b, { 3.3f, y1 + 2.55f, -hz + 0.14f}, 'N', 2.4f, 12, true);
    add_curio_shelf(lit_b, {-hx + 0.14f, y1 + 2.86f, -5.6f}, 'E', 2.1f, 13, true);

    lit_b.add_box_logical(-3.3f, y1 + 2.25f, -hz + 0.08f, 1.85f, 0.44f, 0.07f, timber_dark);
    lit_b.add_box_logical(-3.3f, y1 + 2.25f, -hz + 0.12f, 1.62f, 0.24f, 0.03f, {186, 152, 86});

    struct PlateDef { float x, y, z; char fac; RGB col; };
    const PlateDef plates[] = {
        {-2.85f, y1 + 2.48f,  hz - 0.07f, 'S', {196, 158, 72}},
        {-2.85f, y1 + 1.98f,  hz - 0.07f, 'S', {158, 166, 178}},
        {-2.85f, y1 + 1.52f,  hz - 0.07f, 'S', {184, 118, 66}},
        {-3.95f, y1 + 1.72f, -hz + 0.07f, 'N', {196, 158, 72}},
        {-2.65f, y1 + 1.72f, -hz + 0.07f, 'N', {162, 168, 180}},
        { 3.30f, y1 + 1.88f, -hz + 0.07f, 'N', {188, 122, 68}},
        {-hx + 0.07f, y1 + 2.30f, -3.55f, 'E', {196, 158, 72}},
        {-hx + 0.07f, y1 + 1.76f, -3.55f, 'E', {160, 168, 180}},
        { hx - 0.07f, y1 + 2.22f, -6.80f, 'W', {196, 158, 72}},
        { hx - 0.07f, y1 + 2.22f,  6.80f, 'W', {162, 168, 180}},
    };
    for (const auto& pl : plates) {
        add_wall_plate(lit_b, {pl.x, pl.y, pl.z}, pl.fac, pl.col);
    }

    struct SconceDef { float x, y, z; char fac; };
    const SconceDef sconces[] = {
        {-6.00f, y1 + 2.45f,  hz - 0.12f, 'S'},
        { 2.80f, y1 + 2.45f,  hz - 0.12f, 'S'},
        {-1.85f, y1 + 2.45f, -hz + 0.12f, 'N'},
        { 1.85f, y1 + 2.45f, -hz + 0.12f, 'N'},
        {-hx + 0.12f, y1 + 2.45f, -7.80f, 'E'},
        { hx - 0.12f, y1 + 2.45f, -5.20f, 'W'},
        { hx - 0.12f, y1 + 2.45f,  5.20f, 'W'},
        {-0.50f, y2 + 2.38f,  1.86f,      'S'},
        { 5.70f, y2 + 2.38f, -1.86f,      'N'},
    };
    for (const auto& sc : sconces) {
        add_wall_sconce(lit_b, unlit_b, {sc.x, sc.y, sc.z}, sc.fac);
    }

    add_pub_garland(lit_b, {-4.6f, y1 + 3.62f,  hz - 0.18f}, 'S', 4.6f);
    add_pub_garland(lit_b, { 0.0f, y1 + 2.20f,  7.55f},      'S', 4.4f);
    add_pub_garland(lit_b, { 0.0f, y1 + 3.55f, -hz + 0.18f}, 'N', 5.6f);
    add_pub_garland(lit_b, {-hx + 0.18f, y1 + 3.58f, -5.6f}, 'E', 4.8f);

    add_framed_painting(lit_b, { 5.70f, y2 + 1.88f,  1.87f},      'S', "alpine_peaks",     1.64f, 1.10f);
    add_framed_painting(lit_b, {-0.50f, y2 + 1.88f, -1.87f},      'N', "coral_schooner",   1.64f, 1.10f);
    add_curio_shelf(lit_b, {-0.50f, y2 + 1.75f,  1.82f}, 'S', 1.75f, 21, true);
    add_curio_shelf(lit_b, { 5.70f, y2 + 1.75f, -1.82f}, 'N', 1.75f, 22, true);

    add_framed_painting(lit_b, {-4.60f, y1 + 2.02f, hz - 0.06f},  'S', "lantern_fen",      1.76f, 1.12f);
    add_framed_painting(lit_b, {-hx + 0.06f, y1 + 2.02f, -5.60f}, 'E', "crownwatch_spire", 1.68f, 1.10f);
}

void TavernRenderer::build_hinged_doors(const logic::TavernWorldData& data, BoxBatchBuilder& lit_b) {
    constexpr float door_h = 2.58f;
    constexpr RGB timber_panel{112, 70, 42};
    constexpr RGB timber_frame{ 78, 48, 28};
    constexpr RGB brass       {224, 184, 72};

    for (const auto& door : data.doors()) {
        const float hx = door.x - door.width * 0.5f + 0.04f;
        const float hz = door.z;
        const float w = door.width - 0.08f;
        const float max_ang = (door.facing == 'S') ? -92.0f : 92.0f;
        const float yaw_deg = door.open_progress * max_ang;
        const float rad = yaw_deg * kDegToRad;
        const float cs = std::cos(rad);
        const float sn = std::sin(rad);

        auto add_door_part = [&](float lx, float ly, float sx, float sy, float sz, RGB col) {
            // Rotate local offset (lx, 0) around Y in logical space:
            //   Entity.rotation_y = yaw_deg rotates +Z -> +X, so +X rotates -> -Z:
            //   wx = hx + lx * cos(yaw), wz = hz - lx * sin(yaw)
            const float wx = hx + lx * cs;
            const float wz = hz - lx * sn;
            lit_b.add_box_logical(wx, logic::FLOOR2_Y + ly, wz, sx, sy, sz, col, 255, {0.0f, yaw_deg, 0.0f});
        };

        add_door_part(w * 0.5f, door_h * 0.5f, w, door_h, 0.12f, timber_panel);
        for (float ry : {0.45f, 1.32f, 2.20f}) {
            add_door_part(w * 0.5f, ry, w - 0.14f, 0.14f, 0.16f, timber_frame);
        }
        add_door_part(w - 0.24f, 1.18f, 0.12f, 0.12f, 0.26f, brass);
    }
}

void TavernRenderer::build_window_dioramas(
    const logic::TavernWorldData& data,
    BoxBatchBuilder& lit_b,
    BoxBatchBuilder& unlit_b
) {
    for (const auto& win : data.windows()) {
        const float root_x = win.x;
        const float root_y = logic::FLOOR2_Y + 1.85f;
        const float root_z = win.z;
        const float sign = (win.facing == 'S') ? -1.0f : 1.0f; // facing='S' has rotation_y = 180 deg

        auto wbox = [&](BoxBatchBuilder& b, float lx, float ly, float lz, float sx, float sy, float sz, RGB col) {
            b.add_box_logical(root_x + sign * lx, root_y + ly, root_z + sign * lz, sx, sy, sz, col);
        };

        // 1. Sky backdrop + sun disc + puffy clouds
        wbox(unlit_b, 0.0f,  0.28f, 0.055f, 1.78f, 0.58f, 0.02f, { 62, 134, 218});
        wbox(unlit_b, 0.0f, -0.08f, 0.062f, 1.78f, 0.48f, 0.02f, {184, 220, 246});
        wbox(unlit_b, 0.25f, 0.30f, 0.082f, 0.15f, 0.15f, 0.02f, {255, 238, 158});
        wbox(unlit_b, -0.36f, 0.34f, 0.095f, 0.32f, 0.072f, 0.02f, {248, 250, 254});
        wbox(unlit_b, -0.31f, 0.38f, 0.097f, 0.20f, 0.052f, 0.02f, {252, 253, 255});

        // 2. Six distinct room-specific landscapes (`TavernWindowVisual`, Rooms 101-106)
        const int rnum = win.room_number;
        if (rnum == 101) {
            constexpr float peaks[3][3] = {{-0.46f, 0.66f, 0.58f}, {0.18f, 0.58f, 0.48f}, {0.64f, 0.44f, 0.34f}};
            for (const auto& m : peaks) {
                wbox(unlit_b, m[0], -0.34f + m[2] * 0.5f, 0.106f, m[1], m[2], 0.02f, {104, 122, 154});
                wbox(unlit_b, m[0], -0.34f + m[2] - 0.055f, 0.110f, m[1] * 0.48f, 0.11f, 0.02f, {238, 244, 252});
            }
            wbox(unlit_b,  0.0f,  -0.44f, 0.116f, 1.78f, 0.28f, 0.02f, { 68, 128,  70});
            wbox(unlit_b, -0.44f, -0.14f, 0.118f, 0.11f, 0.44f, 0.02f, {126, 206, 244});
            wbox(unlit_b, -0.44f, -0.18f, 0.123f, 0.08f, 0.10f, 0.02f, {220, 246, 255});
            wbox(unlit_b, -0.44f, -0.46f, 0.121f, 0.48f, 0.12f, 0.02f, { 76, 166, 218});
            for (float tx : {0.10f, 0.28f, 0.52f, 0.72f}) {
                wbox(unlit_b, tx, -0.25f, 0.121f, 0.09f, 0.18f, 0.02f, {38, 86, 46});
            }
        } else if (rnum == 102) {
            constexpr float ridges[2][3] = {{-0.54f, 0.56f, 0.40f}, {0.48f, 0.62f, 0.46f}};
            for (const auto& m : ridges) {
                wbox(unlit_b, m[0], -0.34f + m[2] * 0.5f, 0.106f, m[1], m[2], 0.02f, {112, 128, 152});
                wbox(unlit_b, m[0], -0.34f + m[2] - 0.045f, 0.110f, m[1] * 0.42f, 0.09f, 0.02f, {234, 240, 248});
            }
            wbox(unlit_b,  0.0f,  -0.44f, 0.116f, 1.78f, 0.28f, 0.02f, { 78, 142,  72});
            wbox(unlit_b, -0.24f, -0.27f, 0.121f, 0.24f, 0.16f, 0.02f, {218, 176, 114});
            wbox(unlit_b, -0.24f, -0.31f, 0.123f, 0.08f, 0.09f, 0.02f, { 78,  52,  34});
            wbox(unlit_b,  0.04f, -0.33f, 0.124f, 0.075f, 0.085f, 0.02f, {255, 168, 48});
            for (float tx : {-0.68f, -0.52f, 0.42f, 0.68f}) {
                wbox(unlit_b, tx, -0.26f, 0.120f, 0.09f, 0.16f, 0.02f, {42, 92, 48});
            }
        } else if (rnum == 103) {
            wbox(unlit_b, -0.40f, -0.19f, 0.106f, 0.64f, 0.30f, 0.02f, { 96, 134,  98});
            wbox(unlit_b,  0.36f, -0.16f, 0.106f, 0.70f, 0.36f, 0.02f, { 96, 134,  98});
            wbox(unlit_b,  0.0f,  -0.43f, 0.115f, 1.78f, 0.30f, 0.02f, { 80, 144,  74});
            wbox(unlit_b,  0.0f,  -0.46f, 0.119f, 1.78f, 0.14f, 0.02f, { 68, 154, 212});
            wbox(unlit_b, -0.18f, -0.37f, 0.123f, 0.42f, 0.055f, 0.02f, {134, 88, 52});
            wbox(unlit_b, -0.34f, -0.41f, 0.122f, 0.05f, 0.10f, 0.02f, {104,  66,  38});
            wbox(unlit_b, -0.02f, -0.41f, 0.122f, 0.05f, 0.10f, 0.02f, {104,  66,  38});
            wbox(unlit_b,  0.34f, -0.34f, 0.124f, 0.055f, 0.085f, 0.02f, {74, 132, 178});
            wbox(unlit_b,  0.34f, -0.28f, 0.124f, 0.044f, 0.044f, 0.02f, {242, 206, 168});
            for (float tx : {-0.68f, 0.64f}) {
                wbox(unlit_b, tx, -0.24f, 0.120f, 0.10f, 0.18f, 0.02f, {46, 98, 50});
            }
        } else if (rnum == 104) {
            constexpr float buttes[3][3] = {{-0.54f, 0.52f, 0.34f}, {0.12f, 0.24f, 0.42f}, {0.56f, 0.54f, 0.28f}};
            for (const auto& b : buttes) {
                wbox(unlit_b, b[0], -0.32f + b[2] * 0.5f, 0.106f, b[1], b[2], 0.02f, {188,  98, 66});
                wbox(unlit_b, b[0], -0.32f + b[2] + 0.02f, 0.109f, b[1] * 0.74f, 0.055f, 0.02f, {218, 132, 86});
            }
            wbox(unlit_b, 0.0f, -0.44f, 0.116f, 1.78f, 0.28f, 0.02f, {176, 146, 86});
            wbox(unlit_b, 0.0f, -0.48f, 0.119f, 1.78f, 0.08f, 0.02f, {144, 112, 68});
            for (float cx : {-0.62f, 0.34f}) {
                wbox(unlit_b, cx, -0.31f, 0.121f, 0.05f, 0.13f, 0.02f, {66, 128, 64});
            }
        } else if (rnum == 105) {
            wbox(unlit_b, -0.42f, -0.22f, 0.106f, 0.76f, 0.24f, 0.02f, { 96, 154,  78});
            wbox(unlit_b,  0.44f, -0.20f, 0.106f, 0.74f, 0.28f, 0.02f, { 96, 154,  78});
            wbox(unlit_b,  0.0f,  -0.44f, 0.116f, 1.78f, 0.28f, 0.02f, { 88, 158,  72});
            wbox(unlit_b,  0.0f,  -0.50f, 0.119f, 1.78f, 0.08f, 0.02f, { 76, 166, 218});
            wbox(unlit_b,  0.14f, -0.35f, 0.128f, 0.14f, 0.08f, 0.02f, {118,  76,  46}); // Distant meadow bear
            wbox(unlit_b,  0.21f, -0.33f, 0.128f, 0.055f, 0.055f, 0.02f, {102, 64, 38});
            for (float tx : {-0.70f, 0.68f}) {
                wbox(unlit_b, tx, -0.24f, 0.120f, 0.10f, 0.18f, 0.02f, {48, 108, 52});
            }
        } else {
            wbox(unlit_b, -0.46f, -0.21f, 0.106f, 0.68f, 0.26f, 0.02f, { 76, 118,  92});
            wbox(unlit_b,  0.38f, -0.17f, 0.106f, 0.64f, 0.34f, 0.02f, { 76, 118,  92});
            wbox(unlit_b,  0.40f, -0.02f, 0.112f, 0.18f, 0.34f, 0.02f, {124, 122, 130});
            wbox(unlit_b,  0.40f,  0.16f, 0.113f, 0.23f, 0.055f, 0.02f, {108, 106, 116});
            wbox(unlit_b,  0.40f,  0.10f, 0.116f, 0.055f, 0.065f, 0.02f, {255, 214, 96});
            wbox(unlit_b,  0.0f,  -0.44f, 0.116f, 1.78f, 0.28f, 0.02f, { 62, 114,  76});
            wbox(unlit_b,  0.0f,  -0.49f, 0.119f, 1.78f, 0.09f, 0.02f, { 56, 124, 128});
            for (float tx : {-0.64f, -0.22f, 0.12f}) {
                wbox(unlit_b, tx, -0.26f, 0.120f, 0.08f, 0.17f, 0.02f, {40, 82, 56});
            }
        }

        // 3. Window timber frame, sill, mullions, iron rod, brass finials & parted curtains
        constexpr RGB frame_c{ 84,  52, 32};
        constexpr RGB sill_c {106,  68, 42};
        constexpr RGB rod_c  { 52,  46, 44};
        constexpr RGB brass_c{224, 184, 72};

        wbox(lit_b,  0.0f,  0.60f, 0.145f, 1.98f, 0.10f, 0.12f, frame_c);
        wbox(lit_b,  0.0f, -0.60f, 0.165f, 2.06f, 0.11f, 0.18f, sill_c);
        wbox(lit_b, -0.94f, 0.0f,  0.145f, 0.10f, 1.24f, 0.12f, frame_c);
        wbox(lit_b,  0.94f, 0.0f,  0.145f, 0.10f, 1.24f, 0.12f, frame_c);
        wbox(lit_b,  0.0f,  0.0f,  0.148f, 0.045f, 1.16f, 0.05f, frame_c);
        wbox(lit_b,  0.0f,  0.02f, 0.148f, 1.82f, 0.045f, 0.05f, frame_c);

        wbox(lit_b,  0.0f,  0.70f, 0.265f, 2.22f, 0.048f, 0.048f, rod_c);
        wbox(lit_b, -1.13f, 0.70f, 0.265f, 0.075f, 0.075f, 0.075f, brass_c);
        wbox(lit_b,  1.13f, 0.70f, 0.265f, 0.075f, 0.075f, 0.075f, brass_c);

        const RGB base_curt = to_rgb(win.curtain_rgb);
        const RGB cloth_c = scale_rgb(base_curt, 0.84f, 24, 255);
        const RGB trim_c = scale_rgb(base_curt, 1.12f, 24, 255);
        wbox(lit_b, -0.85f, 0.01f, 0.275f, 0.26f, 1.38f, 0.055f, cloth_c);
        wbox(lit_b,  0.85f, 0.01f, 0.275f, 0.26f, 1.38f, 0.055f, cloth_c);
        wbox(lit_b, -0.74f, 0.01f, 0.288f, 0.035f, 1.38f, 0.04f, trim_c);
        wbox(lit_b,  0.74f, 0.01f, 0.288f, 0.035f, 1.38f, 0.04f, trim_c);
    }
}

void TavernRenderer::build_darts_and_dice_props(BoxBatchBuilder& lit_b, BoxBatchBuilder& unlit_b) {
    // 1. Permanent under-stairs Dartboard, sconce, chalkboard & floor oche (`tavern_darts_visuals.py`)
    constexpr float bx = -11.90f, by = 1.68f, bz = 7.80f;
    constexpr float board_r = 0.52f;
    lit_b.add_box_logical(bx + 0.02f, by, bz, 0.08f, 1.46f, 1.46f, {68, 42, 26});
    lit_b.add_box_logical(bx + 0.04f, by, bz, 0.06f, 1.32f, 1.32f, {42, 30, 22});

    struct RingSpec { float dx, thick, mult; RGB c0, c45; };
    const RingSpec rings[] = {
        {0.070f, 0.030f, 2.08f, { 26,  26,  30}, { 26,  26,  30}},
        {0.090f, 0.022f, 1.94f, {196,  46,  44}, { 42, 134,  68}},
        {0.110f, 0.020f, 1.72f, {236, 224, 192}, { 34,  34,  38}},
        {0.128f, 0.018f, 1.16f, { 42, 134,  68}, {196,  46,  44}},
        {0.144f, 0.016f, 0.98f, { 34,  34,  38}, {236, 224, 192}},
        {0.160f, 0.016f, 0.56f, { 44, 168,  76}, { 44, 168,  76}},
        {0.176f, 0.016f, 0.27f, {226,  44,  44}, {226,  44,  44}},
    };
    for (const auto& rg : rings) {
        const float s = board_r * rg.mult;
        lit_b.add_box_logical(bx + rg.dx,          by, bz, rg.thick, s, s, rg.c0);
        lit_b.add_box_logical(bx + rg.dx + 0.004f, by, bz, rg.thick, s, s, rg.c45, 255, {45.0f, 0.0f, 0.0f});
    }
    lit_b.add_box_logical(bx + 0.14f, by + 0.90f, bz, 0.28f, 0.08f, 0.08f, {214, 172, 72});
    unlit_b.add_box_logical(bx + 0.28f, by + 0.84f, bz, 0.18f, 0.16f, 0.34f, {255, 218, 118});

    lit_b.add_box_logical(bx + 0.04f, by + 0.04f, bz - 1.08f, 0.06f, 0.92f, 0.62f, {112, 72, 44});
    lit_b.add_box_logical(bx + 0.06f, by + 0.04f, bz - 1.08f, 0.04f, 0.78f, 0.48f, { 34, 42, 38});
    lit_b.add_box_logical(-8.05f, 0.040f, bz, 7.60f, 0.016f, 1.48f, { 82,  34, 34});
    lit_b.add_box_logical(-4.20f, 0.052f, bz, 0.14f, 0.030f, 1.56f, {214, 172, 72});

    // 2. Permanent oak-rimmed green-felt Dice Tray on table (-3.6, 0.90, 1.8) (`tavern_dice_visuals.py`)
    constexpr float tx = -3.6f, ty = 0.90f, tz = 1.8f;
    constexpr RGB wood_rim{72, 44, 26};
    lit_b.add_box_logical(tx, ty + 0.015f, tz, 1.66f, 0.030f, 1.18f, {34,  92, 56});
    lit_b.add_box_logical(tx, ty + 0.022f, tz, 1.50f, 0.020f, 1.02f, {42, 108, 66});
    lit_b.add_box_logical(tx, ty + 0.042f, tz + 0.59f, 1.76f, 0.085f, 0.08f, wood_rim);
    lit_b.add_box_logical(tx, ty + 0.042f, tz - 0.59f, 1.76f, 0.085f, 0.08f, wood_rim);
    lit_b.add_box_logical(tx - 0.84f, ty + 0.042f, tz, 0.08f, 0.085f, 1.14f, wood_rim);
    lit_b.add_box_logical(tx + 0.84f, ty + 0.042f, tz, 0.08f, 0.085f, 1.14f, wood_rim);
    unlit_b.add_box_logical(tx, ty + 0.034f, tz, 1.46f, 0.008f, 0.022f, {198, 162, 74});
}

void TavernRenderer::add_tartan_carpet(
    BoxBatchBuilder& lit_b,
    float cx, float y, float cz,
    float width, float depth, float pitch
) {
    constexpr RGB base_red  {122,  28, 34};
    constexpr RGB green_band{ 32,  64, 42};
    constexpr RGB dark_cross{ 66,  20, 26};
    constexpr RGB gold_line {194, 148, 58};

    lit_b.add_box_logical(cx, y, cz, width, 0.020f, depth, base_red); // top = y + 0.010

    const int nx = std::max(1, static_cast<int>(width / pitch));
    const float x_start = cx - static_cast<float>(nx - 1) * pitch * 0.5f;
    for (int i = 0; i < nx; ++i) {
        const float sx = x_start + static_cast<float>(i) * pitch;
        lit_b.add_box_logical(sx, y + 0.008f, cz, 0.34f, 0.010f, depth - 0.04f, green_band); // top = y + 0.013
        if (std::abs(sx + pitch * 0.5f - cx) < width * 0.48f) {
            lit_b.add_box_logical(sx + pitch * 0.5f, y + 0.017f, cz, 0.06f, 0.010f, depth - 0.04f, gold_line); // top = y + 0.022
        }
    }

    const int nz = std::max(1, static_cast<int>(depth / pitch));
    const float z_start = cz - static_cast<float>(nz - 1) * pitch * 0.5f;
    for (int j = 0; j < nz; ++j) {
        const float sz = z_start + static_cast<float>(j) * pitch;
        lit_b.add_box_logical(cx, y + 0.011f, sz, width - 0.04f, 0.010f, 0.34f, green_band); // top = y + 0.016
        if (std::abs(sz + pitch * 0.5f - cz) < depth * 0.48f) {
            lit_b.add_box_logical(cx, y + 0.020f, sz + pitch * 0.5f, width - 0.04f, 0.010f, 0.06f, gold_line); // top = y + 0.025
        }
    }

    for (int i = 0; i < nx; ++i) {
        const float sx = x_start + static_cast<float>(i) * pitch;
        for (int j = 0; j < nz; ++j) {
            const float sz = z_start + static_cast<float>(j) * pitch;
            lit_b.add_box_logical(sx, y + 0.015f, sz, 0.34f, 0.008f, 0.34f, dark_cross); // top = y + 0.019
        }
    }
}

void TavernRenderer::add_antler_trophy(BoxBatchBuilder& lit_b, logic::Vec3f pos) {
    constexpr RGB oak_dark { 58,  36,  22};
    constexpr RGB hide     { 82,  54,  34};
    constexpr RGB hide_dark{ 56,  36,  24};
    constexpr RGB antler   {188, 166, 128};
    constexpr RGB brass    {204, 168,  72};

    lit_b.add_box_logical(pos.x, pos.y, pos.z, 1.18f, 1.12f, 0.14f, oak_dark);
    lit_b.add_box_logical(pos.x, pos.y, pos.z - 0.07f, 0.94f, 0.88f, 0.06f, {96, 62, 38});
    lit_b.add_box_logical(pos.x, pos.y - 0.04f, pos.z - 0.28f, 0.44f, 0.48f, 0.42f, hide);
    lit_b.add_box_logical(pos.x, pos.y - 0.14f, pos.z - 0.62f, 0.38f, 0.34f, 0.52f, hide_dark);
    lit_b.add_box_logical(pos.x, pos.y - 0.24f, pos.z - 0.86f, 0.32f, 0.24f, 0.22f, {44, 28, 20});

    for (float side : {-1.0f, 1.0f}) {
        lit_b.add_box_logical(pos.x + side * 0.28f, pos.y + 0.12f, pos.z - 0.36f, 0.18f, 0.12f, 0.12f, hide);
        lit_b.add_box_logical(pos.x + side * 0.46f, pos.y + 0.36f, pos.z - 0.36f, 0.62f, 0.12f, 0.12f, antler, 255, {0.0f, 0.0f, side * 26.0f});
        lit_b.add_box_logical(pos.x + side * 0.92f, pos.y + 0.62f, pos.z - 0.34f, 0.56f, 0.16f, 0.14f, antler, 255, {0.0f, 0.0f, side * 42.0f});
        lit_b.add_box_logical(pos.x + side * 0.78f, pos.y + 0.78f, pos.z - 0.32f, 0.10f, 0.36f, 0.10f, antler, 255, {0.0f, 0.0f, side * 12.0f});
        lit_b.add_box_logical(pos.x + side * 1.12f, pos.y + 0.86f, pos.z - 0.32f, 0.10f, 0.38f, 0.10f, antler, 255, {0.0f, 0.0f, side * -14.0f});
    }
    lit_b.add_box_logical(pos.x, pos.y - 0.66f, pos.z - 0.14f, 0.20f, 0.24f, 0.18f, brass);
}

void TavernRenderer::add_curio_shelf(
    BoxBatchBuilder& lit_b,
    logic::Vec3f pos,
    char facing,
    float width,
    int seed,
    bool compact
) {
    float ux = 0.0f, uz = 0.0f, nx = 0.0f, nz = 0.0f;
    if (facing == 'S')      { ux =  1.0f; uz =  0.0f; nx =  0.0f; nz = -1.0f; }
    else if (facing == 'N') { ux = -1.0f; uz =  0.0f; nx =  0.0f; nz =  1.0f; }
    else if (facing == 'E') { ux =  0.0f; uz = -1.0f; nx =  1.0f; nz =  0.0f; }
    else                    { ux =  0.0f; uz =  1.0f; nx = -1.0f; nz =  0.0f; }

    auto sbox = [&](float u, float y, float d, float su, float sy, float sd, RGB rgb) {
        const float wx = pos.x + u * ux + d * nx;
        const float wz = pos.z + u * uz + d * nz;
        const float sx = (std::abs(ux) > 0.5f) ? su : sd;
        const float sz = (std::abs(uz) > 0.5f) ? su : sd;
        lit_b.add_box_logical(wx, pos.y + y, wz, sx, sy, sz, rgb);
    };

    constexpr RGB oak_dark{ 62, 40, 26};
    constexpr RGB oak_mid {104, 68, 42};
    const float shelf_d = compact ? 0.28f : 0.34f;
    sbox(0.0f, 0.0f, shelf_d * 0.45f, width, 0.08f, shelf_d, oak_mid);
    for (float bx : {-width * 0.36f, width * 0.36f}) {
        sbox(bx, -0.14f, shelf_d * 0.32f, 0.09f, 0.22f, shelf_d * 0.68f, oak_dark);
    }

    constexpr RGB curio_colors[7] = {
        {172, 176, 184}, {188, 118,  62}, {218, 206, 182}, {142,  46,  44},
        { 52,  86, 142}, {196, 158,  72}, { 78, 114,  72},
    };
    const int n_items = std::max(3, static_cast<int>(width / 0.52f));
    const float step = (width - 0.32f) / static_cast<float>(n_items);
    for (int i = 0; i < n_items; ++i) {
        const float u = -((width - 0.32f) * 0.5f) + (static_cast<float>(i) + 0.5f) * step;
        const int kind = (seed * 5 + i * 3) % 5;
        const RGB col = curio_colors[(seed + i * 2) % 7];
        if (kind == 0) {
            sbox(u, 0.18f, shelf_d * 0.48f, 0.16f, 0.28f, 0.16f, col);
            sbox(u, 0.33f, shelf_d * 0.48f, 0.12f, 0.05f, 0.12f, {164, 170, 180});
        } else if (kind == 1) {
            sbox(u, 0.24f, shelf_d * 0.18f, 0.34f, 0.36f, 0.05f, {198, 162, 74});
            sbox(u, 0.24f, shelf_d * 0.24f, 0.22f, 0.24f, 0.04f, col);
        } else if (kind == 2) {
            sbox(u, 0.19f, shelf_d * 0.46f, 0.22f, 0.30f, 0.22f, col);
            sbox(u, 0.38f, shelf_d * 0.46f, 0.12f, 0.12f, 0.12f, col);
        } else if (kind == 3) {
            for (int bk = 0; bk < 3; ++bk) {
                const RGB bc = curio_colors[(seed + i + bk) % 7];
                sbox(u + static_cast<float>(bk - 1) * 0.09f, 0.19f, shelf_d * 0.46f, 0.07f, 0.30f, 0.20f, bc);
            }
        } else {
            sbox(u, 0.14f, shelf_d * 0.48f, 0.26f, 0.20f, 0.24f, {192, 118, 58});
            sbox(u, 0.26f, shelf_d * 0.48f, 0.16f, 0.05f, 0.16f, {214, 168, 76});
        }
    }
}

void TavernRenderer::add_wall_plate(BoxBatchBuilder& lit_b, logic::Vec3f pos, char facing, RGB rgb) {
    const RGB rim = scale_rgb(rgb, 0.72f, 16, 255);
    if (facing == 'N' || facing == 'S') {
        const float out = (facing == 'S') ? -0.025f : 0.025f;
        lit_b.add_box_logical(pos.x, pos.y, pos.z,       0.42f, 0.42f, 0.04f, rim);
        lit_b.add_box_logical(pos.x, pos.y, pos.z + out, 0.30f, 0.30f, 0.03f, rgb);
    } else {
        const float out = (facing == 'E') ? 0.025f : -0.025f;
        lit_b.add_box_logical(pos.x,       pos.y, pos.z, 0.04f, 0.42f, 0.42f, rim);
        lit_b.add_box_logical(pos.x + out, pos.y, pos.z, 0.03f, 0.30f, 0.30f, rgb);
    }
}

void TavernRenderer::add_wall_sconce(
    BoxBatchBuilder& lit_b,
    BoxBatchBuilder& unlit_b,
    logic::Vec3f pos,
    char facing
) {
    float nx = 0.0f, nz = 0.0f;
    if (facing == 'S') nz = -1.0f;
    else if (facing == 'N') nz = 1.0f;
    else if (facing == 'E') nx = 1.0f;
    else nx = -1.0f;

    lit_b.add_box_logical(pos.x, pos.y, pos.z, 0.14f, 0.26f, 0.14f, {48, 44, 42});
    lit_b.add_box_logical(pos.x + nx * 0.14f, pos.y - 0.02f, pos.z + nz * 0.14f, 0.10f, 0.07f, 0.10f, {198, 160, 72});
    unlit_b.add_box_logical(pos.x + nx * 0.18f, pos.y + 0.14f, pos.z + nz * 0.18f, 0.20f, 0.24f, 0.20f, {255, 214, 114});
}

void TavernRenderer::add_pub_garland(BoxBatchBuilder& lit_b, logic::Vec3f pos, char facing, float width) {
    const float ux = (facing == 'N' || facing == 'S') ? 1.0f : 0.0f;
    const float uz = (facing == 'N' || facing == 'S') ? 0.0f : 1.0f;
    const int n_segs = std::max(5, static_cast<int>(width / 0.55f));
    constexpr RGB greens[3] = {{36, 74, 42}, {48, 92, 50}, {30, 62, 36}};

    for (int i = 0; i < n_segs; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(n_segs);
        const float u = (t - 0.5f) * width;
        const float droop = -std::sin(t * kPi) * 0.18f;
        lit_b.add_box_logical(pos.x + u * ux, pos.y + droop, pos.z + u * uz, 0.34f, 0.20f, 0.26f, greens[i % 3]);
        if (i % 3 == 1) {
            lit_b.add_box_logical(pos.x + u * ux, pos.y + droop - 0.04f, pos.z + u * uz, 0.10f, 0.10f, 0.28f, {178, 42, 42});
        }
    }
}

void TavernRenderer::add_framed_painting(
    BoxBatchBuilder& lit_b,
    logic::Vec3f pos,
    char facing,
    std::string_view theme,
    float width,
    float height
) {
    float ux = 0.0f, uz = 0.0f, nx = 0.0f, nz = 0.0f;
    if (facing == 'S')      { ux =  1.0f; uz =  0.0f; nx =  0.0f; nz = -1.0f; }
    else if (facing == 'N') { ux = -1.0f; uz =  0.0f; nx =  0.0f; nz =  1.0f; }
    else if (facing == 'W') { ux =  0.0f; uz =  1.0f; nx = -1.0f; nz =  0.0f; }
    else                    { ux =  0.0f; uz = -1.0f; nx =  1.0f; nz =  0.0f; }

    auto pbox = [&](float u, float v, float d, float su, float sv, float sd, RGB rgb) {
        const float wx = pos.x + u * ux + d * nx;
        const float wz = pos.z + u * uz + d * nz;
        const float sx = (std::abs(ux) > 0.5f) ? su : sd;
        const float sz = (std::abs(uz) > 0.5f) ? su : sd;
        lit_b.add_box_logical(wx, pos.y + v, wz, sx, sv, sz, rgb);
    };

    constexpr RGB frame_wood{ 74,  46, 26};
    constexpr RGB frame_gold{196, 156, 68};
    constexpr float border = 0.095f;
    const float inner_w = width - border * 2.0f;
    const float inner_h = height - border * 2.0f;

    pbox(0.0f,  height * 0.5f - border * 0.5f, 0.045f, width, border, 0.09f, frame_wood);
    pbox(0.0f, -height * 0.5f + border * 0.5f, 0.045f, width, border, 0.09f, frame_wood);
    pbox(-width * 0.5f + border * 0.5f, 0.0f, 0.045f, border, height, 0.09f, frame_wood);
    pbox( width * 0.5f - border * 0.5f, 0.0f, 0.045f, border, height, 0.09f, frame_wood);
    pbox(0.0f, 0.0f, 0.022f, inner_w + 0.05f, inner_h + 0.05f, 0.03f, frame_gold);

    auto art = [&](float nu, float nv, float sw, float sh, int layer, RGB rgb) {
        pbox(nu * inner_w, nv * inner_h, 0.040f + static_cast<float>(layer) * 0.008f, sw * inner_w, sh * inner_h, 0.012f, rgb);
    };

    if (theme == "alpine_peaks") {
        art( 0.0f,  0.20f, 1.0f, 0.60f, 0, {112, 168, 224});
        art( 0.0f, -0.28f, 1.0f, 0.44f, 0, { 62, 118, 168});
        art(-0.22f, 0.06f, 0.42f, 0.48f, 1, {106, 122, 148});
        art(-0.22f, 0.22f, 0.22f, 0.16f, 2, {242, 246, 252});
        art( 0.20f, 0.02f, 0.46f, 0.42f, 1, { 92, 110, 138});
        art( 0.20f, 0.16f, 0.24f, 0.14f, 2, {238, 244, 250});
        art( 0.0f, -0.14f, 1.0f, 0.14f, 2, { 56, 114,  62});
        for (float tx : {-0.36f, -0.18f, 0.04f, 0.34f}) {
            art(tx, -0.10f, 0.07f, 0.18f, 3, {34, 78, 44});
        }
    } else if (theme == "coral_schooner") {
        art( 0.0f,  0.22f, 1.0f, 0.56f, 0, {132, 198, 236});
        art( 0.0f, -0.24f, 1.0f, 0.52f, 0, { 38, 148, 174});
        art( 0.0f, -0.36f, 1.0f, 0.22f, 1, { 26, 112, 146});
        art(-0.30f, 0.30f, 0.15f, 0.18f, 1, {254, 236, 152});
        art( 0.04f,-0.06f, 0.36f, 0.12f, 2, {118,  72,  42});
        art( 0.02f, 0.12f, 0.04f, 0.34f, 2, { 84,  52,  32});
        art( 0.06f, 0.15f, 0.22f, 0.24f, 3, {248, 244, 232});
        art(-0.08f, 0.10f, 0.12f, 0.18f, 3, {242, 238, 224});
        art( 0.02f, 0.30f, 0.10f, 0.05f, 3, {206,  56,  48});
    } else if (theme == "lantern_fen") {
        art( 0.0f,  0.18f, 1.0f, 0.64f, 0, { 66,  88, 102});
        art( 0.0f, -0.26f, 1.0f, 0.48f, 0, { 44,  76,  68});
        art(-0.28f, 0.04f, 0.28f, 0.46f, 1, { 38,  66,  48});
        art( 0.28f, 0.00f, 0.24f, 0.40f, 1, { 42,  72,  52});
        art( 0.0f, -0.22f, 0.36f, 0.12f, 2, { 98,  72,  48});
        for (float lx : {-0.16f, 0.16f}) {
            art(lx, -0.02f, 0.04f, 0.32f, 2, { 62,  44, 30});
            art(lx,  0.14f, 0.08f, 0.11f, 3, {255, 214, 96});
        }
    } else { // "crownwatch_spire"
        art( 0.0f,  0.22f, 1.0f, 0.56f, 0, {118, 174, 222});
        art( 0.0f, -0.26f, 1.0f, 0.48f, 0, { 78, 136,  72});
        art(-0.24f,-0.06f, 0.28f, 0.32f, 1, {226, 212, 184});
        art(-0.24f, 0.14f, 0.34f, 0.14f, 2, { 62,  92, 154});
        art( 0.18f,-0.02f, 0.30f, 0.38f, 1, {222, 206, 176});
        art( 0.18f, 0.20f, 0.36f, 0.16f, 2, {164,  52,  48});
        art( 0.0f,  0.04f, 0.14f, 0.46f, 2, {148, 152, 162});
        art( 0.06f, 0.26f, 0.12f, 0.06f, 3, { 56, 108, 204});
        art(-0.24f,-0.12f, 0.08f, 0.12f, 3, {248, 208,  96});
    }
}

void TavernRenderer::draw_explorer(const logic::ExplorerPhysics& player) {
    const logic::ExplorerLimbPose pose = player.compute_limb_pose();
    const Vector3 root_p = to_rl_pos(player.x, player.y + pose.body_bob_y, player.z);
    const Matrix m_root = MatrixMultiply(
        MatrixRotateY(to_rl_angle_rad(player.facing_deg)),
        MatrixTranslate(root_p.x, root_p.y, root_p.z)
    );

    auto draw_body_part = [&](float lx, float ly, float lz, float sx, float sy, float sz, RGB rgb) {
        const Vector3 lp = to_rl_pos(lx, ly, lz);
        const Matrix m_local = MatrixMultiply(MatrixScale(sx, sy, sz), MatrixTranslate(lp.x, lp.y, lp.z));
        const Matrix m_world = MatrixMultiply(m_local, m_root);
        lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{rgb.r, rgb.g, rgb.b, 255};
        DrawMesh(unit_cube_mesh_, lit_mat_, m_world);
    };

    auto draw_pivoted_limb = [&](
        float piv_x, float piv_y, float piv_z,
        float pitch_deg,
        float off_x, float off_y, float off_z,
        float sx, float sy, float sz,
        RGB rgb
    ) {
        const Vector3 piv = to_rl_pos(piv_x, piv_y, piv_z);
        const Vector3 off = to_rl_pos(off_x, off_y, off_z);
        Matrix m = MatrixScale(sx, sy, sz);
        m = MatrixMultiply(m, MatrixTranslate(off.x, off.y, off.z));
        m = MatrixMultiply(m, MatrixRotateX(to_rl_angle_rad(pitch_deg)));
        m = MatrixMultiply(m, MatrixTranslate(piv.x, piv.y, piv.z));
        m = MatrixMultiply(m, m_root);
        lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{rgb.r, rgb.g, rgb.b, 255};
        DrawMesh(unit_cube_mesh_, lit_mat_, m);
    };

    draw_pivoted_limb(-0.14f, 0.50f, 0.0f, pose.leg_l_pitch_deg, 0.0f, -0.24f, 0.0f, 0.20f, 0.50f, 0.22f, {52, 60, 86});
    draw_pivoted_limb( 0.14f, 0.50f, 0.0f, pose.leg_r_pitch_deg, 0.0f, -0.24f, 0.0f, 0.20f, 0.50f, 0.22f, {52, 60, 86});
    draw_body_part(0.0f, 0.78f, 0.0f, 0.56f, 0.58f, 0.36f, {38, 198, 218});
    draw_pivoted_limb(-0.36f, 0.96f, 0.0f, pose.arm_l_pitch_deg, 0.0f, -0.20f, 0.0f, 0.15f, 0.44f, 0.18f, {32, 168, 192});
    draw_pivoted_limb( 0.36f, 0.96f, 0.0f, pose.arm_r_pitch_deg, 0.0f, -0.20f, 0.0f, 0.15f, 0.44f, 0.18f, {32, 168, 192});
    draw_body_part(0.0f, 0.82f, -0.25f, 0.40f, 0.46f, 0.24f, {244, 174, 54});
    draw_body_part(0.0f, 1.09f, 0.0f, 0.48f, 0.14f, 0.40f, {246, 86, 86});
    draw_body_part(0.0f, 1.32f, 0.0f, 0.38f, 0.36f, 0.38f, {246, 208, 174});
    draw_body_part(0.0f, 1.54f, 0.0f, 0.68f, 0.10f, 0.68f, {162, 102, 54});
    draw_body_part(0.0f, 1.65f, 0.0f, 0.36f, 0.18f, 0.36f, {146,  90, 48});
}

void TavernRenderer::draw_static_npc(const logic::TavernNPC& npc) {
    // Direct port of `TavernNPCVisual` (gender-aware tunic/skirt/hair, innkeeper apron, eyes, hat)
    const Vector3 root_p = to_rl_pos(npc.x, npc.y, npc.z);
    const Matrix m_root = MatrixMultiply(
        MatrixRotateY(to_rl_angle_rad(npc.facing_deg)),
        MatrixTranslate(root_p.x, root_p.y, root_p.z)
    );

    auto part = [&](float lx, float ly, float lz, float sx, float sy, float sz, RGB rgb) {
        const Vector3 lp = to_rl_pos(lx, ly, lz);
        const Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(sx, sy, sz), MatrixTranslate(lp.x, lp.y, lp.z)), m_root);
        lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{rgb.r, rgb.g, rgb.b, 255};
        DrawMesh(unit_cube_mesh_, lit_mat_, m);
    };

    const RGB cloak = to_rgb(npc.cloak_rgb);
    const RGB scarf = to_rgb(npc.scarf_rgb);
    const RGB hat   = to_rgb(npc.hat_rgb);
    const RGB skin  = to_rgb(npc.skin_rgb);
    const RGB hair  = to_rgb(npc.hair_rgb);

    // Legs
    part(-0.14f, 0.26f, 0.0f, 0.20f, 0.50f, 0.22f, {52, 46, 44});
    part( 0.14f, 0.26f, 0.0f, 0.20f, 0.50f, 0.22f, {52, 46, 44});

    // Torso / tunic
    const float torso_w = npc.is_female ? 0.50f : 0.56f;
    part(0.0f, 0.78f, 0.0f, torso_w, 0.58f, 0.34f, cloak);
    if (npc.is_female) {
        part(0.0f, 0.48f, 0.0f, 0.58f, 0.24f, 0.40f, darken(cloak, 14));
    }
    if (npc.role == "innkeeper") {
        part(0.0f, 0.66f, 0.19f, 0.42f, 0.58f, 0.04f, {238, 230, 212});
    }

    // Arms
    const RGB arm_rgb = darken(cloak, 18);
    const float arm_x = npc.is_female ? 0.32f : 0.36f;
    const float arm_w = npc.is_female ? 0.13f : 0.15f;
    part(-arm_x, 0.76f, 0.0f, arm_w, 0.44f, 0.16f, arm_rgb);
    part( arm_x, 0.76f, 0.0f, arm_w, 0.44f, 0.16f, arm_rgb);

    // Scarf, head & eyes
    part( 0.0f,  1.09f, 0.0f,   0.46f, 0.14f, 0.38f, scarf);
    part( 0.0f,  1.32f, 0.0f,   0.38f, 0.36f, 0.38f, skin);
    part(-0.09f, 1.35f, 0.195f, 0.06f, 0.06f, 0.02f, {32, 30, 34});
    part( 0.09f, 1.35f, 0.195f, 0.06f, 0.06f, 0.02f, {32, 30, 34});

    if (npc.is_female) {
        part( 0.0f,  1.32f, -0.18f, 0.44f, 0.44f, 0.14f, hair);
        part(-0.20f, 1.28f, -0.02f, 0.09f, 0.38f, 0.28f, hair);
        part( 0.20f, 1.28f, -0.02f, 0.09f, 0.38f, 0.28f, hair);
        part( 0.0f,  1.18f, -0.23f, 0.26f, 0.24f, 0.12f, hair);
        part( 0.0f,  1.46f,  0.0f,  0.42f, 0.07f, 0.42f, scarf);
    }

    if (npc.role == "innkeeper") {
        part(0.0f, 1.52f, -0.02f, 0.42f, 0.12f, 0.42f, hat);
    } else if (npc.is_female) {
        part(0.0f, 1.53f, 0.0f, 0.44f, 0.11f, 0.44f, hat);
        part(0.0f, 1.61f, 0.0f, 0.28f, 0.12f, 0.28f, scarf);
    } else {
        part(0.0f, 1.53f, 0.0f, 0.60f, 0.09f, 0.60f, hat);
        part(0.0f, 1.63f, 0.0f, 0.34f, 0.16f, 0.34f, darken(hat, 16));
    }
}

void TavernRenderer::draw_static_sara(const logic::TavernCat& cat) {
    // Direct port of `SaraVisual` (`assets/monsters/visuals.py` lines 6538-6592)
    const Vector3 root_p = to_rl_pos(cat.x, cat.y, cat.z);
    const Matrix m_root = MatrixMultiply(
        MatrixRotateY(to_rl_angle_rad(cat.facing_deg)),
        MatrixTranslate(root_p.x, root_p.y, root_p.z)
    );

    auto part = [&](
        float lx, float ly, float lz,
        float sx, float sy, float sz,
        RGB rgb,
        logic::Vec3f rot = {0.0f, 0.0f, 0.0f},
        bool emissive = false
    ) {
        const Vector3 lp = to_rl_pos(lx, ly, lz);
        Matrix m = MatrixScale(sx, sy, sz);
        if (std::abs(rot.z) > 1e-4f) m = MatrixMultiply(m, MatrixRotateZ(rot.z * kDegToRad));
        if (std::abs(rot.x) > 1e-4f) m = MatrixMultiply(m, MatrixRotateX(-rot.x * kDegToRad));
        if (std::abs(rot.y) > 1e-4f) m = MatrixMultiply(m, MatrixRotateY(-rot.y * kDegToRad));
        m = MatrixMultiply(m, MatrixTranslate(lp.x, lp.y, lp.z));
        m = MatrixMultiply(m, m_root);

        Material& mat = emissive ? unlit_mat_ : lit_mat_;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = Color{rgb.r, rgb.g, rgb.b, 255};
        DrawMesh(unit_cube_mesh_, mat, m);
    };

    constexpr RGB coat_black   { 20,  18,  20};
    constexpr RGB coat_espresso{ 72,  44,  24};
    constexpr RGB coat_russet  {132,  72,  30};
    constexpr RGB coat_tawny   {176, 122,  68};
    constexpr RGB eye_sage     {178, 210, 150};
    constexpr RGB pupil_dark   { 12,  14,  12};
    constexpr RGB nose_dark    { 34,  30,  32};

    // Tortoiseshell body & tawny chest ruff
    part( 0.0f,  0.25f,  0.0f,  0.24f, 0.22f, 0.50f, coat_black);
    part(-0.09f, 0.29f,  0.06f, 0.12f, 0.14f, 0.26f, coat_espresso);
    part( 0.09f, 0.28f, -0.06f, 0.12f, 0.16f, 0.24f, coat_russet);
    part( 0.0f,  0.34f, -0.08f, 0.18f, 0.08f, 0.24f, coat_espresso);
    part(-0.06f, 0.33f,  0.12f, 0.10f, 0.09f, 0.14f, coat_russet);
    part( 0.0f,  0.23f,  0.24f, 0.15f, 0.11f, 0.08f, coat_tawny);

    // Four sleek paws
    part(-0.08f, 0.08f,  0.18f, 0.07f,  0.16f, 0.07f,  coat_black);
    part(-0.08f, 0.01f,  0.19f, 0.075f, 0.04f, 0.085f, coat_espresso);
    part( 0.08f, 0.08f,  0.18f, 0.07f,  0.16f, 0.07f,  coat_black);
    part( 0.08f, 0.01f,  0.19f, 0.075f, 0.04f, 0.085f, coat_russet);
    part(-0.08f, 0.08f, -0.18f, 0.07f,  0.16f, 0.08f,  coat_black);
    part( 0.08f, 0.08f, -0.18f, 0.07f,  0.16f, 0.08f,  coat_espresso);

    // Head (pivot at (0, 0.35, 0.26))
    constexpr float hy = 0.35f, hz = 0.26f;
    part( 0.0f,  hy + 0.06f, hz + 0.04f, 0.23f,  0.21f,  0.22f, coat_black);
    part(-0.06f, hy + 0.13f, hz + 0.13f, 0.07f,  0.05f,  0.05f, coat_tawny);
    part( 0.06f, hy + 0.13f, hz + 0.13f, 0.07f,  0.05f,  0.05f, coat_tawny);
    part( 0.09f, hy + 0.04f, hz + 0.08f, 0.08f,  0.10f,  0.12f, coat_russet);
    part(-0.09f, hy + 0.04f, hz + 0.08f, 0.08f,  0.10f,  0.12f, coat_espresso);
    part( 0.0f,  hy + 0.01f, hz + 0.15f, 0.11f,  0.07f,  0.07f, coat_black);
    part( 0.0f,  hy + 0.03f, hz + 0.19f, 0.045f, 0.03f,  0.03f, nose_dark);
    part(-0.06f, hy + 0.08f, hz + 0.15f, 0.06f,  0.05f,  0.03f, eye_sage, {0, 0, 0}, true);
    part( 0.06f, hy + 0.08f, hz + 0.15f, 0.06f,  0.05f,  0.03f, eye_sage, {0, 0, 0}, true);
    part(-0.06f, hy + 0.08f, hz + 0.17f, 0.018f, 0.045f, 0.02f, pupil_dark);
    part( 0.06f, hy + 0.08f, hz + 0.17f, 0.018f, 0.045f, 0.02f, pupil_dark);
    part(-0.08f, hy + 0.21f, hz + 0.02f, 0.07f,  0.12f,  0.05f, coat_black, {0.0f, 0.0f,  14.0f});
    part( 0.08f, hy + 0.21f, hz + 0.02f, 0.07f,  0.12f,  0.05f, coat_black, {0.0f, 0.0f, -14.0f});

    // Curved 3-segment tortoiseshell tail (pivot at (0, 0.30, -0.25))
    constexpr float ty = 0.30f, tz = -0.25f;
    part(0.0f, ty + 0.10f, tz - 0.06f, 0.060f, 0.24f, 0.060f, coat_black,    {-28.0f, 0.0f, 0.0f});
    part(0.0f, ty + 0.27f, tz - 0.14f, 0.055f, 0.20f, 0.055f, coat_espresso, {-10.0f, 0.0f, 0.0f});
    part(0.0f, ty + 0.40f, tz - 0.13f, 0.050f, 0.14f, 0.050f, coat_black,    { 18.0f, 0.0f, 0.0f});
}

void TavernRenderer::draw_hearth_flames(float time_s) {
    struct FlameSpec {
        float x, y, z, sx, sy, sz;
        RGB rgb;
        float phase;
    };
    constexpr FlameSpec flames[4] = {
        { 0.00f, 0.68f, 8.16f, 0.78f, 0.96f, 0.42f, {255, 132, 34}, 0.0f},
        {-0.46f, 0.56f, 8.18f, 0.48f, 0.72f, 0.34f, {255, 168, 48}, 1.4f},
        { 0.46f, 0.54f, 8.18f, 0.46f, 0.72f, 0.34f, {255, 152, 42}, 2.7f},
        { 0.00f, 0.60f, 8.06f, 0.42f, 0.62f, 0.28f, {255, 224, 96}, 4.1f},
    };
    for (const auto& f : flames) {
        const float wobble = 1.0f + 0.16f * std::sin(time_s * 8.5f + f.phase) + 0.08f * std::cos(time_s * 14.3f + f.phase);
        const float sy = std::max(0.35f, f.sy * wobble);
        const float yaw = std::sin(time_s * 4.2f + f.phase) * 14.0f;
        const Vector3 p = to_rl_pos(f.x, f.y, f.z);
        Matrix m = MatrixScale(f.sx, sy, f.sz);
        m = MatrixMultiply(m, MatrixRotateY(to_rl_angle_rad(yaw)));
        m = MatrixMultiply(m, MatrixTranslate(p.x, p.y, p.z));
        unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{f.rgb.r, f.rgb.g, f.rgb.b, 255};
        DrawMesh(unit_cube_mesh_, unlit_mat_, m);
    }
}

void TavernRenderer::draw_scene(
    const logic::TavernWorldData& data,
    const logic::ExplorerPhysics& player,
    bool show_player,
    float time_s,
    float time_of_day
) {
    const float h = std::fmod(time_of_day, 24.0f);
    const bool is_day = (h >= 5.0f && h < 18.0f);

    // Cozy candlelit amber interior atmosphere (`TavernScene::update` lines 1535-1542)
    const float flicker = 1.0f + 0.04f * std::sin(time_s * 5.2f) + 0.025f * std::sin(time_s * 11.7f);
    const float day_boost = is_day ? 1.0f : 0.88f;
    const Vector3 light_dir = Vector3Normalize(to_rl_pos(-0.28f, 0.84f, -0.46f));
    const Vector3 sun_rgb{
        std::min(1.0f, 0.93f * flicker * day_boost),
        std::min(1.0f, 0.77f * flicker * day_boost),
        std::min(1.0f, 0.57f * flicker * day_boost),
    };
    const Vector3 amb_rgb{0.50f * day_boost, 0.41f * day_boost, 0.33f * day_boost};
    lit_rig_.set_lighting(light_dir, sun_rgb, amb_rgb);

    // 2 static batched draw calls for the entire 2-story architecture & furnishings
    lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    DrawMesh(lit_mesh_, lit_mat_, MatrixIdentity());
    DrawMesh(unlit_mesh_, unlit_mat_, MatrixIdentity());

    // Roaring hearth flames
    draw_hearth_flames(time_s);

    // Static placeholder inhabitants (Innkeeper Bramwell, 5 patrons, 3 upstairs guests, Sara the cat)
    for (const auto& npc : data.npcs()) {
        draw_static_npc(npc);
    }
    draw_static_sara(data.cat());

    if (show_player) {
        draw_explorer(player);
    }

    lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;

    // Translucent ground contact shadows
    rlDrawRenderBatchActive();
    rlDisableDepthMask();

    auto draw_shadow = [&](float x, float y, float z, float sx, float sz, float yaw_deg, uint8_t alpha) {
        const Vector3 sp = to_rl_pos(x, y, z);
        Matrix ms = MatrixScale(sx, 0.014f, sz);
        ms = MatrixMultiply(ms, MatrixRotateY(to_rl_angle_rad(yaw_deg)));
        ms = MatrixMultiply(ms, MatrixTranslate(sp.x, sp.y, sp.z));
        unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{14, 10, 8, alpha};
        DrawMesh(unit_cube_mesh_, unlit_mat_, ms);
    };

    for (const auto& npc : data.npcs()) {
        draw_shadow(npc.x, npc.y + 0.050f, npc.z, 0.80f, 0.80f, npc.facing_deg, 95);
    }
    draw_shadow(data.cat().x, data.cat().y + 0.022f, data.cat().z, 0.44f, 0.62f, data.cat().facing_deg, 95);

    if (show_player) {
        const logic::ExplorerLimbPose pose = player.compute_limb_pose();
        draw_shadow(player.x, player.ground_y + 0.054f, player.z, 0.86f * pose.shadow_scale, 0.86f * pose.shadow_scale, player.facing_deg, 115);
    }

    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
}

void TavernRenderer::draw_nameplates_2d(
    const logic::TavernWorldData& data,
    const logic::ExplorerPhysics& player,
    const Camera3D& cam
) const {
    const int player_floor = (player.y >= 2.2f) ? 2 : 1;
    const Vector3 cam_fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));

    auto draw_plate = [&](float wx, float wy, float wz, const std::string& label, Color text_col) {
        const Vector3 wp = to_rl_pos(wx, wy, wz);
        const Vector3 to_pt = Vector3Subtract(wp, cam.position);
        const float dist = Vector3Length(to_pt);
        if (dist > 17.5f || Vector3DotProduct(to_pt, cam_fwd) <= 0.35f) {
            return;
        }
        const Vector2 sc = GetWorldToScreen(wp, cam);
        if (sc.x < -100.0f || sc.x > static_cast<float>(GetScreenWidth() + 100) ||
            sc.y < -40.0f  || sc.y > static_cast<float>(GetScreenHeight() + 40)) {
            return;
        }
        constexpr int font_sz = 13;
        const int tw = MeasureText(label.c_str(), font_sz);
        const float bw = static_cast<float>(tw + 16);
        const float bh = 22.0f;
        const float bx = sc.x - bw * 0.5f;
        const float by = sc.y - bh * 0.5f;
        DrawRectangleRounded(Rectangle{bx, by, bw, bh}, 0.35f, 6, Color{28, 20, 14, 212});
        DrawText(label.c_str(), static_cast<int>(bx) + 8, static_cast<int>(by) + 4, font_sz, text_col);
    };

    for (const auto& npc : data.npcs()) {
        if (npc.floor != player_floor) continue;
        if (npc.room_number != 0) {
            // Avoid drawing upstairs room-guest nameplates through solid room partition walls
            bool can_see_into_room = false;
            for (const auto& rm : data.rooms()) {
                if (rm.room_number == npc.room_number) {
                    const bool inside_rm = (player.x >= rm.min_x && player.x <= rm.max_x && player.z >= rm.min_z && player.z <= rm.max_z);
                    const bool at_doorway = (std::abs(player.x - rm.door_x) < 1.85f && std::abs(player.z - rm.door_z) < 3.6f);
                    can_see_into_room = inside_rm || at_doorway;
                    break;
                }
            }
            if (!can_see_into_room) continue;
        }
        const std::string label = npc.name + " (" + npc.title + ")";
        const Color col = (npc.role == "innkeeper") ? Color{255, 224, 134, 255} : Color{238, 232, 218, 255};
        draw_plate(npc.x, npc.y + 1.98f, npc.z, label, col);
    }

    if (data.cat().floor == player_floor) {
        draw_plate(data.cat().x, data.cat().y + 0.85f, data.cat().z, "Sara (Inn Cat)", Color{255, 216, 162, 255});
    }
}

} // namespace mesa::render
