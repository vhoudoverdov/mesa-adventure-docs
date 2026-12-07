#include "temple_renderer.hpp"
#include "coord_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <raymath.h>
#include <rlgl.h>

namespace mesa::render {

void TempleRenderer::init(const logic::TempleWorldData& data) {
    lit_rig_.init();

    BoxBatchBuilder lit_b;
    BoxBatchBuilder unlit_b;
    lit_b.reserve_boxes(180);
    unlit_b.reserve_boxes(420);
    build_architecture(data, lit_b, unlit_b);

    lit_mesh_ = lit_b.upload_mesh();
    unlit_mesh_ = unlit_b.upload_mesh();

    // Unit cube with bound white vertex colors for dynamic articulated avatar parts & sun pools
    BoxBatchBuilder cube_b;
    cube_b.reserve_boxes(1);
    cube_b.add_box_logical(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, {255, 255, 255}, 255);
    unit_cube_mesh_ = cube_b.upload_mesh();

    lit_mat_ = LoadMaterialDefault();
    lit_mat_.shader = lit_rig_.shader;

    unlit_mat_ = LoadMaterialDefault();

    // Translucent stained-glass sun pools on nave floor (`_build_stained_glass_sun_pools`)
    sun_pools_ = {
        {-4.2f, -6.3f, 3.8f, 1.5f, { 86, 214,  96}},
        {-4.2f, -2.1f, 3.8f, 1.5f, {238, 118,  92}},
        {-4.2f,  2.1f, 3.8f, 1.5f, { 92, 178, 248}},
        { 4.2f, -6.3f, 3.8f, 1.5f, {244, 174,  72}},
        { 4.2f, -2.1f, 3.8f, 1.5f, { 92, 212, 108}},
        { 4.2f,  2.1f, 3.8f, 1.5f, {198,  96, 214}},
        { 0.0f,  5.2f, 3.4f, 2.2f, {252, 198,  92}},
    };
}

void TempleRenderer::unload() {
    UnloadMesh(lit_mesh_);
    UnloadMesh(unlit_mesh_);
    UnloadMesh(unit_cube_mesh_);
    lit_mat_.shader = Shader{}; // Unloaded via lit_rig_
    UnloadMaterial(lit_mat_);
    UnloadMaterial(unlit_mat_);
    lit_rig_.unload();
}

void TempleRenderer::build_architecture(
    const logic::TempleWorldData& data,
    BoxBatchBuilder& lit_b,
    BoxBatchBuilder& unlit_b
) {
    const float hx = logic::TEMPLE_HALF_X;
    const float hz = logic::TEMPLE_HALF_Z;
    const float cy = logic::TEMPLE_CEIL_Y;

    constexpr RGB stone_light    {196, 198, 204};
    constexpr RGB stone_mid      {162, 166, 174};
    constexpr RGB stone_dark     {108, 114, 126};
    constexpr RGB oak_dark       { 74,  48,  30};
    constexpr RGB oak_mid        {116,  78,  48};
    constexpr RGB sanctuary_blue { 44,  86, 168};
    constexpr RGB sanctuary_white{238, 242, 250};
    constexpr RGB gold           {218, 180,  74};
    constexpr RGB candle_glow    {255, 224, 134};

    // 1. Pale limestone nave floor + royal-blue & white-gold aisle runner
    lit_b.add_box_logical(0.0f, -0.25f, 0.0f, hx * 2.0f + 1.0f, 0.50f, hz * 2.0f + 1.0f, stone_dark);
    for (int ix = -4; ix <= 4; ++ix) {
        const RGB slab = (ix % 2 == 0) ? stone_light : stone_mid;
        lit_b.add_box_logical(ix * 1.95f, 0.01f, 0.0f, 1.90f, 0.03f, hz * 2.0f - 0.2f, slab);
    }
    lit_b.add_box_logical(0.0f, 0.034f, -1.6f, 2.60f, 0.024f, 18.2f, sanctuary_blue);
    lit_b.add_box_logical(0.0f, 0.042f, -1.6f, 2.10f, 0.020f, 17.6f, gold);
    lit_b.add_box_logical(0.0f, 0.048f, -1.6f, 1.76f, 0.020f, 17.0f, {36, 72, 148});

    // 2. Limestone walls, stone pilasters & vaulted timber ceiling beams
    lit_b.add_box_logical(0.0f, cy * 0.5f,  hz + 0.3f, hx * 2.0f + 1.2f, cy + 0.4f, 0.6f, stone_light);
    lit_b.add_box_logical(0.0f, cy * 0.5f, -hz - 0.3f, hx * 2.0f + 1.2f, cy + 0.4f, 0.6f, stone_light);
    lit_b.add_box_logical( hx + 0.3f, cy * 0.5f, 0.0f, 0.6f, cy + 0.4f, hz * 2.0f + 1.2f, stone_light);
    lit_b.add_box_logical(-hx - 0.3f, cy * 0.5f, 0.0f, 0.6f, cy + 0.4f, hz * 2.0f + 1.2f, stone_light);
    lit_b.add_box_logical(0.0f, cy + 0.25f, 0.0f, hx * 2.0f + 1.2f, 0.50f, hz * 2.0f + 1.2f, oak_dark);

    constexpr float beam_zs[5] = {-8.5f, -4.2f, 0.0f, 4.2f, 8.5f};
    for (int i = 0; i < 5; ++i) {
        const float bz = beam_zs[i];
        lit_b.add_box_logical(0.0f, cy - 0.20f, bz, hx * 2.0f, 0.36f, 0.32f, oak_mid);
        lit_b.add_box_logical(-hx + 0.22f, cy * 0.5f, bz, 0.44f, cy, 0.44f, stone_mid);
        lit_b.add_box_logical( hx - 0.22f, cy * 0.5f, bz, 0.44f, cy, 0.44f, stone_mid);

        // Blue-and-white sanctuary banners hanging between columns
        if (i >= 1 && i <= 3) {
            for (float sx : {-hx + 0.14f, hx - 0.14f}) {
                lit_b.add_box_logical(sx, 3.65f, bz + 2.0f, 0.08f, 2.20f, 0.78f, sanctuary_blue);
                lit_b.add_box_logical(sx, 3.65f, bz + 2.0f, 0.10f, 0.72f, 0.18f, sanctuary_white);
                lit_b.add_box_logical(sx, 3.72f, bz + 2.0f, 0.10f, 0.18f, 0.54f, sanctuary_white);
            }
        }
    }

    // Heavy Oak South Exit Door
    lit_b.add_box_logical(0.0f, 1.55f, -hz + 0.08f, 2.40f, 3.10f, 0.24f, oak_dark);
    lit_b.add_box_logical(0.0f, 1.48f, -hz + 0.16f, 1.92f, 2.86f, 0.16f, {96, 60, 36});
    lit_b.add_box_logical(0.58f, 1.35f, -hz + 0.26f, 0.14f, 0.18f, 0.10f, gold);
    unlit_b.add_box_logical(0.0f, 3.30f, -hz + 0.30f, 0.52f, 0.28f, 0.20f, candle_glow);

    // Tall Arched Grand Stained-Glass Window on North Wall behind Altar
    add_stained_glass_window(lit_b, unlit_b, {0.0f, 3.25f, hz - 0.08f}, 'S', 3.5f, 4.0f, "grand_mosaic");

    // Six Tall Gothic Stained-Glass Lancet Windows along West & East Nave Walls
    constexpr float win_zs[3] = {-6.3f, -2.1f, 2.1f};
    for (int idx = 0; idx < 3; ++idx) {
        const std::string_view st_w = (idx % 2 == 0) ? "emerald_lancet" : "jewel_rose";
        const std::string_view st_e = (idx % 2 == 0) ? "jewel_rose" : "emerald_lancet";
        add_stained_glass_window(lit_b, unlit_b, {-hx + 0.08f, 3.20f, win_zs[idx]}, 'E', 1.85f, 3.35f, st_w);
        add_stained_glass_window(lit_b, unlit_b, { hx - 0.08f, 3.20f, win_zs[idx]}, 'W', 1.85f, 3.35f, st_e);
    }

    // Two Flanking Stained-Glass Lancets on South Wall beside Entrance Door
    add_stained_glass_window(lit_b, unlit_b, {-4.4f, 3.10f, -hz + 0.08f}, 'N', 1.75f, 3.10f, "jewel_rose");
    add_stained_glass_window(lit_b, unlit_b, { 4.4f, 3.10f, -hz + 0.08f}, 'N', 1.75f, 3.10f, "emerald_lancet");

    // 3. Carved Oak Sanctuary Pews (driven directly by engine-free TempleWorldData::pews())
    for (const auto& p : data.pews()) {
        lit_b.add_box_logical(p.cx, 0.44f, p.cz, p.half_w * 2.0f, 0.12f, p.half_d * 1.8f, oak_mid);
        lit_b.add_box_logical(p.cx, 0.84f, p.cz - p.half_d * 0.78f, p.half_w * 2.0f, 0.72f, 0.12f, oak_dark);
        lit_b.add_box_logical(p.cx - p.half_w + 0.12f, 0.38f, p.cz, 0.16f, 0.76f, p.half_d * 1.8f, oak_dark);
        lit_b.add_box_logical(p.cx + p.half_w - 0.12f, 0.38f, p.cz, 0.16f, 0.76f, p.half_d * 1.8f, oak_dark);
    }

    // 4. White Marble Sanctuary Altar with Blue Cloth, Golden Cross & Candelabra
    const float ax = logic::TEMPLE_ALTAR_POS.x;
    const float az = logic::TEMPLE_ALTAR_POS.z;
    lit_b.add_box_logical(ax, 0.10f, az, 4.80f, 0.20f, 2.40f, stone_mid);
    lit_b.add_box_logical(ax, 0.68f, az, 3.00f, 1.02f, 1.15f, sanctuary_white);
    lit_b.add_box_logical(ax, 1.22f, az, 3.25f, 0.12f, 1.30f, stone_light);
    lit_b.add_box_logical(ax, 0.72f, az - 0.60f, 1.40f, 0.86f, 0.06f, sanctuary_blue);
    lit_b.add_box_logical(ax, 0.78f, az - 0.64f, 0.14f, 0.52f, 0.04f, gold);
    lit_b.add_box_logical(ax, 0.84f, az - 0.64f, 0.38f, 0.14f, 0.04f, gold);

    for (float cx_c : {-1.20f, -0.82f, 0.82f, 1.20f}) {
        lit_b.add_box_logical(ax + cx_c, 1.44f, az, 0.10f, 0.32f, 0.10f, sanctuary_white);
        unlit_b.add_box_logical(ax + cx_c, 1.66f, az, 0.11f, 0.16f, 0.11f, candle_glow);
    }

    // 5. Hanging Sanctuary Chandeliers
    for (float chz : {-6.0f, 0.0f, 6.0f}) {
        lit_b.add_box_logical(0.0f, cy - 0.72f, chz, 0.08f, 1.05f, 0.08f, gold);
        lit_b.add_box_logical(0.0f, cy - 1.22f, chz, 1.65f, 0.10f, 0.14f, gold);
        lit_b.add_box_logical(0.0f, cy - 1.22f, chz, 0.14f, 0.10f, 1.65f, gold);
        constexpr float offsets[4][2] = {{-0.72f, 0.0f}, {0.72f, 0.0f}, {0.0f, -0.72f}, {0.0f, 0.72f}};
        for (const auto& o : offsets) {
            unlit_b.add_box_logical(o[0], cy - 1.04f, chz + o[1], 0.14f, 0.20f, 0.14f, candle_glow);
        }
    }
}

void TempleRenderer::add_stained_glass_window(
    BoxBatchBuilder& lit_b,
    BoxBatchBuilder& unlit_b,
    logic::Vec3f pos,
    char facing,
    float width,
    float height,
    std::string_view style
) {
    float ux = 0.0f, uz = 0.0f, nx = 0.0f, nz = 0.0f;
    if (facing == 'S')      { ux =  1.0f; uz =  0.0f; nx =  0.0f; nz = -1.0f; }
    else if (facing == 'N') { ux = -1.0f; uz =  0.0f; nx =  0.0f; nz =  1.0f; }
    else if (facing == 'E') { ux =  0.0f; uz = -1.0f; nx =  1.0f; nz =  0.0f; }
    else                    { ux =  0.0f; uz =  1.0f; nx = -1.0f; nz =  0.0f; }

    auto wbox = [&](BoxBatchBuilder& b, float u, float y, float d, float su, float sy, float sd, RGB rgb) {
        const float wx = pos.x + u * ux + d * nx;
        const float wz = pos.z + u * uz + d * nz;
        const float sx = (std::abs(ux) > 0.5f) ? su : sd;
        const float sz = (std::abs(uz) > 0.5f) ? su : sd;
        b.add_box_logical(wx, pos.y + y, wz, sx, sy, sz, rgb);
    };

    constexpr RGB stone_frame{98, 104, 118};
    constexpr RGB lead_dark  {28,  30,  38};

    // Outer stone lancet frame + stepped Gothic arch cap + sill
    wbox(lit_b,  0.0f, -height * 0.5f - 0.08f, 0.06f, width + 0.36f, 0.18f, 0.24f, stone_frame);
    wbox(lit_b, -width * 0.5f - 0.09f, 0.0f,   0.04f, 0.18f, height + 0.12f, 0.20f, stone_frame);
    wbox(lit_b,  width * 0.5f + 0.09f, 0.0f,   0.04f, 0.18f, height + 0.12f, 0.20f, stone_frame);
    wbox(lit_b,  0.0f,  height * 0.5f + 0.08f, 0.04f, width + 0.28f, 0.18f, 0.20f, stone_frame);
    wbox(lit_b,  0.0f,  height * 0.5f + 0.26f, 0.04f, width * 0.72f, 0.20f, 0.20f, stone_frame);
    wbox(lit_b,  0.0f,  height * 0.5f + 0.42f, 0.04f, width * 0.38f, 0.16f, 0.20f, stone_frame);

    // Dark lead backing pane
    wbox(lit_b, 0.0f, 0.0f, 0.01f, width + 0.02f, height + 0.02f, 0.04f, lead_dark);

    int cols = 5, rows = 8;
    RGB border_c[3];
    RGB inner_top[4];
    RGB inner_bot[4];

    if (style == "grand_mosaic") {
        cols = 7; rows = 9;
        border_c[0] = {38, 92, 206}; border_c[1] = {48, 152, 218}; border_c[2] = {34, 134, 174};
        inner_top[0] = {248, 194, 62}; inner_top[1] = {236, 98, 42}; inner_top[2] = {218, 48, 58}; inner_top[3] = {252, 224, 118};
        inner_bot[0] = {156, 52, 168}; inner_bot[1] = {196, 44, 96}; inner_bot[2] = {56, 178, 224}; inner_bot[3] = {242, 154, 54};
    } else if (style == "emerald_lancet") {
        cols = 5; rows = 8;
        border_c[0] = {236, 188, 74}; border_c[1] = {238, 226, 194}; border_c[2] = {214, 154, 58};
        inner_top[0] = {76, 198, 72}; inner_top[1] = {118, 224, 88}; inner_top[2] = {52, 168, 62}; inner_top[3] = {156, 236, 114};
        inner_bot[0] = {196, 48, 74}; inner_bot[1] = {58, 192, 92}; inner_bot[2] = {228, 168, 56}; inner_bot[3] = {178, 58, 86};
    } else {
        cols = 5; rows = 8;
        border_c[0] = {42, 84, 196}; border_c[1] = {218, 52, 64}; border_c[2] = {246, 192, 62};
        inner_top[0] = {228, 54, 66}; inner_top[1] = {250, 198, 68}; inner_top[2] = {52, 174, 234}; inner_top[3] = {72, 204, 108};
        inner_bot[0] = {56, 118, 224}; inner_bot[1] = {218, 62, 128}; inner_bot[2] = {244, 172, 58}; inner_bot[3] = {64, 196, 124};
    }

    const float tile_w = width / static_cast<float>(cols);
    const float tile_h = height / static_cast<float>(rows);
    constexpr float gap = 0.036f;
    const int mid_c = cols / 2;
    const int mid_r = rows / 2;

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const float u = -width * 0.5f + (static_cast<float>(c) + 0.5f) * tile_w;
            const float y = -height * 0.5f + (static_cast<float>(r) + 0.5f) * tile_h;
            const bool is_border = (c == 0 || c == cols - 1 || r == 0 || r == rows - 1);
            RGB rgb{};
            if (style == "grand_mosaic" && ((c == mid_c && r >= 2 && r <= 6) || (r == mid_r + 1 && c >= 2 && c <= cols - 3))) {
                rgb = (c == mid_c && r == mid_r + 1) ? RGB{255, 242, 196} : RGB{252, 214, 106};
            } else if (is_border) {
                rgb = border_c[(r + c) % 3];
            } else if (style == "emerald_lancet" && r <= 1) {
                rgb = inner_bot[(r * 3 + c) % 4];
            } else if (r >= rows / 2) {
                rgb = inner_top[(r * 2 + c * 3) % 4];
            } else {
                rgb = inner_bot[(r * 3 + c * 2) % 4];
            }
            wbox(unlit_b, u, y, 0.045f, std::max(0.06f, tile_w - gap), std::max(0.06f, tile_h - gap), 0.03f, rgb);
        }
    }

    // Dark wrought-iron cross mullions
    wbox(lit_b, 0.0f,  0.0f,           0.07f, 0.06f, height, 0.04f, lead_dark);
    wbox(lit_b, 0.0f,  height * 0.14f, 0.07f, width, 0.06f,  0.04f, lead_dark);
    wbox(lit_b, 0.0f, -height * 0.22f, 0.07f, width, 0.06f,  0.04f, lead_dark);
}

