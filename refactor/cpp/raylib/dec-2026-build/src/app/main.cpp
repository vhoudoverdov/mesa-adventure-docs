// Mesa Adventure - C++17 / raylib port. Entry point: window, raylib input -> Ursina-style key events
// (Ui::handle_key mirrors main.py handle_input) + held inputs -> InputFrame, the fixed per-frame order
// (input -> Game::update -> render world -> UI), and a scripted --smoke run that visits every zone kind and the UI
// windows and writes screenshots to build/.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

#include "../core/game.hpp"
#include "../render/renderer.hpp"
#include "../render/scene.hpp"
#include "../ui/ui.hpp"
#include "raylib.h"

using namespace mesa;

namespace {

// raylib key code -> Ursina key name (letters lowercase, shifted symbols like '+', '?', '_').
std::string key_name(int k, bool shift) {
    if (k >= KEY_A && k <= KEY_Z) return std::string(1, static_cast<char>('a' + (k - KEY_A)));
    if (k >= KEY_ZERO && k <= KEY_NINE && !shift) return std::string(1, static_cast<char>('0' + (k - KEY_ZERO)));
    if (k >= KEY_F1 && k <= KEY_F12) return "f" + std::to_string(k - KEY_F1 + 1);
    if (k >= KEY_KP_0 && k <= KEY_KP_9) return std::string(1, static_cast<char>('0' + (k - KEY_KP_0)));
    switch (k) {
        case KEY_ESCAPE: return "escape";
        case KEY_ENTER: case KEY_KP_ENTER: return "enter";
        case KEY_SPACE: return "space";
        case KEY_TAB: return "tab";
        case KEY_BACKSPACE: return "backspace";
        case KEY_UP: return "up arrow";
        case KEY_DOWN: return "down arrow";
        case KEY_LEFT: return "left arrow";
        case KEY_RIGHT: return "right arrow";
        case KEY_EQUAL: return shift ? "+" : "=";
        case KEY_MINUS: return shift ? "_" : "-";
        case KEY_KP_ADD: return "+";
        case KEY_KP_SUBTRACT: return "-";
        case KEY_SLASH: return shift ? "?" : "/";
        default: return "";
    }
}

void poll_events(Ui& ui, Game& g) {
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    for (int k = GetKeyPressed(); k != 0; k = GetKeyPressed()) {
        std::string n = key_name(k, shift);
        if (!n.empty()) ui.handle_key(g, n);
    }
    // key repeat for chat backspace
    if (ui.chat_input && IsKeyPressedRepeat(KEY_BACKSPACE)) ui.handle_key(g, "backspace");
    for (int c = GetCharPressed(); c != 0; c = GetCharPressed()) ui.handle_char(g, c);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ui.handle_key(g, "left mouse down");
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) ui.handle_key(g, "left mouse up");
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) ui.handle_key(g, "right mouse down");
    if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT)) ui.handle_key(g, "right mouse up");
    float wh = GetMouseWheelMove();
    if (wh > 0) ui.handle_key(g, "scroll up");
    else if (wh < 0) ui.handle_key(g, "scroll down");
}

InputFrame merge(InputFrame held, const InputFrame& p) {
    held.attack = p.attack;
    held.cast = p.cast;
    held.interact = p.interact;
    held.jump = p.jump;
    held.reel = p.reel;
    held.respawn = p.respawn;
    held.emote = p.emote;
    return held;
}

const Portal* portal_for(const Game& g, const std::string& zone) {
    for (const auto& p : g.overworld.portals)
        if (p.zone == zone) return &p;
    return nullptr;
}

void enter_zone(Game& g, const std::string& zone) {
    const Portal* p = portal_for(g, zone);
    float rx = p ? p->ret_x : 0.f, rz = p ? p->ret_z : 0.f, rf = p ? p->ret_facing : 180.f;
    if (zone.rfind("tomb:", 0) == 0) g.enter_tomb(zone.substr(5), rx, rz, rf, 0);
    else g.enter_interior(zone, rx, rz, rf);
}

