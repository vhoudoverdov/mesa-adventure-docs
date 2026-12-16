// HUD + key dispatcher (main.py handle_input) + full-screen overlays (help, fast travel, exit confirm, KO).
#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "../render/scene.hpp"
#include "ui_common.hpp"
#include "ui_panels.hpp"

namespace mesa {

using namespace uic;

// ------------------------------------------------------------------ text cleaning
static const char* mojibake_fix(const std::string& s, size_t j, size_t& len) {
    // UTF-8 punctuation decoded as cp1252 and re-encoded: "\xC3\xA2\xE2\x82\xAC" + one more char
    auto at = [&](const char* seq) { return s.compare(j, std::strlen(seq), seq) == 0; };
    len = 1;
    if (j < s.size()) {
        unsigned char lead = static_cast<unsigned char>(s[j]);
        len = (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 1;
    }
    if (at("\xE2\x84\xA2") || at("\xCB\x9C")) return "'";
    if (at("\xC5\x93") || at("\xC2\x9D")) return "\"";
    if (at("\xC2\xA6")) return "...";
    if (at("\xE2\x80\x9D")) return "\xE2\x80\x94";  // em dash
    if (at("\xE2\x80\x9C")) return "\xE2\x80\x93";  // en dash
    return "-";
}

std::string clean_text(const std::string& s) {
    if (s.find("\xC3\xA2\xE2\x82\xAC") == std::string::npos && s.find("\xC3\x82\xC2\xB7") == std::string::npos) return s;
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s.compare(i, 5, "\xC3\xA2\xE2\x82\xAC") == 0) {
            size_t len;
            o += mojibake_fix(s, i + 5, len);
            i += 5 + len - 1;
        } else if (s.compare(i, 4, "\xC3\x82\xC2\xB7") == 0) {
            o += "\xC2\xB7";
            i += 3;
        } else {
            o += s[i];
        }
    }
    return o;
}

std::string ui_text(const std::string& in) {
    std::string s = clean_text(in), o;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            o += static_cast<char>(c);
        } else if (c == 0xE2 && i + 2 < s.size()) {
            unsigned char b1 = static_cast<unsigned char>(s[i + 1]), b2 = static_cast<unsigned char>(s[i + 2]);
            if (b1 == 0x80 && (b2 == 0x93 || b2 == 0x94)) o += '-';
            else if (b1 == 0x80 && (b2 == 0x98 || b2 == 0x99)) o += '\'';
            else if (b1 == 0x80 && (b2 == 0x9C || b2 == 0x9D)) o += '"';
            else if (b1 == 0x80 && b2 == 0xA6) o += "...";
            else o += '*';
            i += 2;
        } else if (c == 0xC2 && i + 1 < s.size()) {
            o += static_cast<unsigned char>(s[i + 1]) == 0xB7 ? '-' : ' ';
            ++i;
        } else if (c == 0xC3 && i + 1 < s.size()) {
            const char* map = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
            unsigned char b = static_cast<unsigned char>(s[i + 1]);
            if (b >= 0x80 && b <= 0xBF) o += map[b - 0x80];
            ++i;
        }
    }
    return o;
}

