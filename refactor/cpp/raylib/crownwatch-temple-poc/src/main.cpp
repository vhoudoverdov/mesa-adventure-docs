#include "logic/player_physics.hpp"
#include "logic/temple_data.hpp"
#include "render/coord_adapter.hpp"
#include "render/temple_renderer.hpp"

#include <cstdio>
#include <cstring>
#include <raylib.h>
#include <string>

namespace {

mesa::logic::PlayerInput poll_player_input() {
    mesa::logic::PlayerInput in{};
    if (IsKeyDown(KEY_W)) in.move_fwd += 1.0f;
    if (IsKeyDown(KEY_S)) in.move_fwd -= 1.0f;
    if (IsKeyDown(KEY_D)) in.move_right += 1.0f;
    if (IsKeyDown(KEY_A)) in.move_right -= 1.0f;
    in.sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    in.jump = IsKeyPressed(KEY_SPACE) || IsKeyDown(KEY_SPACE);
    return in;
}

void poll_camera_input(float dt, mesa::logic::CameraRigLogic& cam_rig) {
    const float yaw_in =
        ((IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_E)) ? 1.0f : 0.0f) -
        ((IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_Q)) ? 1.0f : 0.0f);
    const float pitch_in =
        (IsKeyDown(KEY_UP)   ? 1.0f : 0.0f) -
        (IsKeyDown(KEY_DOWN) ? 1.0f : 0.0f);

    if (yaw_in != 0.0f || pitch_in != 0.0f) {
        cam_rig.orbit(yaw_in * 88.0f * dt, pitch_in * 44.0f * dt);
    }

    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        const Vector2 delta = GetMouseDelta();
        const float sw = static_cast<float>(std::max(1, GetScreenWidth()));
        const float sh = static_cast<float>(std::max(1, GetScreenHeight()));
        cam_rig.orbit((delta.x / sw) * 200.0f, (delta.y / sh) * 140.0f);
    }

    const float wheel = GetMouseWheelMove();
    if (wheel > 0.0f) {
        cam_rig.adjust_zoom(1.10f);
    } else if (wheel < 0.0f) {
        cam_rig.adjust_zoom(1.0f / 1.10f);
    }
}

void draw_hud(
    const mesa::logic::TempleWorldData& world,
    const mesa::logic::ExplorerPhysics& player,
    const mesa::logic::CameraRigLogic& cam_rig,
    float time_of_day
) {
    // Top-left zone & camera badge matching Mesa-Adventure's clean HUD aesthetic
    DrawRectangleRounded(Rectangle{16, 14, 390, 92}, 0.14f, 8, Color{14, 18, 28, 205});
    DrawRectangleRoundedLinesEx(Rectangle{16, 14, 390, 92}, 0.14f, 8, 1.5f, Color{218, 180, 74, 180});

    DrawText("CROWNWATCH TEMPLE  [C++17 + raylib POC]", 28, 24, 16, Color{248, 224, 142, 255});

    char info_buf[160];
    const int hr = static_cast<int>(time_of_day) % 24;
    std::snprintf(
        info_buf,
        sizeof(info_buf),
        "Cam: %.*s   Clock: %02d:00   FPS: %d",
        static_cast<int>(cam_rig.mode_label().size()),
        cam_rig.mode_label().data(),
        hr,
        GetFPS()
    );
    DrawText(info_buf, 28, 50, 15, Color{210, 222, 240, 255});

    std::snprintf(
        info_buf,
        sizeof(info_buf),
        "Pos: (%.2f, %.2f, %.2f)   Facing: %.0f deg",
        player.x,
        player.y,
        player.z,
        player.facing_deg
    );
    DrawText(info_buf, 28, 74, 14, Color{164, 182, 206, 255});

    // Contextual sanctuary proximity prompt (driven by pure TempleWorldData queries)
    const char* hint = nullptr;
    Color hint_col{238, 242, 250, 255};
    if (world.is_near_exit(player.x, player.z)) {
        hint = "Near Heavy Oak South Door  (Overworld exit zone)";
        hint_col = Color{255, 224, 134, 255};
    } else if (world.is_near_altar(player.x, player.z)) {
        hint = "Sanctuary Marble Altar";
        hint_col = Color{156, 214, 255, 255};
    }
    if (hint != nullptr) {
        const int tw = MeasureText(hint, 16);
        const float bw = static_cast<float>(tw + 32);
        const float bx = (static_cast<float>(GetScreenWidth()) - bw) * 0.5f;
        const float by = static_cast<float>(GetScreenHeight()) - 86.0f;
        DrawRectangleRounded(Rectangle{bx, by, bw, 34.0f}, 0.25f, 8, Color{14, 18, 28, 215});
        DrawText(hint, static_cast<int>(bx) + 16, static_cast<int>(by) + 9, 16, hint_col);
    }

    // Bottom control bar
    const char* controls = "WASD: Move  |  Shift: Sprint  |  Space: Jump  |  Q/E / Arrows / RMB: Orbit  |  Wheel: Zoom  |  V: Camera Mode  |  T: Day/Night  |  R: Reset";
    const int cw = MeasureText(controls, 13);
    const int cx = std::max(16, (GetScreenWidth() - cw) / 2);
    const int cy = GetScreenHeight() - 32;
    DrawRectangle(cx - 12, cy - 6, cw + 24, 24, Color{12, 16, 24, 185});
    DrawText(controls, cx, cy, 13, Color{192, 204, 222, 255});
}

} // namespace

