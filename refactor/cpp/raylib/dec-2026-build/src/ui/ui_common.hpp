// Shared helpers for ui.cpp / ui_panels.cpp (internal).
#pragma once
#include <string>
#include <vector>

#include "ugui.hpp"
#include "ui.hpp"

namespace mesa::uic {

using ug::Rgba;
using ug::rgb;
using ug::rgba;

inline Rgba rc(Rgb c, int a = 255) { return rgba(c.r, c.g, c.b, a); }

// UTF-8 literals used by the original UI strings
inline const char* MID = "\xC2\xB7";      // ·
inline const char* EMDASH = "\xE2\x80\x94";  // —

// Ursina Text wrapper: cleans mojibake first.
inline float T(const std::string& s, float x, float y, float scale, Rgba c, float ox = -0.5f, float oy = 0.5f) {
    return ug::text(clean_text(s), x, y, scale, c, ox, oy);
}

Rgba rarity_rgb(const std::string& rarity, int a = 255);
std::string item_category_label(const InventoryItem& it);
std::vector<std::string> tooltip_lines(const Game& g, const InventoryItem& it, const std::string& price_label, bool compare_hint,
                                       long long price_override = -1);
void draw_item_tooltip(const Game& g, const InventoryItem& it, float mx, float my, const std::string& price_label = "Value",
                       long long price_override = -1, bool compare = true);
void coin_row(long long copper, float y, const float xs[4], float scale = 0.62f);

// Character window geometry (InventoryUI)
inline float inv_root_x(bool shop_open) { return shop_open ? 0.34f : 0.44f; }
constexpr float INV_ROOT_Y = 0.02f, INV_W = 0.56f, INV_H = 0.76f;
constexpr float SLOT = 0.088f, STEP = 0.100f, GRID_TOP = 0.254f, GRID_LEFT = -0.2f;

}  // namespace mesa::uic