// ------------------------------------------------------------------ lifecycle
void Ui::init(const Game& g, const std::string& ui_dir) {
    ug::init(ui_dir);
    // minimap texture: raw RGBA rows South -> North (map_ui._build_overworld_map_texture); flip so North is up
    std::ifstream f(ui_dir + "/minimap_256.rgba", std::ios::binary);
    std::vector<unsigned char> px(256 * 256 * 4);
    if (f.read(reinterpret_cast<char*>(px.data()), static_cast<std::streamsize>(px.size()))) {
        std::vector<unsigned char> flip(px.size());
        for (int r = 0; r < 256; ++r) std::memcpy(&flip[static_cast<size_t>(r) * 1024], &px[static_cast<size_t>(255 - r) * 1024], 1024);
        Image img{flip.data(), 256, 256, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        minimap_tex = LoadTextureFromImage(img);
        SetTextureFilter(minimap_tex, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(minimap_tex, TEXTURE_WRAP_CLAMP);
        minimap_ready = minimap_tex.id != 0;
    }
    Json meta = Json::load_file(ui_dir + "/map_meta.json");
    for (const auto& [k, v] : meta["centers"].entries()) {
        if (k == "TOMB_EXTERIOR") {
            tomb_ext_x = v[0].f();
            tomb_ext_z = v[1].f();
        } else {
            map_centers.push_back({k, {v[0].f(), v[1].f()}});
        }
    }
    // main.py _ft_keys order (two columns)
    static const char* order[] = {"mesa", "valley", "alpine", "taiga", "prairie", "dwarven", "fen",
                                  "badlands", "coast", "hollow", "caldera", "dark_forest", "crownwatch"};
    for (const char* k : order)
        for (const auto& s : g.overworld.fast_travel)
            if (s.biome == k) ft_keys.push_back(k);
    for (const auto& s : g.overworld.fast_travel)
        if (std::find(ft_keys.begin(), ft_keys.end(), s.biome) == ft_keys.end()) ft_keys.push_back(s.biome);
}

void Ui::shutdown() {
    if (minimap_ready) UnloadTexture(minimap_tex);
    ug::shutdown();
}

void Ui::close_all() {
    inv_open = help = fast_travel = catch_book = exit_confirm = merc_inv = false;
    map_mode = map_mode == 2 ? 2 : 0;
    tabs_locked = false;
}

bool Ui::blocks_movement() const { return map_mode == 1 || catch_book || fast_travel || exit_confirm || chat_input; }

// ------------------------------------------------------------------ held input
InputFrame Ui::held_input(const Game& g) const {
    InputFrame in;
    if (!blocks_movement()) {
        bool w = IsKeyDown(KEY_W), s = IsKeyDown(KEY_S), a = IsKeyDown(KEY_A), d = IsKeyDown(KEY_D);
        in.move_fwd = (w ? 1.f : 0.f) - (s ? 1.f : 0.f);
        in.move_right = (d ? 1.f : 0.f) - (a ? 1.f : 0.f);
        in.sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        // camera: Q/E + Left/Right yaw, Up/Down pitch (main.py update: held_keys)
        in.yaw_in = ((IsKeyDown(KEY_E) || IsKeyDown(KEY_RIGHT)) ? 1.f : 0.f) - ((IsKeyDown(KEY_Q) || IsKeyDown(KEY_LEFT)) ? 1.f : 0.f);
        in.pitch_in = (IsKeyDown(KEY_UP) ? 1.f : 0.f) - (IsKeyDown(KEY_DOWN) ? 1.f : 0.f);
    }
    // RMB held = camera orbit (mouse velocity in UI units, like Ursina's mouse.velocity) + shield raise
    bool rmb = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && rmb_pending;
    if (rmb && !catch_book && map_mode != 1) {
        Vector2 md = GetMouseDelta();
        float h = static_cast<float>(std::max(1, GetScreenHeight()));
        in.mouse_orbit = true;
        in.mouse_dx = md.x / h;
        in.mouse_dy = -md.y / h;
        in.shield = !g.ko;
    }
    return in;
}

bool Ui::pointer_over_ui(const Game& g) const {
    float mx = ug::mouse_x(), my = ug::mouse_y();
    if (inv_pointer_over()) return true;
    if (!shop_id.empty() && std::fabs(mx + 0.34f) <= 0.29f && std::fabs(my - 0.02f) <= 0.42f) return true;
    if (g.cooking.open && std::fabs(mx + 0.30f) <= 0.28f && std::fabs(my - 0.04f) <= 0.31f) return true;
    if (!hud_hidden) {
        if (std::fabs(mx) <= 0.191f && std::fabs(my + 0.452f) <= 0.022f) return true;  // HP bar
        if (chat_mode != "off") {
            bool ex = chat_mode == "expanded";
            float cx = ex ? 0.f : (g.zone_kind() == ZoneKind::Tomb ? -0.02f : -0.465f), cy = ex ? 0.01f : -0.315f;
            float w = ex ? 1.24f : 0.82f, h = ex ? 0.66f : 0.24f;
            if (std::fabs(mx - cx) <= w * 0.5f && std::fabs(my - cy) <= h * 0.5f) return true;
        }
        if (map_mode == 2 && std::fabs(mx + 0.695f) <= 0.179f && std::fabs(my - 0.295f) <= 0.188f) return true;
    }
    return map_mode == 1 || catch_book || fast_travel || exit_confirm || help || !dialog_npc.empty() || merc_inv;
}

// ------------------------------------------------------------------ key dispatcher (main.py handle_input)
static bool is_ranged_or_staff_spell_item(const Game& g) {
    for (const auto& it : g.inventory.equipped_items())
        if (it->has_usable_spell_charges()) return true;
    return g.weapon && g.weapon->is_staff;
}

void Ui::handle_key(Game& g, const std::string& key) {
    // 1. exit confirmation
    if (exit_confirm) {
        if (key == "y" || key == "enter") quit = true;
        else if (key == "n" || key == "escape") exit_confirm = false;
        else if (key == "left mouse down") {
            float mx = ug::mouse_x(), my = ug::mouse_y();
            if (std::fabs(mx + 0.115f) <= 0.10f && std::fabs(my + 0.042f) <= 0.031f) quit = true;
            else if (std::fabs(mx - 0.115f) <= 0.10f && std::fabs(my + 0.042f) <= 0.031f) exit_confirm = false;
        }
        return;
    }
    // 2. knocked out: only respawn / screenshot
    if (g.ko) {
        if (key == "space" || key == "enter" || key == "r") pending.respawn = true;
        else if (key == "p") screenshot_request = true;
        return;
    }
    // 3. chat input line
    if (chat_input) {
        if (key == "escape") {
            chat_input = false;
            chat_buf.clear();
        } else if (key == "enter") {
            std::string t = trim(chat_buf);
            chat_input = false;
            chat_buf.clear();
            if (!t.empty()) {
                static const char* emotes[] = {"wave", "sit", "dance", "bow", "cheer"};
                bool handled = false;
                if (t[0] == '/') {
                    std::string cmd = lower(t.substr(1));
                    for (const char* e : emotes)
                        if (cmd == e) {
                            pending.emote = e;
                            handled = true;
                        }
                    if (!handled) g.toast("Unknown command: " + t, 2.0f);
                    handled = true;
                }
                if (!handled) g.dialogue("You", g.biome_short(), t, {124, 242, 184});
            }
        } else if (key == "backspace" && !chat_buf.empty()) {
            // drop one UTF-8 codepoint
            size_t n = chat_buf.size() - 1;
            while (n > 0 && (static_cast<unsigned char>(chat_buf[n]) & 0xC0) == 0x80) --n;
            chat_buf.erase(n);
        }
        return;
    }
    // 4. campfire cooking
    if (g.cooking.open) {
        if (key == "escape" || key == "f") {
            g.close_cooking();
            open_inventory(false);
            return;
        }
        if (key == "left mouse down" && cooking_click(g, false)) return;
        if (key == "right mouse down" && cooking_click(g, true)) return;
    }
    // 5. character window mouse events
    if (key == "left mouse down" && inv_open && inv_mouse_down(g, false)) return;
    if (key == "left mouse up") {
        if (inv_open) inv_mouse_up(g);
        return;
    }
    // 6. merchant dialogue / shop
    if (!dialog_npc.empty()) {
        const NpcState* n = nullptr;
        for (const auto& x : g.npcs)
            if (x.id == dialog_npc) n = &x;
        if (key == "escape" || !n) {
            dialog_npc.clear();
            g.talking_to.clear();
            g.open_shop.clear();
            if (key == "escape") return;
        } else if (key == "1") {
            std::string sid = n->shop_id == "faire_mercenaries" ? "mercenaries" : n->shop_id;
            dialog_npc.clear();
            open_shop(g, sid);
            return;
        } else if (key == "2") {
            if (!n->lines.empty()) g.dialogue(n->name, g.biome_short(), n->lines[static_cast<size_t>(std::rand()) % n->lines.size()], {255, 228, 152});
            return;
        } else if (key == "3") {
            g.recharge_staves();
            return;
        } else if (key == "left mouse down" && shop_click(g)) {
            return;
        }
    }
    if (!shop_id.empty()) {
        if (confirm_entry >= 0) {
            if (key == "y" || key == "enter") {
                g.buy(shop_id, confirm_entry);
                confirm_entry = -1;
                return;
            }
            if (key == "n" || key == "escape") {
                confirm_entry = -1;
                return;
            }
        }
        if (key == "escape") {
            close_shop(g);
            return;
        }
        if (key == "left mouse down" && shop_click(g)) return;
    }
    // 7. Escape chain
    if (key == "escape") {
        if (fast_travel) fast_travel = false;
        else if (catch_book) catch_book = false;
        else if (map_mode == 1) map_mode = 0;
        else if (merc_inv) merc_inv = false;
        else if (inv_open) open_inventory(false);
        else if (help) help = false;
        else if (chat_mode == "expanded") chat_mode = "compact";
        else exit_confirm = true;
        return;
    }
    // 8. fast travel picker
    if (key == "u") {
        if (!fast_travel && g.effects.is_stopped()) {
            g.toast("Frozen in time by Archmage's Stop!", 3.4f);
            return;
        }
        fast_travel = !fast_travel;
        if (fast_travel) {
            help = false;
            std::string cur = g.zone_kind() == ZoneKind::Overworld ? g.overworld.biome_at(g.player.x, g.player.z) : "";
            for (size_t i = 0; i < ft_keys.size(); ++i)
                if (ft_keys[i] == cur) ft_sel = static_cast<int>(i);
        }
        return;
    }
    if (fast_travel) {
        int n = std::max<int>(1, static_cast<int>(ft_keys.size()));
        if (key == "up arrow" || key == "w") ft_sel = ((ft_sel - 2) % n + n) % n;
        else if (key == "down arrow" || key == "s") ft_sel = (ft_sel + 2) % n;
        else if (key == "left arrow" || key == "a") ft_sel = ((ft_sel - 1) % n + n) % n;
        else if (key == "right arrow" || key == "d") ft_sel = (ft_sel + 1) % n;
        else if (key == "enter" || key == "space") {
            fast_travel = false;
            if (!ft_keys.empty()) g.fast_travel(ft_keys[static_cast<size_t>(ft_sel)]);
        } else if (key == "left mouse down") {
            fast_travel_click(g);
        }
        return;
    }
    // 9. catch book
    if (key == "c") {
        catch_book = !catch_book;
        if (catch_book) {
            help = false;
            cb_shiny = false;
        }
        return;
    }
    if (catch_book) {
        if (key == "up arrow" || key == "w") cb_idx = std::max(0, cb_idx - 1);
        else if (key == "down arrow" || key == "s") ++cb_idx;  // clamped when drawn
        else if (key == "1" || key == "2" || key == "3" || key == "4") {
            static const char* tabs[] = {"fishing", "mining", "herbalism", "cooking"};
            cb_tab = tabs[key[0] - '1'];
            cb_idx = cb_scroll = 0;
            cb_shiny = false;
        } else if (key == "tab") {
            cb_shiny = !cb_shiny;
        } else if (key == "p") {
            screenshot_request = true;
        } else if (key == "left mouse down") {
            catch_book_click(g);
        }
        return;
    }
    // 10. map cycle
    if (key == "m" || key == "tab") {
        if (g.zone_kind() == ZoneKind::Overworld) {
            map_mode = (map_mode + 1) % 3;
        } else if (g.zone_kind() == ZoneKind::Tomb) {
            map_mode = map_mode == 1 ? 0 : 1;
        } else {
            g.toast("No map needed inside " + g.zone_display() + ".", 2.0f);
        }
        return;
    }
    if (key == "h" || key == "?" || key == "/") {
        help = !help;
        if (help) fast_travel = false;
        return;
    }
    if (key == "f1") {
        hud_hidden = !hud_hidden;
        return;
    }
    if (key == "i") {
        if (g.cooking.open) return;  // the pack stays pinned while cooking
        open_inventory(!inv_open);
        if (!inv_open && !shop_id.empty()) close_shop(g);
        return;
    }
    if (key == "o") {
        if (g.ally_count() == 0) g.toast("You have no mercenary in your employ.", 2.0f);
        else merc_inv = !merc_inv;
        return;
    }
    // 11. right mouse: press records a tap candidate; release within 0.35 s / 0.018 units casts
    if (key == "right mouse down") {
        if (inv_open && inv_mouse_down(g, true)) return;
        if (hud_click(g, true)) return;
        rmb_pending = true;
        rmb_down_t = GetTime();
        rmb_x = ug::mouse_x();
        rmb_y = ug::mouse_y();
        return;
    }
    if (key == "right mouse up") {
        if (rmb_pending) {
            rmb_pending = false;
            double dt_rmb = GetTime() - rmb_down_t;
            float dist = std::hypot(ug::mouse_x() - rmb_x, ug::mouse_y() - rmb_y);
            if (dt_rmb < 0.35 && dist < 0.018f && !help && !inv_open && !merc_inv && is_ranged_or_staff_spell_item(g))
                pending.cast = true;
        }
        return;
    }
    if (help) return;
    if (key == "enter") {
        chat_input = true;
        chat_buf.clear();
        if (chat_mode == "off") chat_mode = "compact";
        return;
    }
    if (key == "f") {
        pending.interact = true;
        return;
    }
    if (key == "j" || key == "left mouse down") {
        if (key == "left mouse down") {
            if (chat_click(g) || hud_click(g, false)) return;
            if (pointer_over_ui(g)) return;
        }
        pending.attack = true;
        return;
    }
    if (key == "b") {
        g.try_pitch_camp();
        return;
    }
    if ((key == "y" || key == "z" || key == "space") && g.effects.is_stopped()) {
        g.toast("Frozen in time by Archmage's Stop!", 2.0f);
        return;
    }
    if (key == "y") {
        g.wave();
        return;
    }
    if (key == "z") {
        g.toggle_sheath();
        return;
    }
    if (key == "g") {
        chat_mode = chat_mode == "compact" ? "expanded" : chat_mode == "expanded" ? "off" : "compact";
        g.toast(std::string("Chat: ") + (chat_mode == "compact" ? "Compact" : chat_mode == "expanded" ? "Expanded" : "Hidden"), 1.8f);
        return;
    }
    if (key == "k") {
        chat_tab = chat_tab == "all" ? "dialogue" : chat_tab == "dialogue" ? "combat" : "all";
        chat_scroll = 0;
        return;
    }
    if (key == "space") {
        if (g.fishing.phase != FishingState::Idle || !g.gather.kind.empty()) pending.reel = true;
        else pending.jump = true;
        return;
    }
    if (key == "v") {
        g.reframe_camera();
        return;
    }
    if (key == "n") {
        g.set_time_preset();
        return;
    }
    if (key == "t") {
        g.cycle_time_speed();
        return;
    }
    bool over_chat = chat_mode != "off" && pointer_over_ui(g) && !inv_pointer_over();
    if ((key == "scroll up" || key == "scroll down") && over_chat) {
        int step = chat_mode == "expanded" ? 3 : 1;
        chat_scroll = std::max(0, chat_scroll + (key == "scroll up" ? step : -step));
        return;
    }
    if (key == "+" || key == "=" || key == "scroll up") {
        g.camera.adjust_zoom(1.12f);
        return;
    }
    if (key == "-" || key == "_" || key == "scroll down") {
        g.camera.adjust_zoom(1.f / 1.12f);
        return;
    }
    if (key == "p") {
        screenshot_request = true;
        return;
    }
    if (key == "x") {
        g.toggle_enemy_bars();
        return;
    }
    if (key == "f5") {
        std::filesystem::create_directories(std::filesystem::path(save_path).parent_path());
        g.toast(g.save(save_path) ? "Game saved." : "Save failed.", 2.0f);
        return;
    }
}

void Ui::handle_char(Game&, int cp) {
    if (!chat_input || cp < 32 || chat_buf.size() > 200) return;
    int n = 0;
    const char* u = CodepointToUTF8(cp, &n);
    chat_buf.append(u, static_cast<size_t>(n));
}

// ------------------------------------------------------------------ HUD pieces
static void draw_world_overlays(const Ui&, const Game& g, Renderer& r) {
    auto plate = [&](V3 pos, const std::string& name, Rgba col, float scale) -> Vector2 {
        Vector2 sp;
        if (!world_to_screen(r, pos, sp)) return {-1, -1};
        float ux = (sp.x - GetScreenWidth() * 0.5f) / GetScreenHeight(), uy = (GetScreenHeight() * 0.5f - sp.y) / GetScreenHeight();
        ug::text(clean_text(name), ux + 0.0015f, uy - 0.0015f, scale, rgba(0, 0, 0, 170), 0.f, 0.f);
        ug::text(clean_text(name), ux, uy, scale, col, 0.f, 0.f);
        return {ux, uy};
    };
    for (const auto& m : g.monsters) {
        if (!m.alive() || (m.def->ai == AiKind::Static && !m.is_locked)) continue;
        float d = std::hypot(m.x - g.player.x, m.z - g.player.z);
        if (d > 18.f) continue;
        Rgba nc = m.is_player_ally ? rgb(120, 230, 140) : m.temperament == "aggressive" ? rgb(255, 120, 100) : rgb(240, 230, 160);
        Vector2 u = plate({m.x, m.y + m.def->overhead_fx_height * 0.9f + 0.25f, m.z}, m.def->name + " Lv." + std::to_string(m.level), nc, 0.62f);
        if (u.x < -5 || !g.show_enemy_bars || (!m.engaged && m.hp == m.max_hp() && !m.is_player_ally)) continue;
        float f = clampf(static_cast<float>(m.hp) / std::max(1, m.max_hp()), 0.f, 1.f);
        ug::quad(u.x, u.y - 0.022f, 0.084f, 0.012f, rgba(20, 16, 18, 220));
        ug::quad(u.x - 0.04f + 0.04f * f, u.y - 0.022f, 0.08f * f, 0.008f, m.is_player_ally ? rgb(90, 210, 110) : rgb(206, 48, 44));
    }
    if (g.zone_kind() == ZoneKind::Overworld) {
        for (const auto& n : g.npcs) {
            if (std::hypot(n.x - g.player.x, n.z - g.player.z) > 16.f) continue;
            Vector2 u = plate({n.x, n.y + 2.45f, n.z}, n.name, rgb(255, 230, 140), 0.66f);
            if (u.x < -5) continue;
            T("<" + n.title + ">", u.x, u.y - 0.022f, 0.54f, rgb(186, 196, 214), 0.f, 0.f);
            if (!n.chat.empty() && g.time_s < n.chat_until) {
                auto ls = ug::wrap_words(clean_text(n.chat), 34);
                float lh = ug::line_height(0.6f), bh = ls.size() * lh + 0.016f;
                ug::quad(u.x, u.y + 0.03f + bh * 0.5f, 0.32f, bh, rgba(250, 246, 232, 235));
                for (size_t i = 0; i < ls.size(); ++i) ug::text(ls[i], u.x, u.y + 0.03f + bh - 0.008f - i * lh, 0.6f, rgb(40, 32, 24), 0.f, 0.5f);
            }
        }
        for (const auto& w : g.wanderers) {
            if (std::hypot(w.x - g.player.x, w.z - g.player.z) > 14.f) continue;
            Vector2 u = plate({w.x, w.y + 2.3f, w.z}, w.name, rgb(150, 210, 255), 0.6f);
            if (u.x < -5 || w.chat.empty() || g.time_s >= w.chat_until) continue;
            std::string c = clean_text(w.chat);
            float tw = ug::text_width(c, 0.6f) + 0.02f;
            ug::quad(u.x, u.y + 0.034f, tw, 0.028f, rgba(250, 246, 232, 225));
            ug::text(c, u.x, u.y + 0.034f, 0.6f, rgb(40, 32, 24), 0.f, 0.f);
        }
    }
    for (const auto& f : g.floats) {
        Vector2 sp;
        if (!world_to_screen(r, f.pos, sp)) continue;
        float ux = (sp.x - GetScreenWidth() * 0.5f) / GetScreenHeight(), uy = (GetScreenHeight() * 0.5f - sp.y) / GetScreenHeight();
        int a = static_cast<int>(255 * clampf(1.f - f.age / f.life, 0, 1));
        ug::text(f.text, ux + 0.002f, uy - 0.002f, 1.0f, rgba(0, 0, 0, a), 0.f, 0.f);
        ug::text(f.text, ux, uy, 1.0f, rc(f.color, a), 0.f, 0.f);
    }
}

static void draw_toast(const Game& g) {
    if (g.toast_text.empty() || g.time_s >= g.toast_until) return;
    auto lines = ug::wrap_words(clean_text(g.toast_text), 52);
    std::string txt;
    for (size_t i = 0; i < lines.size(); ++i) txt += (i ? "\n" : "") + lines[i];
    float tw = ug::text_width(txt, 0.92f), th = ug::line_height(0.92f) * lines.size();
    float bw = std::max(0.32f, std::min(1.22f, tw + 0.056f)), bh = std::max(0.048f, th + 0.024f);
    float by = 0.39f - std::max(0.f, bh - 0.058f) * 0.5f;
    ug::quad(0.f, by, bw, bh, rgba(34, 26, 46, 236));
    ug::text(txt, 0.f, by, 0.92f, rgb(255, 224, 118), 0.f, 0.f);
}

static void draw_hint(const Game& g) {
    if (g.interact_hint.empty()) return;
    ug::quad(0.64f, -0.40f, 0.48f, 0.048f, rgba(18, 36, 54, 232));
    T(g.interact_hint, 0.64f, -0.40f, 0.72f, rgb(148, 232, 255), 0.f, 0.f);
}

static bool g_hp_locked = true, g_chat_locked = true;

static void draw_hp_bar(const Game& g) {
    const float y = -0.452f, bx = -0.016f, bw = 0.328f, bh = 0.028f;
    ug::quad(0.f, y, 0.382f, 0.044f, rgba(24, 22, 26, 242));
    ug::quad(bx, y, bw, bh, rgba(58, 18, 20, 240));
    float f = clampf(static_cast<float>(g.hp) / std::max(1, g.max_hp()), 0.f, 1.f);
    if (f > 0.001f) {
        ug::quad(bx - bw * 0.5f + bw * f * 0.5f, y, bw * f, bh, rgb(198, 38, 42));
        ug::quad(bx - bw * 0.5f + bw * f * 0.5f, y + 0.008f, bw * f, 0.008f, rgba(238, 86, 84, 150));
    }
    T(std::to_string(g.hp) + " / " + std::to_string(g.max_hp()) + " HP", bx, y, 0.64f, rgb(252, 246, 242), 0.f, 0.f);
    ug::padlock(0.172f, y, g_hp_locked, 0.026f);
}

struct BuffSlot {
    float x, y;
    const ActiveEffect* e;
};
static std::vector<BuffSlot> buff_slots(const Game& g) {
    std::vector<BuffSlot> out;
    std::vector<const ActiveEffect*> es;
    for (const auto& kv : g.effects.active()) es.push_back(&kv.second);
    if (es.size() > 6) es.resize(6);
    float ax = 0.f, ay = -0.452f + 0.076f;
    for (size_t i = 0; i < es.size(); ++i) out.push_back({ax + (static_cast<float>(i) - (es.size() - 1) * 0.5f) * 0.072f, ay, es[i]});
    return out;
}

static void draw_buff_icon(const ActiveEffect& e, float x, float y, bool hov) {
    const std::string& st = e.icon_style;
    Rgba border = rgb(46, 66, 118), bg = rgb(248, 250, 255), cross = rgb(42, 108, 224);
    bool has_cross = true;
    if (st == "bandit_mask") {
        bg = rgb(52, 44, 78);
        border = hov ? rgb(246, 206, 92) : rgb(112, 56, 176);
        has_cross = false;
    } else if (st == "analog_clock") {
        bg = rgb(250, 252, 255);
        border = hov ? rgb(246, 206, 92) : rgb(18, 20, 26);
        has_cross = false;
    } else if (e.is_debuff) {
        bg = rgb(255, 236, 236);
        cross = rgb(204, 42, 42);
        border = rgb(198, 46, 46);
    } else if (st == "blue_cross") {
        border = hov ? rgb(246, 206, 92) : rgb(46, 86, 168);
    } else if (st == "green_cross") {
        bg = rgb(244, 255, 246);
        cross = rgb(48, 178, 86);
        border = hov ? rgb(246, 206, 92) : rgb(36, 124, 62);
    } else {
        bg = rgb(255, 242, 238);
        cross = rgb(218, 62, 46);
        border = hov ? rgb(246, 206, 92) : rgb(142, 38, 32);
    }
    ug::quad(x, y, 0.056f, 0.056f, border);
    ug::quad(x, y, 0.048f, 0.048f, bg);
    if (has_cross) {
        ug::quad(x, y, 0.012f, 0.034f, cross);
        ug::quad(x, y, 0.034f, 0.012f, cross);
    } else if (st == "analog_clock") {
        ug::circle(x, y, 0.040f, 0.040f, rgb(18, 20, 26));
        ug::circle(x, y, 0.034f, 0.034f, rgb(250, 252, 255));
        ug::quad(x, y + 0.007f, 0.004f, 0.014f, rgb(18, 20, 26));
        ug::quad(x + 0.005f, y, 0.010f, 0.004f, rgb(18, 20, 26));
    } else {  // bandit mask
        ug::quad(x, y + 0.001f, 0.026f, 0.015f, rgb(236, 200, 160));
        ug::quad(x, y + 0.001f, 0.030f, 0.008f, rgb(132, 58, 206));
        ug::quad(x - 0.007f, y + 0.001f, 0.0065f, 0.0035f, rgb(250, 246, 255));
        ug::quad(x + 0.007f, y + 0.001f, 0.0065f, 0.0035f, rgb(250, 246, 255));
        ug::quad(x, y - 0.009f, 0.010f, 0.0025f, rgb(120, 50, 50));
    }
    int secs = std::max(0, static_cast<int>(std::lround(e.remaining_s)));
    char b[16];
    if (secs >= 60) std::snprintf(b, sizeof b, "%d:%02d", secs / 60, secs % 60);
    else std::snprintf(b, sizeof b, "%ds", secs);
    ug::quad(x, y - 0.040f, 0.058f, 0.020f, rgba(14, 18, 30, 210));
    ug::text(b, x, y - 0.040f, 0.52f, rgb(232, 244, 255), 0.f, 0.f);
}

static void draw_buff_bar(const Game& g) {
    auto slots = buff_slots(g);
    const ActiveEffect* tip = nullptr;
    float tx = 0, ty = 0;
    for (const auto& s : slots) {
        bool hov = ug::mouse_in(s.x, s.y, 0.056f, 0.056f);
        draw_buff_icon(*s.e, s.x, s.y, hov);
        if (hov) {
            tip = s.e;
            tx = s.x;
            ty = s.y;
        }
    }
    if (tip) {
        std::string t = clean_text(tip->name) + (tip->dispellable && !tip->is_debuff ? " (Right-click to remove)" : " (Cannot remove)");
        float w = std::max(0.30f, ug::text_width(t, 0.56f) + 0.03f);
        ug::quad(tx, ty + 0.056f, w, 0.026f, rgba(12, 16, 28, 232));
        ug::text(t, tx, ty + 0.056f, 0.56f, rgb(236, 244, 255), 0.f, 0.f);
    }
}

bool Ui::hud_click(Game& g, bool right) {
    if (hud_hidden) return false;
    if (!right && ug::mouse_in(0.172f, -0.452f, 0.03f, 0.03f)) {
        g_hp_locked = !g_hp_locked;
        return true;
    }
    for (const auto& s : buff_slots(g))
        if (ug::mouse_in(s.x, s.y, 0.056f, 0.056f)) {
            if (right && s.e->dispellable && !s.e->is_debuff) {
                std::string id = s.e->spell_id, nm = s.e->name;
                if (g.effects.cancel_buff(id)) {
                    g.recompute_stats();
                    g.toast(clean_text(nm) + " removed.", 1.8f);
                }
            }
            return true;
        }
    return false;
}

// ------------------------------------------------------------------ chat panel (mmo_vis)
struct ChatGeo {
    float cx, cy, w, h, hw, hh;
    bool ex;
};
static ChatGeo chat_geo(const Ui& ui, const Game& g) {
    ChatGeo c;
    c.ex = ui.chat_mode == "expanded";
    c.cx = c.ex ? 0.f : (g.zone_kind() == ZoneKind::Tomb ? -0.02f : -0.465f);
    c.cy = c.ex ? 0.01f : -0.315f;
    c.w = c.ex ? 1.24f : 0.82f;
    c.h = c.ex ? 0.66f : 0.24f;
    c.hw = c.w * 0.5f;
    c.hh = c.h * 0.5f;
    return c;
}

static std::vector<std::pair<std::string, Rgb>> chat_lines(const Ui& ui, const Game& g, size_t width) {
    std::vector<std::pair<std::string, Rgb>> out;
    for (const auto& m : g.log) {
        if (ui.chat_tab == "combat" && m.channel != "combat") continue;
        if (ui.chat_tab == "dialogue" && !(m.channel == "dialogue" || (m.channel == "general" && !m.is_system))) continue;
        std::string line = m.channel == "combat" ? "[Combat] " + m.text
                           : m.is_system         ? "* " + m.text
                                                 : "[" + m.biome + "] " + m.sender + ": " + m.text;
        for (auto& l : ug::wrap_words(clean_text(line), width, "  ")) out.push_back({l, m.color});
    }
    return out;
}

static void draw_chat(Ui& ui, const Game& g) {
    if (ui.chat_mode == "off" && !ui.chat_input) return;
    ChatGeo c = chat_geo(ui, g);
    ug::quad(c.cx, c.cy, c.w, c.h, c.ex ? rgba(10, 14, 24, 236) : rgba(12, 16, 26, 212));
    float header_y = c.cy + c.hh - 0.020f;
    struct Tab {
        const char* key;
        const char* label;
        float x, w;
    } tabs[] = {{"all", "All", -c.hw + 0.044f, 0.068f}, {"dialogue", "Dialogue", -c.hw + 0.142f, 0.114f}, {"combat", "Combat", -c.hw + 0.258f, 0.104f}};
    for (const auto& t : tabs) {
        bool act = ui.chat_tab == t.key;
        ug::quad(c.cx + t.x, header_y, t.w, 0.028f, act ? rgba(46, 72, 108, 240) : rgba(26, 32, 46, 220));
        ug::text(t.label, c.cx + t.x, header_y, 0.60f, act ? rgb(255, 224, 118) : rgb(168, 182, 204), 0.f, 0.f);
    }
    ug::text(c.ex ? "([Enter] Chat | [K] Tab | [G] Hide)" : "([Enter] Chat | [K] Tab | [G] Expand)", c.cx - c.hw + 0.322f, header_y + 0.008f,
             0.54f, rgb(144, 174, 208), -0.5f, 0.5f);
    ug::padlock(c.cx + c.hw - 0.056f, header_y, g_chat_locked, 0.026f);
    ug::close_x(c.cx + c.hw - 0.024f, header_y, 0.026f);

    size_t width = c.ex ? 108 : 72, max_lines = c.ex ? 20 : 7;
    auto lines = chat_lines(ui, g, width);
    int total = static_cast<int>(lines.size());
    int max_scroll = std::max(0, total - static_cast<int>(max_lines));
    ui.chat_scroll = std::min(ui.chat_scroll, max_scroll);
    int end = total - ui.chat_scroll, start = std::max(0, end - static_cast<int>(max_lines));
    float left = c.cx - c.hw + (c.ex ? 0.022f : 0.018f), top = c.cy + c.hh - (c.ex ? 0.050f : 0.046f);
    float step = c.ex ? 0.0290f : 0.0268f, sc = c.ex ? 0.64f : 0.62f;
    for (int i = start; i < end; ++i)
        ug::text(lines[static_cast<size_t>(i)].first, left, top - (i - start) * step, sc, rc(lines[static_cast<size_t>(i)].second), -0.5f, 0.5f);
    // scrollbar (right edge)
    float sb_x = c.cx + c.hw - 0.014f, sb_top = c.cy + c.hh - 0.050f, sb_bot = c.cy - c.hh + 0.024f, sb_h = sb_top - sb_bot;
    ug::text("^", sb_x, sb_top + 0.008f, 0.5f, rgb(110, 124, 150), 0.f, 0.f);
    ug::text("v", sb_x, sb_bot - 0.010f, 0.5f, rgb(110, 124, 150), 0.f, 0.f);
    ug::quad(sb_x, (sb_top + sb_bot) * 0.5f, 0.008f, sb_h, rgba(30, 36, 52, 200));
    float frac = total > 0 ? std::min(1.f, static_cast<float>(max_lines) / total) : 1.f;
    float th = sb_h * frac, pos = max_scroll > 0 ? static_cast<float>(ui.chat_scroll) / max_scroll : 0.f;
    ug::quad(sb_x, sb_bot + th * 0.5f + (sb_h - th) * pos, 0.008f, th, rgba(74, 96, 140, 230));
    if (ui.chat_input) {
        float iy = c.cy - c.hh - 0.024f;
        ug::quad(c.cx, iy, c.w + 0.008f, 0.044f, rgba(12, 16, 26, 236));
        bool blink = std::fmod(GetTime(), 1.0) < 0.5;
        ug::text("Say: " + ui.chat_buf + (blink ? "_" : ""), c.cx - c.hw + 0.018f, iy, 0.64f, rgb(236, 242, 252), -0.5f, 0.f);
    }
}

bool Ui::chat_click(Game& g) {
    if (chat_mode == "off" || hud_hidden) return false;
    ChatGeo c = chat_geo(*this, g);
    float header_y = c.cy + c.hh - 0.020f;
    if (ug::mouse_in(c.cx + c.hw - 0.024f, header_y, 0.03f, 0.03f)) {
        chat_mode = "off";
        g.toast("Chat: Hidden", 1.8f);
        return true;
    }
    if (ug::mouse_in(c.cx + c.hw - 0.056f, header_y, 0.03f, 0.03f)) {
        g_chat_locked = !g_chat_locked;
        return true;
    }
    const std::pair<const char*, std::pair<float, float>> tabs[] = {
        {"all", {-c.hw + 0.044f, 0.068f}}, {"dialogue", {-c.hw + 0.142f, 0.114f}}, {"combat", {-c.hw + 0.258f, 0.104f}}};
    for (const auto& t : tabs)
        if (ug::mouse_in(c.cx + t.second.first, header_y, t.second.second, 0.028f)) {
            chat_tab = t.first;
            chat_scroll = 0;
            return true;
        }
    return ug::mouse_in(c.cx, c.cy, c.w, c.h);
}

// ------------------------------------------------------------------ overlays
static const char* HELP_TEXT =
    "MESA-ADVENTURE \xE2\x80\x94 Controls (Crisp HD Edition)\n"
    "\n"
    "  W / A / S / D          Walk / roam relative to camera\n"
    "  Shift                  Sprint\n"
    "  Space                  Jump (or Reel In / Strike Ore during a window!)\n"
    "  LMB / J                Attack with equipped weapon (Short Sword: 1-5 dmg; auto-unsheaths)\n"
    "  Z                      Sheath / Unsheath weapon (inn patrons react if drawn indoors!)\n"
    "  F                      Interact (Fish, Mine Ore, Gather Herbs, Enter/Exit Dungeons)\n"
    "  B                      Pitch an Explorer Camp (or press near your own camp to pack it up)\n"
    "  M / Tab                Cycle Map (Overworld: Full -> Top-Left Minimap -> Off; Tomb: Full Map)\n"
    "  C                      Open Catch Book (3D Fishing, Mining & Herbalism journal)\n"
    "  I                      Open / close Inventory (25-slot grid; click or drag items)\n"
    "  Y / G                  Wave to nearby explorers / Cycle Chat (Compact -> Expanded -> Off)\n"
    "  Left / Right / RMB     Orbit camera (or spin 3D preview in Catch Book)\n"
    "  Up / Down              Tilt camera pitch (or browse Catch Book)\n"
    "  + / - / Scroll Wheel   Zoom camera in / out\n"
    "  V                      Re-frame camera (indoors: clear view of the whole room)\n"
    "  U                      Open Fast-Travel destination picker (click or Up/Down + Enter)\n"
    "  N / T                  Cycle sky preset / Toggle day-night clock speed\n"
    "  P                      Save PNG screenshot\n"
    "  X                      Toggle enemy health bars (saved automatically)\n"
    "  F5                     Check for game updates (git pull) & restart if updated\n"
    "  F8                     Quick-restart game process (local dev reload)\n"
    "  H / ?                  Toggle Controls overlay\n"
    "  F1                     Toggle HUD visibility\n"
    "  Esc                    Close overlay or quit cleanly";

static void draw_help() {
    ug::quad(0.f, 0.f, 1.18f, 0.74f, rgba(14, 18, 30, 244));
    ug::text(HELP_TEXT, -0.54f, 0.32f, 0.82f, rgb(230, 236, 246), -0.5f, 0.5f);
}

static void ft_button_geo(int i, float& bx, float& by) {
    bx = (i % 2 == 0) ? -0.215f : 0.215f;
    by = 0.220f - (i / 2) * 0.082f;
}

static void draw_fast_travel(const Ui& ui, const Game& g) {
    ug::quad(0.f, 0.f, 2.2f, 1.2f, rgba(6, 8, 14, 148));
    ug::quad(0.f, 0.f, 0.94f, 0.72f, rgba(14, 18, 30, 250));
    ug::text(std::string("FAST TRAVEL ") + EMDASH + " SELECT DESTINATION", 0.f, 0.305f, 0.92f, rgb(252, 220, 126), 0.f, 0.f);
    for (size_t i = 0; i < ui.ft_keys.size(); ++i) {
        float bx, by;
        ft_button_geo(static_cast<int>(i), bx, by);
        bool sel = static_cast<int>(i) == ui.ft_sel;
        std::string label = ui.ft_keys[i];
        for (const auto& s : g.overworld.fast_travel)
            if (s.biome == ui.ft_keys[i]) label = s.label;
        if (ui.ft_keys[i] == "crownwatch") label = "Crownwatch Village";
        ug::quad(bx, by, 0.39f, 0.064f, sel ? rgba(58, 92, 134, 246) : rgba(26, 34, 52, 236));
        T(label, bx, by, 0.78f, sel ? rgb(255, 232, 132) : rgb(220, 228, 240), 0.f, 0.f);
    }
}

bool Ui::fast_travel_click(Game& g) {
    for (size_t i = 0; i < ft_keys.size(); ++i) {
        float bx, by;
        ft_button_geo(static_cast<int>(i), bx, by);
        if (ug::mouse_in(bx, by, 0.39f, 0.064f)) {
            fast_travel = false;
            g.fast_travel(ft_keys[i]);
            return true;
        }
    }
    return true;
}

static void draw_exit_confirm() {
    ug::quad(0.f, 0.f, 2.4f, 1.4f, rgba(6, 8, 14, 170));
    ug::quad(0.f, 0.02f, 0.54f, 0.27f, rgba(216, 174, 86, 248));
    ug::quad(0.f, 0.02f, 0.52f, 0.25f, rgba(16, 20, 30, 250));
    ug::text("EXIT GAME?", 0.f, 0.095f, 0.95f, rgb(252, 218, 124), 0.f, 0.f);
    ug::text("Your progress will be saved before exiting.", 0.f, 0.040f, 0.64f, rgb(210, 220, 236), 0.f, 0.f);
    ug::quad(-0.115f, -0.042f, 0.20f, 0.062f, rgba(146, 44, 42, 245));
    ug::quad(0.115f, -0.042f, 0.20f, 0.062f, rgba(42, 62, 92, 245));
    ug::text("[Y] Yes, Exit", -0.115f, -0.042f, 0.72f, rgb(255, 236, 230), 0.f, 0.f);
    ug::text("[N] Cancel", 0.115f, -0.042f, 0.72f, rgb(222, 232, 248), 0.f, 0.f);
}

static void draw_ko(const Game& g) {
    float dur = g.player.ko_style == "fallback" ? 1.5f : 2.4f;
    if (g.ko_timer < dur + 0.6f) return;
    ug::quad(0.f, 0.16f, 0.82f, 0.25f, rgba(146, 32, 38, 235));
    ug::quad(0.f, 0.16f, 0.80f, 0.23f, rgba(16, 14, 22, 246));
    ug::text("KNOCKED OUT", 0.f, 0.228f, 1.18f, rgb(255, 102, 94), 0.f, 0.f);
    T(g.ko_summary.empty() ? std::string("You were knocked out!") : g.ko_summary, 0.f, 0.158f, 0.78f, rgb(242, 236, 230), 0.f, 0.f);
    ug::text(std::string("Review the Combat Log below ") + MID + " Press [Space] or [Enter] to Respawn", 0.f, 0.095f, 0.68f,
             rgb(255, 222, 134), 0.f, 0.f);
}

// ------------------------------------------------------------------ frame
bool Ui::draw(Game& g, Renderer& r) {
    ug::begin_frame();
    // the merchant: a fresh F on a shop-keeper opens its dialogue menu (merchant_shop_ui: talk -> [1] wares)
    if (!g.open_shop.empty() && dialog_npc.empty() && shop_id.empty()) {
        if (g.open_shop == "mercenaries") {
            open_shop(g, "mercenaries");
        } else {
            dialog_npc = g.talking_to;
            if (dialog_npc.empty()) open_shop(g, g.open_shop);
        }
    }
    if (g.cooking.open && !inv_open) {
        open_inventory(true);
        tabs_locked = true;
    }
    if (map_mode == 2 && g.zone_kind() != ZoneKind::Overworld) map_mode = 0;
    if (map_mode == 1 && g.zone_kind() == ZoneKind::Interior) map_mode = 0;

    if (map_mode == 1) {
        draw_full_map(*this, g);
    } else if (catch_book) {
        draw_catch_book(*this, g, r);
    } else {
        if (!hud_hidden) {
            draw_world_overlays(*this, g, r);
            draw_chat(*this, g);
            draw_buff_bar(g);
            draw_hp_bar(g);
            if (map_mode == 2) draw_minimap(*this, g);
            draw_hint(g);
        }
        if (!dialog_npc.empty()) draw_merchant_dialog(*this, g);
        if (!shop_id.empty()) draw_shop(*this, g);
        if (g.cooking.open) draw_cooking(*this, g);
        if (merc_inv) draw_merc_inventory(*this, g);
        if (inv_open) draw_character_window(*this, g);
    }
    if (map_mode == 1 && !hud_hidden) draw_hp_bar(g);
    if (!hud_hidden || g.ko) draw_toast(g);
    if (help) draw_help();
    if (fast_travel) draw_fast_travel(*this, g);
    if (g.ko) draw_ko(g);
    if (exit_confirm) draw_exit_confirm();
    if (inv_open) draw_drag_ghost_and_tooltips(*this, g);
    return pointer_over_ui(g);
}

}  // namespace mesa