int main(int argc, char** argv) {
    std::string screenshot_path;
    float initial_yaw_override = 9999.0f;
    float walk_forward_sec = 0.0f;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else if (std::strcmp(argv[i], "--yaw") == 0 && i + 1 < argc) {
            initial_yaw_override = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--walk") == 0 && i + 1 < argc) {
            walk_forward_sec = std::stof(argv[++i]);
        }
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "Mesa-Adventure C++17 POC — Crownwatch Temple");
    SetTargetFPS(60);

    // 1. Engine-free game logic instances (`src/logic/`)
    mesa::logic::TempleWorldData temple_data;
    mesa::logic::ExplorerPhysics player(temple_data);
    player.teleport(
        mesa::logic::TEMPLE_ENTRY_SPAWN.x,
        mesa::logic::TEMPLE_ENTRY_SPAWN.z,
        mesa::logic::TEMPLE_ENTRY_SPAWN.facing_deg
    );

    mesa::logic::CameraRigLogic cam_rig(mesa::logic::TEMPLE_ENTRY_SPAWN.facing_deg);
    cam_rig.snap_to(player, mesa::logic::TEMPLE_ENTRY_SPAWN.facing_deg);
    if (initial_yaw_override < 9000.0f) {
        cam_rig.snap_to(player, initial_yaw_override);
    }

    // Optional deterministic pre-step for automated screenshot verification
    if (walk_forward_sec > 0.0f) {
        const int steps = static_cast<int>(walk_forward_sec * 60.0f);
        mesa::logic::PlayerInput walk_in{1.0f, 0.0f, false, false};
        for (int s = 0; s < steps; ++s) {
            player.update_physics(1.0f / 60.0f, walk_in, cam_rig.yaw_deg());
            cam_rig.update(1.0f / 60.0f, player, temple_data);
        }
    }

    // 2. Raylib presentation layer (`src/render/`)
    mesa::render::TempleRenderer renderer;
    renderer.init(temple_data);

    float time_of_day = 12.0f; // Daytime stained-glass sun pools active by default
    int frame_counter = 0;

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();

        if (IsKeyPressed(KEY_V) || IsKeyPressed(KEY_C)) {
            cam_rig.cycle_mode();
        }
        if (IsKeyPressed(KEY_T)) {
            time_of_day = (time_of_day >= 18.0f || time_of_day < 5.0f) ? 12.0f : 22.0f;
        }
        if (IsKeyPressed(KEY_R)) {
            player.teleport(
                mesa::logic::TEMPLE_ENTRY_SPAWN.x,
                mesa::logic::TEMPLE_ENTRY_SPAWN.z,
                mesa::logic::TEMPLE_ENTRY_SPAWN.facing_deg
            );
            cam_rig.snap_to(player, mesa::logic::TEMPLE_ENTRY_SPAWN.facing_deg);
        }

        poll_camera_input(dt, cam_rig);
        const mesa::logic::PlayerInput p_in = poll_player_input();
        player.update_physics(dt, p_in, cam_rig.yaw_deg());
        const mesa::logic::CameraPose cam_pose = cam_rig.update(dt, player, temple_data);

        const float aspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(1, GetScreenHeight()));
        Camera3D rl_cam{};
        rl_cam.position = mesa::render::to_rl_pos(cam_pose.position);
        rl_cam.target = mesa::render::to_rl_pos(cam_pose.target);
        rl_cam.up = Vector3{0.0f, 1.0f, 0.0f};
        rl_cam.fovy = mesa::render::hfov_to_vfov_deg(cam_pose.fov_deg, aspect);
        rl_cam.projection = CAMERA_PERSPECTIVE;

        BeginDrawing();
        ClearBackground(Color{18, 22, 32, 255});

        BeginMode3D(rl_cam);
        renderer.draw_scene(player, cam_pose.show_player, time_of_day);
        EndMode3D();

        draw_hud(temple_data, player, cam_rig, time_of_day);
        EndDrawing();

        if (IsKeyPressed(KEY_F12)) {
            TakeScreenshot("temple_poc_capture.png");
        }

        ++frame_counter;
        if (!screenshot_path.empty() && frame_counter >= 4) {
            TakeScreenshot(screenshot_path.c_str());
            break;
        }
    }

    renderer.unload();
    CloseWindow();
    return 0;
}
