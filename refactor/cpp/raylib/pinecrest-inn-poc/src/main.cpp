#include "logic/player_physics.hpp"
#include "logic/tavern_data.hpp"
#include "render/coord_adapter.hpp"
#include "render/tavern_renderer.hpp"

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
    const mesa::logic::TavernWorldData& world,
    const mesa::logic::ExplorerPhysics& player,
    const mesa::logic::CameraRigLogic& cam_rig,
    float time_of_day,
    bool show_labels
) {
    DrawRectangleRounded(Rectangle{16, 14, 425, 114}, 0.14f, 8, Color{22, 16, 12, 212});
    DrawRectangleRoundedLinesEx(Rectangle{16, 14, 425, 114}, 0.14f, 8, 1.5f, Color{218, 174, 78, 185});

    DrawText("THE PINECREST INN  [C++17 + raylib 2-Story POC]", 28, 24, 15, Color{252, 224, 142, 255});

    const std::string sub_zone = world.describe_zone_at(player.x, player.y, player.z);
    DrawText(sub_zone.c_str(), 28, 46, 15, Color{242, 206, 154, 255});

    char info_buf[180];
    const int hr = static_cast<int>(time_of_day) % 24;
    std::snprintf(
        info_buf,
        sizeof(info_buf),
        "Cam: %.*s   Clock: %02d:00   Labels: %s   FPS: %d",
        static_cast<int>(cam_rig.mode_label().size()),
        cam_rig.mode_label().data(),
        hr,
        show_labels ? "ON" : "OFF",
        GetFPS()
    );
    DrawText(info_buf, 28, 70, 14, Color{224, 216, 204, 255});

    std::snprintf(
        info_buf,
        sizeof(info_buf),
        "Pos: (%.2f, %.2f, %.2f)   Occupants: %zu NPCs + Sara",
        player.x,
        player.y,
        player.z,
        world.npcs().size()
    );
    DrawText(info_buf, 28, 94, 14, Color{186, 174, 158, 255});

    const char* controls =
        "WASD: Move | Shift: Sprint | Space: Jump | Q/E/Arrows/RMB: Orbit | Wheel: Zoom | V: Cam | F: 1F/2F | N: Names | T: Day/Night | R: Reset";
    const int cw = MeasureText(controls, 13);
    const int cx = std::max(12, (GetScreenWidth() - cw) / 2);
    const int cy = GetScreenHeight() - 32;
    DrawRectangle(cx - 12, cy - 6, cw + 24, 24, Color{18, 12, 10, 195});
    DrawText(controls, cx, cy, 13, Color{216, 204, 188, 255});
}

} // namespace