void TempleRenderer::draw_explorer(const logic::ExplorerPhysics& player) {
    const logic::ExplorerLimbPose pose = player.compute_limb_pose();

    // Root transform in OpenGL right-handed space (`raymath` MatrixMultiply(A, B) applies A first, then B)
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

    // Articulated legs (`core/player.py` lines 88-92)
    draw_pivoted_limb(-0.14f, 0.50f, 0.0f, pose.leg_l_pitch_deg, 0.0f, -0.24f, 0.0f, 0.20f, 0.50f, 0.22f, {52, 60, 86});
    draw_pivoted_limb( 0.14f, 0.50f, 0.0f, pose.leg_r_pitch_deg, 0.0f, -0.24f, 0.0f, 0.20f, 0.50f, 0.22f, {52, 60, 86});

    // Teal cloak / torso
    draw_body_part(0.0f, 0.78f, 0.0f, 0.56f, 0.58f, 0.36f, {38, 198, 218});

    // Swinging arms
    draw_pivoted_limb(-0.36f, 0.96f, 0.0f, pose.arm_l_pitch_deg, 0.0f, -0.20f, 0.0f, 0.15f, 0.44f, 0.18f, {32, 168, 192});
    draw_pivoted_limb( 0.36f, 0.96f, 0.0f, pose.arm_r_pitch_deg, 0.0f, -0.20f, 0.0f, 0.15f, 0.44f, 0.18f, {32, 168, 192});

    // Warm amber adventurer backpack on back (-Z in logical frame)
    draw_body_part(0.0f, 0.82f, -0.25f, 0.40f, 0.46f, 0.24f, {244, 174, 54});

    // Coral scarf
    draw_body_part(0.0f, 1.09f, 0.0f, 0.48f, 0.14f, 0.40f, {246, 86, 86});

    // Head + western mesa wide-brim explorer hat
    draw_body_part(0.0f, 1.32f, 0.0f, 0.38f, 0.36f, 0.38f, {246, 208, 174});
    draw_body_part(0.0f, 1.54f, 0.0f, 0.68f, 0.10f, 0.68f, {162, 102, 54});
    draw_body_part(0.0f, 1.65f, 0.0f, 0.36f, 0.18f, 0.36f, {146,  90, 48});

    // Restore white diffuse for batched static draw calls
    lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
}

