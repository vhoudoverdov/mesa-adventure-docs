// UI layer, transcribed from the original Ursina UI (positions, colours and text in camera.ui units via ugui) and the
// key dispatcher of main.py `handle_input`, so the port plays with the same keys, panels and mouse gestures.
//
//   HUD        : PlayerHealthBarUI + padlock, buff bar, toast banner, hint pill, MMO chat panel (tabs / modes /
//                input), KO overlay, overhead nameplates, floating combat text.
//   Windows    : Character window (Inventory / Equipment / Character / Quest Log tabs, tooltips, drag & drop),
//                merchant dialogue + shop + purchase confirm, campfire cooking, Catch Book, full map + minimap,
//                fast-travel picker, help, exit confirm, mercenary pack.
// All game mutations go through Game's public API.
#pragma once
#include <string>
#include <vector>

#include "../core/game.hpp"
#include "../render/renderer.hpp"
#include "raylib.h"

namespace mesa {

std::string ui_text(const std::string& s);     // mojibake / UTF-8 punctuation -> plain ASCII (console output)
std::string clean_text(const std::string& s);  // mojibake -> proper UTF-8 for the VeraMono atlas

struct Ui {
    // ---- windows / modes (main.py flags)
    bool inv_open = false;
    std::string inv_tab = "inventory";  // inventory | equipment | stats | quests
    bool tabs_locked = false;           // shop / cooking pin the Inventory tab
    bool help = false, fast_travel = false, catch_book = false, exit_confirm = false, merc_inv = false;
    bool hud_hidden = false;            // F1
    int map_mode = 0;                   // 0 off, 1 full, 2 minimap (overworld cycle off -> full -> minimap -> off)
    int ft_sel = 0;
    std::vector<std::string> ft_keys;
    // catch book
    std::string cb_tab = "fishing";
    int cb_idx = 0, cb_scroll = 0;
    bool cb_shiny = false;
    float cb_yaw = 0, cb_spin = 0;  // catch book studio: manual spin (Left/Right, Q/E, RMB drag) + idle sway phase
    // chat
    std::string chat_mode = "compact";  // compact | expanded | off
    std::string chat_tab = "all";       // all | dialogue | combat
    bool chat_input = false;
    std::string chat_buf;
    int chat_scroll = 0;
    // character window interaction
    int selected = -1;                  // picked-up slot (click-to-move)
    int drag_src = -1;
    bool dragging = false;
    float drag_x0 = 0, drag_y0 = 0;
    double last_click_t = -10;
    int last_click_slot = -100;
    double hover_since = 0;
    int hover_key = -1000;
    // merchant
    std::string dialog_npc;             // NPC whose dialogue menu is open (before the shop)
    std::string shop_id;                // open shop
    int shop_page = 0;
    int confirm_entry = -1;
    // right mouse
    double rmb_down_t = 0;
    float rmb_x = 0, rmb_y = 0;
    bool rmb_pending = false;
    // misc
    bool quit = false;
    bool screenshot_request = false;
    std::string save_path = "save/mesa_save.json";
    InputFrame pending;                 // one-shot actions produced by key events this frame
    Texture2D minimap_tex{};
    bool minimap_ready = false;
    std::vector<std::pair<std::string, std::pair<float, float>>> map_centers;
    float tomb_ext_x = 12.5f, tomb_ext_z = 11.8f;

    void init(const Game& g, const std::string& ui_dir);
    void shutdown();
    // One Ursina-style key event ("a", "escape", "left mouse down", "scroll up", ...). Mirrors main.py handle_input.
    void handle_key(Game& g, const std::string& key);
    void handle_char(Game& g, int codepoint);  // chat typing
    // Held inputs (WASD, Shift, Q/E, arrows, RMB orbit / shield) for this frame.
    InputFrame held_input(const Game& g) const;
    // Draw everything; returns true while the pointer is over a UI element.
    bool draw(Game& g, Renderer& r);
    bool pointer_over_ui(const Game& g) const;
    bool blocks_movement() const;  // full-screen windows (map, catch book, fast travel, exit confirm, chat typing)
    void close_all();

    // panel helpers (ui_panels.cpp)
    void open_inventory(bool open);
    void open_shop(Game& g, const std::string& shop);
    void close_shop(Game& g);
    bool inv_pointer_over() const;
    bool inv_mouse_down(Game& g, bool right);  // left / right press inside the Character window
    void inv_mouse_up(Game& g);
    bool shop_click(Game& g);
    bool cooking_click(Game& g, bool right);
    bool catch_book_click(Game& g);
    bool fast_travel_click(Game& g);
    bool chat_click(Game& g);
    bool hud_click(Game& g, bool right);
};

}  // namespace mesa