int main(int argc, char** argv) {
    std::string screenshot_path;
    bool has_custom_spawn = false;
    float spawn_x = 0.0f, spawn_y = 0.0f, spawn_z = 0.0f, spawn_facing = 0.0f;
    float initial_yaw_override = 9999.0f;
    float initial_pitch_override = 9999.0f;
    float walk_forward_sec = 0.0f;
    int start_floor = 1;
    bool start_iso = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else if (std::strcmp(argv[i], "--floor") == 0 && i + 1 < argc) {
            start_floor = std::stoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--pos") == 0 && i + 4 < argc) {
            has_custom_spawn = true;
            spawn_x = std::stof(argv[++i]);
            spawn_y = std::stof(argv[++i]);
            spawn_z = std::stof(argv[++i]);
            spawn_facing = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--yaw") == 0 && i + 1 < argc) {
            initial_yaw_override = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--pitch") == 0 && i + 1 < argc) {
            initial_pitch_override = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--walk") == 0 && i + 1 < argc) {
            walk_forward_sec = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--iso") == 0) {
            start_iso = true;
        }
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "Mesa-Adventure C++17 POC — The Pinecrest Inn (Alpine Valley)");
    SetTargetFPS(60);

    // 1. Engine-free 2-story tavern world & reused ExplorerPhysics + CameraRigLogic (`src/logic/`)
    mesa::logic::TavernWorldData tavern_data;
    mesa::logic::ExplorerPhysics player(tavern_data);

    const auto sp = (start_floor == 2)
        ? mesa::logic::TAVERN_UPSTAIRS_SPAWN
        : mesa::logic::TAVERN_ENTRY_SPAWN;
    if (has_custom_spawn) {
        player.teleport(spawn_x, spawn_z, spawn_facing, spawn_y);
    } else {
        player.teleport(sp.x, sp.z, sp.facing_deg, sp.y);
    }

    mesa::logic::CameraRigLogic cam_rig(
        player.facing_deg,
        start_iso ? mesa::logic::CameraMode::Isometric : mesa::logic::CameraMode::ThirdPerson
    );
    cam_rig.snap_to(player, player.facing_deg);
    if (initial_yaw_override < 9000.0f) {
        cam_rig.snap_to(player, initial_yaw_override);
    }
    if (initial_pitch_override < 9000.0f) {
        cam_rig.orbit(0.0f, initial_pitch_override - cam_rig.pitch_deg());
    }

    if (walk_forward_sec > 0.0f) {
        const int steps = static_cast<int>(walk_forward_sec * 60.0f);
        mesa::logic::PlayerInput walk_in{1.0f, 0.0f, false, false};
        for (int s = 0; s < steps; ++s) {
            player.update_physics(1.0f / 60.0f, walk_in, cam_rig.yaw_deg());
            cam_rig.update(1.0f / 60.0f, player, tavern_data);
        }
    }

    // 2. Raylib 2-story tavern presentation layer (`src/render/`)
    mesa::render::TavernRenderer renderer;
    renderer.init(tavern_data);

    float time_of_day = 14.0f;
    float sim_time = 0.0f;
    bool show_labels = true;
    int frame_counter = 0;

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();
        sim_time += dt;

        if (IsKeyPressed(KEY_V) || IsKeyPressed(KEY_C)) {
            cam_rig.cycle_mode();
        }
        if (IsKeyPressed(KEY_T)) {
            time_of_day = (time_of_day >= 18.0f || time_of_day < 5.0f) ? 14.0f : 22.0f;
        }
        if (IsKeyPressed(KEY_N)) {
            show_labels = !show_labels;
        }
        if (IsKeyPressed(KEY_F)) {
            // Quick convenience hop between Floor 1 entrance and Floor 2 gallery
            const auto next_sp = (player.y < 2.2f)
                ? mesa::logic::TAVERN_UPSTAIRS_SPAWN
                : mesa::logic::TAVERN_ENTRY_SPAWN;
            player.teleport(next_sp.x, next_sp.z, next_sp.facing_deg, next_sp.y);
            cam_rig.snap_to(player, next_sp.facing_deg);
        }
        if (IsKeyPressed(KEY_R)) {
            const auto rst = mesa::logic::TAVERN_ENTRY_SPAWN;
            player.teleport(rst.x, rst.z, rst.facing_deg, rst.y);
            cam_rig.snap_to(player, rst.facing_deg);
        }

        poll_camera_input(dt, cam_rig);
        const mesa::logic::PlayerInput p_in = poll_player_input();
        player.update_physics(dt, p_in, cam_rig.yaw_deg());
        const mesa::logic::CameraPose cam_pose = cam_rig.update(dt, player, tavern_data);

        const float aspect = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(1, GetScreenHeight()));
        Camera3D rl_cam{};
        rl_cam.position = mesa::render::to_rl_pos(cam_pose.position);
        rl_cam.target = mesa::render::to_rl_pos(cam_pose.target);
        rl_cam.up = Vector3{0.0f, 1.0f, 0.0f};
        rl_cam.fovy = mesa::render::hfov_to_vfov_deg(cam_pose.fov_deg, aspect);
        rl_cam.projection = CAMERA_PERSPECTIVE;

        BeginDrawing();
        ClearBackground(Color{24, 18, 14, 255});

        BeginMode3D(rl_cam);
        renderer.draw_scene(tavern_data, player, cam_pose.show_player, sim_time, time_of_day);
        EndMode3D();

        if (show_labels) {
            renderer.draw_nameplates_2d(tavern_data, player, rl_cam);
        }
        draw_hud(tavern_data, player, cam_rig, time_of_day, show_labels);
        EndDrawing();

        if (IsKeyPressed(KEY_F12)) {
            TakeScreenshot("pinecrest_inn_poc_capture.png");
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