void TempleRenderer::draw_scene(
    const logic::ExplorerPhysics& player,
    bool show_player,
    float time_of_day
) {
    const float h = std::fmod(time_of_day, 24.0f);
    const bool is_day = (h >= 5.0f && h < 18.0f);

    // Lighting matches Crownwatch noon vs. warm sanctuary candlelight night (`atmosphere.py`)
    const Vector3 light_dir = Vector3Normalize(to_rl_pos(-0.34f, 0.82f, 0.46f));
    const Vector3 sun_rgb = is_day ? Vector3{1.00f, 0.94f, 0.85f} : Vector3{0.62f, 0.54f, 0.68f};
    const Vector3 amb_rgb = is_day ? Vector3{0.46f, 0.49f, 0.56f} : Vector3{0.34f, 0.32f, 0.44f};
    lit_rig_.set_lighting(light_dir, sun_rgb, amb_rgb);

    // 2 static batched draw calls for the entire sanctuary (1 lit, 1 unlit/emissive)
    lit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    DrawMesh(lit_mesh_, lit_mat_, MatrixIdentity());
    DrawMesh(unlit_mesh_, unlit_mat_, MatrixIdentity());

    if (show_player) {
        draw_explorer(player);
    }

    // Translucent pass (depth test ON, depth mask OFF so overlapping floor decals never clip)
    rlDrawRenderBatchActive();
    rlDisableDepthMask();

    if (is_day) {
        for (const auto& sp : sun_pools_) {
            const Vector3 p = to_rl_pos(sp.x, 0.062f, sp.z);
            const Matrix m = MatrixMultiply(MatrixScale(sp.sx, 0.008f, sp.sz), MatrixTranslate(p.x, p.y, p.z));
            unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{sp.rgb.r, sp.rgb.g, sp.rgb.b, 56};
            DrawMesh(unit_cube_mesh_, unlit_mat_, m);
        }
    }

    if (show_player) {
        const logic::ExplorerLimbPose pose = player.compute_limb_pose();
        const Vector3 sp = to_rl_pos(player.x, player.ground_y + 0.068f, player.z);
        Matrix ms = MatrixScale(0.86f * pose.shadow_scale, 0.015f, 0.86f * pose.shadow_scale);
        ms = MatrixMultiply(ms, MatrixRotateY(to_rl_angle_rad(player.facing_deg)));
        ms = MatrixMultiply(ms, MatrixTranslate(sp.x, sp.y, sp.z));
        unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = Color{12, 16, 24, 115};
        DrawMesh(unit_cube_mesh_, unlit_mat_, ms);
    }

    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    unlit_mat_.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
}

} // namespace mesa::render