std::string next_screenshot_path() {
    std::filesystem::create_directories("screenshots");
    char b[64];
    std::time_t t = std::time(nullptr);
    std::strftime(b, sizeof b, "screenshots/mesa_%Y%m%d_%H%M%S.png", std::localtime(&t));
    return b;
}

}  // namespace

int main(int argc, char** argv) {
    bool smoke = false;
    std::string data = "data/game", art = "data/art", uidir = "data/ui";
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--smoke")) smoke = true;
        else if (!std::strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else if (!std::strcmp(argv[i], "--art") && i + 1 < argc) art = argv[++i];
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | (smoke ? 0 : FLAG_VSYNC_HINT));
    InitWindow(1600, 900, "Mesa Adventure (C++17 / raylib)");
    SetExitKey(KEY_NULL);  // Esc is a game key (close overlay -> exit confirmation)
    SetTargetFPS(smoke ? 0 : 144);

    std::string err;
    Game game;
    if (!game.load(data, art + "/art_meta.json", &err)) {
        std::fprintf(stderr, "data load failed: %s\n", err.c_str());
        CloseWindow();
        return 2;
    }
    Renderer renderer;
    if (!renderer.init(art, &err)) {
        std::fprintf(stderr, "art load failed: %s\n", err.c_str());
        CloseWindow();
        return 3;
    }
    game.new_game(smoke ? 7u : static_cast<uint64_t>(std::time(nullptr)));
    Ui ui;
    ui.init(game, uidir);
    if (!smoke && std::filesystem::exists(ui.save_path) && game.load_save(ui.save_path))
        game.system_chat("Welcome back! (loaded " + ui.save_path + ")", {146, 224, 252});

    int frame = 0;
    double fps_acc = 0;
    int fps_n = 0;
    if (smoke) std::filesystem::create_directories("build");
    while (!ui.quit) {
        if (WindowShouldClose()) {  // window close button: save and quit like the exit confirmation
            ui.quit = true;
            break;
        }
        float dt = smoke ? 1.f / 60.f : GetFrameTime();
        ui.pending = InputFrame{};
        InputFrame in;
        if (smoke) {
            // Scripted tour: walk + swing in the valley, a tomb (two rooms), the tavern and library, every UI window.
            if (frame < 200) {
                in.move_fwd = 1.f;
                in.move_right = frame % 120 < 60 ? 0.3f : -0.3f;
                in.attack = frame % 25 == 0;
            }
            if (frame > 240 && frame < 300) in.move_fwd = 0.7f;
            if (frame > 340 && frame < 410) {
                in.move_fwd = 0.6f;
                in.attack = frame % 20 == 0;
            }
            switch (frame) {
                case 560:
                    game.enter_overworld(62.f, 196.f, 0.f);
                    ui.handle_key(game, "i");
                    break;
                case 575: ui.inv_tab = "equipment"; break;
                case 590: ui.inv_tab = "stats"; break;
                case 600: ui.handle_key(game, "i"); ui.handle_key(game, "m"); break;
                case 612: ui.handle_key(game, "m"); break;  // full -> minimap
                case 625: ui.handle_key(game, "c"); break;
                case 640: ui.handle_key(game, "c"); ui.handle_key(game, "u"); break;
                case 652: ui.handle_key(game, "escape"); ui.handle_key(game, "h"); break;
                case 664: ui.handle_key(game, "h"); ui.handle_key(game, "escape"); break;
                case 676: ui.handle_key(game, "n"); ui.handle_key(game, "escape"); break;
                default: break;
            }
            if (frame > 700 && frame < 785) {
                Monster* t = nullptr;
                for (auto& m : game.monsters)
                    if (m.alive() && !m.is_player_ally && (!t || std::hypot(m.x - game.player.x, m.z - game.player.z) <
                                                                     std::hypot(t->x - game.player.x, t->z - game.player.z)))
                        t = &m;
                if (t) game.player.facing_deg = std::atan2(t->x - game.player.x, t->z - game.player.z) * 57.29578f;
                in.attack = frame % 18 == 0;
            }
        } else {
            poll_events(ui, game);
            in = merge(ui.held_input(game), ui.pending);
        }
        game.update(dt, in);

        SceneLighting L = scene_lighting(game);
        BeginDrawing();
        draw_sky(game, L);  // clears colour + depth
        if (!ui.catch_book && ui.map_mode != 1) {  // full-screen overlays hide the world: skip its draw
            renderer.begin_frame(game.cam_state, L, game.time_s);
            draw_game_world(renderer, game, game.art_meta);
            renderer.end_frame();
        }
        ui.draw(game, renderer);
        EndDrawing();
        if (frame > 30) {
            fps_acc += GetFrameTime();
            ++fps_n;
        }
        // screenshots after EndDrawing capture the finished frame (P / F12)
        if (ui.screenshot_request || (!smoke && IsKeyPressed(KEY_F12))) {
            ui.screenshot_request = false;
            std::string p = next_screenshot_path();
            TakeScreenshot(p.c_str());
            game.toast("Saved screenshot: " + std::filesystem::path(p).filename().string(), 2.8f);
        }
        if (smoke) {
            switch (frame) {
                case 230:
                    TakeScreenshot("build/smoke_overworld.png");
                    enter_zone(game, "tomb:sun_tomb");
                    break;
                case 320: {
                    TakeScreenshot("build/smoke_tomb.png");
                    const TombRoom& r = game.tomb()->rooms[static_cast<size_t>(game.tomb_room())];
                    for (const auto& d : r.doors)
                        if (d.second >= 0) {
                            game.enter_tomb_room(d.second, dir_opposite(d.first));
                            break;
                        }
                    break;
                }
                case 420:
                    TakeScreenshot("build/smoke_tomb_room2.png");
                    enter_zone(game, "tavern");
                    break;
                case 470:
                    TakeScreenshot("build/smoke_tavern.png");
                    enter_zone(game, "library");
                    break;
                case 520:
                    TakeScreenshot("build/smoke_library.png");
                    enter_zone(game, "temple");
                    break;
                case 550: TakeScreenshot("build/smoke_temple.png"); break;
                case 572: TakeScreenshot("build/smoke_ui_inventory.png"); break;
                case 587: TakeScreenshot("build/smoke_ui_equipment.png"); break;
                case 598: TakeScreenshot("build/smoke_ui_stats.png"); break;
                case 610: TakeScreenshot("build/smoke_map.png"); break;
                case 622: TakeScreenshot("build/smoke_minimap.png"); break;
                case 637: TakeScreenshot("build/smoke_catch_book.png"); break;
                case 650: TakeScreenshot("build/smoke_fast_travel.png"); break;
                case 662: TakeScreenshot("build/smoke_help.png"); break;
                case 674: TakeScreenshot("build/smoke_exit_confirm.png"); break;
                case 690: {
                    TakeScreenshot("build/smoke_toast.png");
                    ui.close_all();
                    ui.map_mode = 0;
                    for (const auto& m : game.overworld.raw["monsters"].items())
                        if (m.get_s("temperament") == "aggressive" && m.get_s("species") == "goblin") {
                            game.enter_overworld(m.get_f("x") - 4.f, m.get_f("z") - 4.f, 45.f);
                            break;
                        }
                    break;
                }
                case 785: {
                    TakeScreenshot("build/smoke_combat.png");
                    bool ok = game.save("build/smoke_save.json") && game.load_save("build/smoke_save.json");
                    std::printf("smoke: save/load %s | monsters=%zu level=%d hp=%d/%d log=%zu | avg frame %.2f ms\n", ok ? "ok" : "FAILED",
                                game.monsters.size(), game.progression.level, game.hp, game.max_hp(), game.log.size(),
                                fps_n ? fps_acc / fps_n * 1000.0 : 0.0);
                    for (size_t i = game.log.size() > 12 ? game.log.size() - 12 : 0; i < game.log.size(); ++i)
                        std::printf("  log[%s]: %s\n", game.log[i].channel.c_str(), ui_text(game.log[i].text).c_str());
                    ui.quit = true;
                    break;
                }
                default: break;
            }
        }
        ++frame;
    }
    if (!smoke) {
        std::filesystem::create_directories("save");
        game.save(ui.save_path);
    }
    ui.shutdown();
    renderer.shutdown();
    CloseWindow();
    return 0;
}
