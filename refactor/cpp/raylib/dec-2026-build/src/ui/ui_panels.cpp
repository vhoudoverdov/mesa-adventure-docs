// Windows transcribed from ui/inventory_ui.py, ui/character_screens.py, ui/merchant_shop_ui.py, ui/cooking_ui.py,
// ui/catch_book.py, ui/map_ui.py and ui/mercenary_ui.py (geometry in camera.ui units).
#include "ui_panels.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "ui_common.hpp"
#include "../render/coords.hpp"
#include "../render/renderer.hpp"

namespace mesa {

using namespace uic;

// =========================================================================== shared helpers
namespace uic {

Rgba rarity_rgb(const std::string& r, int a) {
    std::string k = lower(r);
    if (k == "magic") return rgba(96, 178, 255, a);
    if (k == "renowned") return rgba(186, 112, 255, a);
    if (k == "sacred") return rgba(255, 204, 72, a);
    return rgba(226, 232, 240, a);
}

static std::string titled(std::string s) {
    for (auto& c : s)
        if (c == '_') c = ' ';
    return title_case(s);
}

std::string item_category_label(const InventoryItem& it) {
    std::string out = titled(lower(it.rarity)) + " " + MID + " " + titled(lower(it.category));
    if (!it.subtype.empty()) out += " > " + titled(lower(it.subtype));
    if (it.equipped) out += std::string(" ") + MID + " Equipped";
    return out;
}

std::vector<std::string> tooltip_lines(const Game& g, const InventoryItem& it, const std::string& price_label, bool compare_hint,
                                       long long price_override) {
    std::vector<std::string> lines;
    for (const auto& [k, v] : it.stats) lines.push_back(k + ": " + v);
    for (const auto& a : it.affixes)
        if (!a.label.empty()) lines.push_back(a.label);
    static const char* names[4] = {"Strength", "Dexterity", "Magic", "Vitality"};
    bool check = !it.equipped;
    if (it.req.level > 1)
        lines.push_back("Requires Level " + std::to_string(it.req.level) + (check && g.progression.level < it.req.level ? " (!)" : ""));
    for (int k = 0; k < 4; ++k)
        if (it.req.stat[k] > 0)
            lines.push_back("Requires " + std::to_string(it.req.stat[k]) + " " + names[k] +
                            (check && g.stats.value(k) < it.req.stat[k] ? " (!)" : ""));
    if (it.quantity > 1) lines.push_back("Quantity: " + std::to_string(it.quantity));
    long long unit = price_override >= 0 ? price_override : it.value_copper;
    if (unit > 0) {
        if (it.quantity > 1 && price_label == "Price")
            lines.push_back(price_label + ": " + format_copper(unit) + " (bundle of " + std::to_string(it.quantity) + ")");
        else if (it.quantity > 1)
            lines.push_back(price_label + ": " + format_copper(unit) + " each (" + format_copper(unit * it.quantity) + " total)");
        else
            lines.push_back(price_label + ": " + format_copper(unit));
    }
    if (!it.description.empty()) {
        if (!lines.empty()) lines.push_back("");
        std::string cur;
        for (const auto& w : ug::wrap_words(clean_text(it.description), 100000)) {
            std::istringstream is(w);
            std::string word;
            while (is >> word) {
                if (!cur.empty() && cur.size() + 1 + word.size() > 34) {
                    lines.push_back(cur);
                    cur = word;
                } else {
                    cur = cur.empty() ? word : cur + " " + word;
                }
            }
        }
        if (!cur.empty()) lines.push_back(cur);
    }
    if (compare_hint) {
        if (!lines.empty()) lines.push_back("");
        lines.push_back("[Hold Ctrl to compare]");
    }
    return lines;
}

static void tooltip_card(const std::vector<std::string>& lines, const std::string& title, Rgba tcol, const std::string& cat, float cx,
                         float cy, float w, float h, float body_off, const char* tag = nullptr) {
    ug::quad(cx, cy, w + 0.010f, h + 0.010f, rgba(tcol.r, tcol.g, tcol.b, 235));
    ug::quad(cx, cy, w, h, rgba(14, 17, 26, 248));
    float lx = cx - w * 0.5f + 0.018f, top = cy + h * 0.5f;
    if (tag) ug::text(tag, lx, top - 0.014f, 0.48f, rgb(138, 186, 224));
    float off = tag ? 0.018f : 0.f;
    T(title, lx, top - 0.018f - off, 0.68f, tcol);
    T(cat, lx, top - 0.044f - off, 0.52f, rgb(138, 186, 224));
    float lh = ug::line_height(0.54f);
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& l = lines[i];
        bool red = l.size() >= 3 && l.compare(l.size() - 3, 3, "(!)") == 0;
        ug::text(l, lx, top - body_off - i * lh, 0.54f, red ? rgb(255, 84, 76) : rgb(214, 232, 212));
    }
}

void draw_item_tooltip(const Game& g, const InventoryItem& it, float mx, float my, const std::string& price_label, long long price_override,
                       bool compare) {
    ItemPtr eq = compare && !it.equipped ? g.inventory.get_equipped_for_item(&it) : nullptr;
    auto lines = tooltip_lines(g, it, price_label, eq != nullptr, price_override);
    const float w = 0.36f;
    float h = std::max(0.15f, 0.088f + std::max<size_t>(2, lines.size()) * 0.024f);
    float half_w = ug::aspect() * 0.5f;
    float tx = mx - w * 0.5f - 0.026f;
    if (tx - w * 0.5f < -half_w + 0.015f) tx = mx + w * 0.5f + 0.026f;
    float ty = std::max(-0.5f + 0.06f + h * 0.5f, std::min(0.5f - 0.065f - h * 0.5f, my - 0.015f));
    tooltip_card(lines, it.name, rarity_rgb(it.rarity), item_category_label(it), tx, ty, w, h, 0.072f);
    if (eq && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        auto el = tooltip_lines(g, *eq, "Value", false);
        float ch = std::max(0.17f, 0.106f + std::max<size_t>(2, el.size()) * 0.024f);
        float cx = tx - w * 0.5f - w * 0.5f - 0.018f;
        if (cx - w * 0.5f < -half_w + 0.015f) cx = tx + w + 0.018f;
        float cy = std::max(-0.5f + 0.06f + ch * 0.5f, std::min(0.5f - 0.065f - ch * 0.5f, ty + (h - ch) * 0.5f));
        tooltip_card(el, eq->name, rarity_rgb(eq->rarity), item_category_label(*eq), cx, cy, w, ch, 0.090f, "CURRENTLY EQUIPPED");
    }
}

void coin_row(long long copper, float y, const float xs[4], float scale) {
    long long p = copper / 1000000, gl = (copper / 10000) % 100, s = (copper / 100) % 100, c = copper % 100;
    long long v[4] = {p, gl, s, c};
    const char* suf[4] = {"p", "g", "s", "c"};
    Rgba cols[4] = {rgb(186, 240, 255), rgb(252, 206, 56), rgb(212, 224, 238), rgb(226, 132, 68)};
    for (int k = 0; k < 4; ++k) {
        ug::quad(xs[k] - 0.022f, y, 0.017f, 0.017f, cols[k]);
        ug::quad(xs[k] - 0.024f, y + 0.002f, 0.006f, 0.006f, rgb(255, 255, 255));
        ug::text(std::to_string(v[k]) + suf[k], xs[k] - 0.006f, y, scale, cols[k], -0.5f, 0.f);
    }
}

}  // namespace uic

// =========================================================================== Character window
namespace {

struct EqSlot {
    const char* key;   // equip_slot_key
    const char* label;
    float x, y;
};
const EqSlot kEq[7] = {{"armor:head", "HEAD", 0.f, 0.205f},   {"weapon", "MAIN", -0.125f, 0.085f}, {"armor:chest", "BODY", 0.f, 0.085f},
                       {"offhand", "OFF", 0.125f, 0.085f},    {"armor:legs", "LEGS", 0.f, -0.035f}, {"trinket:necklace", "NECK", -0.190f, 0.205f},
                       {"trinket:charm", "CHARM", 0.190f, 0.205f}};

float root_x(const Ui& ui) { return inv_root_x(!ui.shop_id.empty()); }

void slot_center(int idx, float& x, float& y, float rx) {
    x = rx + GRID_LEFT + (idx % 5) * STEP;
    y = INV_ROOT_Y + GRID_TOP - (idx / 5) * STEP;
}

int grid_slot_at(const Ui& ui) {
    float rx = root_x(ui);
    for (int i = 0; i < 25; ++i) {
        float x, y;
        slot_center(i, x, y, rx);
        if (ug::mouse_in(x, y, SLOT + 0.008f, SLOT + 0.008f)) return i;
    }
    return -1;
}

int eq_bag_index(const Game& g, const char* key) {
    const auto& bag = g.inventory.active_bag();
    for (int i = 0; i < static_cast<int>(bag.slots.size()); ++i) {
        const auto& it = bag.slots[static_cast<size_t>(i)];
        if (it && it->equipped) {
            auto k = equip_slot_key(*it);
            if (k && *k == key) return i;
        }
    }
    return -1;
}

int eq_slot_at(const Ui& ui) {
    if (ui.inv_tab != "equipment") return -1;
    float rx = root_x(ui);
    for (int i = 0; i < 7; ++i)
        if (ug::mouse_in(rx + kEq[i].x, INV_ROOT_Y + kEq[i].y, 0.092f, 0.092f)) return i;
    return -1;
}

const char* kTabs[4] = {"inventory", "equipment", "stats", "quests"};
const char* kTabLabels[4] = {"Inventory", "Equipment", "Character", "Quest Log"};

void tab_geo(int i, const Ui& ui, float& x, float& y) {
    x = root_x(ui) - 0.12f + i * 0.080f;
    y = INV_ROOT_Y - 0.38f - 0.050f + (ui.inv_tab == kTabs[i] ? 0.014f : 0.f);
}

bool g_inv_locked = true;

}  // namespace

void Ui::open_inventory(bool open) {
    inv_open = open;
    if (!open) {
        selected = -1;
        dragging = false;
        drag_src = -1;
        tabs_locked = false;
    }
}

bool Ui::inv_pointer_over() const {
    if (!inv_open) return false;
    float rx = root_x(*this);
    if (ug::mouse_in(rx, INV_ROOT_Y, INV_W + 0.024f, INV_H + 0.024f)) return true;
    if (!tabs_locked && shop_id.empty())
        for (int i = 0; i < 4; ++i) {
            float x, y;
            tab_geo(i, *this, x, y);
            if (ug::mouse_in(x, y, 0.07f, 0.07f)) return true;
        }
    return false;
}

static std::string titled_cat(const std::string& c) { return uic::titled(lower(c)); }

static void draw_slot_frame(float x, float y, float sz, Rgba border, Rgba bg) {
    ug::quad(x, y, sz + 0.008f, sz + 0.008f, border);
    ug::quad(x, y, sz, sz, bg);
}

// InventoryUI grid: equipped paper-doll gear (weapon/offhand/armor/trinkets) is hidden from the 5x5 grid.
static ItemPtr gget(const InventoryBag& bag, int i) {
    ItemPtr it = bag.get(i);
    return (i < bag.base_capacity && is_paper_doll_item(it.get())) ? nullptr : it;
}

static void draw_inventory_tab(Ui& ui, Game& g, float rx, std::string& info_title, std::string& info_desc) {
    const auto& bag = g.inventory.active_bag();
    int hov = grid_slot_at(ui);
    for (int i = 0; i < 25; ++i) {
        float x, y;
        slot_center(i, x, y, rx);
        ItemPtr it = gget(bag, i);
        Rgba border, bg;
        if (i == ui.selected) {
            border = rgba(252, 206, 76, 255);
            bg = rgba(52, 46, 30, 245);
        } else if (i == hov) {
            border = it ? rarity_rgb(it->rarity, 240) : rgba(142, 212, 248, 240);
            bg = it ? rgba(42, 48, 66, 245) : rgba(38, 46, 62, 240);
        } else if (it) {
            border = it->rarity.empty() || lower(it->rarity) == "common" ? rgba(96, 108, 134, 232) : rarity_rgb(it->rarity, 238);
            bg = rgba(32, 38, 52, 242);
        } else {
            border = rgba(54, 60, 76, 205);
            bg = rgba(24, 28, 38, 236);
        }
        if (it && it->equipped) ug::quad(x, y, SLOT + 0.011f, SLOT + 0.011f, rgba(94, 232, 142, 245));
        draw_slot_frame(x, y, SLOT, border, bg);
        if (!it) continue;
        bool ghost = ui.dragging && ui.drag_src == i;
        ug::icon(it->icon_key, x, y, 1.f, ghost ? 90 : 255);
        if (it->equipped) ug::text("E", x - 0.037f, y + 0.037f, 0.50f, rgb(118, 250, 162), 0.f, 0.f);
        if (it->quantity > 1) ug::text(std::to_string(it->quantity), x + 0.040f, y - 0.040f, 0.54f, rgb(255, 232, 148), 0.5f, -0.5f);
        if (it->max_charges > 0)
            ug::text(std::to_string(it->charges) + "/" + std::to_string(it->max_charges), x + 0.040f, y - 0.040f, 0.46f, rgb(152, 226, 255), 0.5f,
                     -0.5f);
    }
    if (ui.selected >= 0 && gget(bag, ui.selected)) {
        ItemPtr it = gget(bag, ui.selected);
        info_title = "Moving: " + it->name + "  [" + titled_cat(it->category) + "]";
        info_desc = "Click any slot to move or swap  |  Right-click to cancel";
    } else if (hov >= 0 && gget(bag, hov)) {
        ItemPtr it = gget(bag, hov);
        info_title = it->name + (it->equipped ? " [Equipped]" : "") + "  [" + titled_cat(it->category) + "]";
        info_desc = clean_text(it->description).substr(0, 52);
    }
}

static void draw_equipment_tab(Ui& ui, Game& g, float rx) {
    const float ry = INV_ROOT_Y;
    Rgba line = rgba(74, 82, 104, 255);
    ug::quad(rx, ry + 0.07f, 0.010f, 0.27f, line);
    ug::quad(rx, ry + 0.085f, 0.25f, 0.010f, line);
    ug::quad(rx, ry + 0.205f, 0.38f, 0.010f, line);
    int hov = eq_slot_at(ui);
    const auto& bag = g.inventory.active_bag();
    ItemPtr main_w = nullptr;
    int wi = eq_bag_index(g, "weapon");
    if (wi >= 0) main_w = bag.get(wi);
    bool two_h = main_w && g.items.is_two_handed(*main_w) && !g.items.is_dual_wield(*main_w);
    for (int i = 0; i < 7; ++i) {
        float x = rx + kEq[i].x, y = ry + kEq[i].y;
        int bi = eq_bag_index(g, kEq[i].key);
        ItemPtr it = bi >= 0 ? bag.get(bi) : nullptr;
        Rgba border, bg;
        if (i == hov) {
            border = it ? rarity_rgb(it->rarity, 240) : rgba(142, 212, 248, 240);
            bg = it ? rgba(42, 48, 66, 245) : rgba(38, 46, 62, 240);
        } else if (it) {
            border = lower(it->rarity) == "common" ? rgba(150, 160, 184, 238) : rarity_rgb(it->rarity, 238);
            bg = rgba(32, 38, 52, 242);
        } else {
            border = rgba(54, 60, 76, 205);
            bg = rgba(24, 28, 38, 236);
        }
        ug::quad(x, y, 0.092f + 0.010f, 0.092f + 0.010f, border);
        ug::quad(x, y, 0.092f, 0.092f, bg);
        if (it) {
            ug::icon(it->icon_key, x, y);
            if (it->max_charges > 0)
                ug::text(std::to_string(it->charges) + "/" + std::to_string(it->max_charges), x + 0.042f, y - 0.042f, 0.46f, rgb(152, 226, 255),
                         0.5f, -0.5f);
        } else {
            ug::text(kEq[i].label, x, y, 0.54f, rgb(92, 104, 132), 0.f, 0.f);
        }
        if (i == 3 && !it && two_h) {
            ug::quad(x, y, 0.092f, 0.092f, rgba(12, 14, 22, 150));
            ug::text("2H", x, y, 0.95f, rgb(252, 206, 76), 0.f, 0.f);
        }
    }
    ug::text("Double-click to unequip  |  Right-click charges", rx, ry - 0.262f, 0.54f, rgb(150, 164, 190), 0.f, 0.f);
    if (two_h) ug::text("Two-handed weapon: off-hand occupied", rx, ry - 0.292f, 0.54f, rgb(252, 206, 76), 0.f, 0.f);
}

static const float kPlusX = 0.228f, kPlusSz = 0.032f;

static void draw_stats_tab(Ui&, Game& g, float rx) {
    const float ry = INV_ROOT_Y;
    auto L = [&](const std::string& s, float x, float y, float sc, Rgba c) { ug::text(s, rx + x, ry + y, sc, c, -0.5f, 0.f); };
    int lvl = g.progression.level, req = xp_needed_for_next_level(lvl);
    L("Level " + std::to_string(lvl), -0.25f, 0.292f, 0.78f, rgb(252, 220, 128));
    float ratio = 1.f;
    Rgba fill = rgb(116, 232, 148);
    std::string xp_s = "(MAX)";
    if (lvl < MAX_LEVEL && req > 0) {
        xp_s = "(" + std::to_string(g.progression.xp) + " / " + std::to_string(req) + ")";
        ratio = clampf(static_cast<float>(g.progression.xp) / req, 0.f, 1.f);
        fill = rgb(242, 188, 64);
    }
    ug::text(xp_s, rx + 0.25f, ry + 0.292f, 0.60f, rgb(200, 224, 248), 0.5f, 0.f);
    const float bw = 0.504f, bh = 0.020f, by = ry + 0.256f;
    ug::quad(rx, by, bw + 0.006f, bh + 0.006f, rgba(120, 102, 68, 240));
    ug::quad(rx, by, bw, bh, rgba(16, 20, 32, 245));
    if (bw * ratio > 0.001f) ug::quad(rx - bw * 0.5f + bw * ratio * 0.5f, by, bw * ratio, bh, fill);
    L("ATTRIBUTES", -0.25f, 0.212f, 0.64f, rgb(252, 220, 128));
    int pts = g.progression.unspent_stat_points;
    if (pts > 0)
        ug::text(std::to_string(pts) + (pts == 1 ? " pt available" : " pts available"), rx + 0.25f, ry + 0.212f, 0.60f, rgb(255, 120, 100), 0.5f, 0.f);
    static const char* labels[4] = {"Strength", "Dexterity", "Magic", "Vitality"};
    for (int i = 0; i < 4; ++i) {
        float y = 0.168f - i * 0.050f;
        ug::quad(rx, ry + y, 0.51f, 0.042f, rgba(22, 26, 38, 240));
        L(labels[i], -0.235f, y, 0.62f, rgb(200, 212, 232));
        int v = g.stats.value(i);
        Rgba vc = v > BASE_STAT_VALUE ? rgb(124, 242, 166) : v < BASE_STAT_VALUE ? rgb(255, 132, 122) : rgb(214, 224, 240);
        ug::text(std::to_string(v), rx - 0.060f, ry + y, 0.82f, vc, 0.f, 0.f);
        int a = g.stats.allocated[i], gr = g.stats.gear[i], e = g.stats.effect[i];
        std::string brk = "base " + std::to_string(BASE_STAT_VALUE + a);
        auto sgn = [](int n) { return (n >= 0 ? "+" : "") + std::to_string(n); };
        if (gr) brk += "  gear " + sgn(gr);
        if (e) brk += "  effects " + sgn(e);
        L(brk, -0.020f, y, 0.48f, rgb(140, 154, 180));
        if (pts > 0) {
            bool hov = ug::mouse_in(rx + kPlusX, ry + y, kPlusSz + 0.01f, kPlusSz + 0.01f);
            ug::quad(rx + kPlusX, ry + y, kPlusSz, kPlusSz, hov ? rgb(236, 72, 64) : rgb(196, 44, 40));
            ug::quad(rx + kPlusX, ry + y, kPlusSz * 0.56f, kPlusSz * 0.16f, rgb(255, 240, 236));
            ug::quad(rx + kPlusX, ry + y, kPlusSz * 0.16f, kPlusSz * 0.56f, rgb(255, 240, 236));
        }
    }
    L("COMBAT", -0.25f, -0.036f, 0.64f, rgb(252, 220, 128));
    char buf[6][24];
    double atk = (1.0 / std::max(0.01, g.stats.attack_cooldown_multiplier()) - 1.0) * 100.0;
    double mv = (g.stats.move_speed_multiplier() - 1.0) * 100.0;
    std::snprintf(buf[0], 24, "%d", g.max_hp());
    std::snprintf(buf[1], 24, "%+d", g.stats.melee_damage_bonus());
    std::snprintf(buf[2], 24, "%+d", g.stats.ranged_damage_bonus());
    std::snprintf(buf[3], 24, "%+d", g.stats.spell_damage_bonus());
    std::snprintf(buf[4], 24, "%+.0f%%", mv);
    std::snprintf(buf[5], 24, "%+.0f%%", atk);
    static const char* dl[6] = {"Max HP", "Melee Dmg", "Ranged Dmg", "Spell Dmg", "Move Speed", "Attack Speed"};
    for (int i = 0; i < 6; ++i) {
        float x = -0.235f + (i % 2) * 0.26f, y = -0.072f - (i / 2) * 0.038f;
        L(dl[i], x, y, 0.52f, rgb(170, 184, 210));
        L(buf[i], x + 0.135f, y, 0.58f, rgb(236, 242, 252));
    }
    L("ACTIVE EFFECTS", -0.25f, -0.188f, 0.64f, rgb(252, 220, 128));
    if (g.effects.active().empty()) {
        ug::text("No active buffs or debuffs", rx, ry - 0.252f, 0.56f, rgb(120, 134, 160), 0.f, 0.f);
    } else {
        int k = 0;
        for (const auto& kv : g.effects.active()) {
            float x = rx - 0.195f + (k % 6) * 0.078f, y = ry - 0.244f - (k / 6) * 0.082f;
            ug::quad(x, y, 0.056f, 0.056f, kv.second.is_debuff ? rgb(198, 46, 46) : rgb(46, 86, 168));
            ug::quad(x, y, 0.048f, 0.048f, rgb(248, 250, 255));
            ug::quad(x, y, 0.012f, 0.034f, kv.second.is_debuff ? rgb(204, 42, 42) : rgb(42, 108, 224));
            ug::quad(x, y, 0.034f, 0.012f, kv.second.is_debuff ? rgb(204, 42, 42) : rgb(42, 108, 224));
            if (++k >= 12) break;
        }
    }
}

static void draw_quests_tab(Game&, float rx) {
    const float ry = INV_ROOT_Y;
    ug::text("ACTIVE QUESTS", rx - 0.25f, ry + 0.292f, 0.64f, rgb(252, 220, 128), -0.5f, 0.f);
    ug::text("No active quests", rx, ry + 0.10f, 0.62f, rgb(150, 164, 190), 0.f, 0.f);
    ug::text("Speak with townsfolk and check notice boards for work.", rx, ry + 0.06f, 0.50f, rgb(120, 134, 160), 0.f, 0.f);
}

static void draw_tab_strip(Ui& ui) {
    if (ui.tabs_locked || !ui.shop_id.empty()) return;
    const float BTN = 0.064f;
    static const Rgba fills[4] = {rgb(112, 98, 86), rgb(88, 98, 112), rgb(92, 106, 94), rgb(106, 92, 112)};
    int hov_i = -1;
    for (int i = 0; i < 4; ++i) {
        float x, y;
        tab_geo(i, ui, x, y);
        bool act = ui.inv_tab == kTabs[i], hov = ug::mouse_in(x, y, BTN + 0.006f, BTN + 0.006f);
        if (hov) hov_i = i;
        auto mul = [](Rgba c, float m) {
            return rgb(std::min(255, static_cast<int>(c.r * m)), std::min(255, static_cast<int>(c.g * m)), std::min(255, static_cast<int>(c.b * m)));
        };
        Rgba f = hov ? mul(fills[i], 1.12f) : fills[i];
        ug::quad(x + 0.004f, y - 0.005f, BTN + 0.006f, BTN + 0.006f, rgba(0, 0, 0, 120));
        ug::quad(x, y, BTN + 0.006f, BTN + 0.006f, act ? rgb(255, 214, 76) : hov ? rgb(255, 255, 255) : rgb(40, 26, 20));
        ug::quad(x, y, BTN - 0.004f, BTN - 0.004f, f);
        ug::quad(x, y + 0.3f * BTN, BTN - 0.012f, 0.22f * BTN, mul(f, 1.18f));
        ug::quad(x, y - 0.4f * BTN, BTN - 0.012f, 0.10f * BTN, mul(f, 0.80f));
        ug::tab_icon(kTabs[i], x, y);
    }
    if (hov_i >= 0) {
        float x, y;
        tab_geo(hov_i, ui, x, y);
        float ty = y - BTN * 0.5f - 0.030f, w = ug::text_width(kTabLabels[hov_i], 0.62f) + 0.03f;
        ug::quad(x, ty, w, 0.032f, rgba(14, 16, 26, 240));
        ug::text(kTabLabels[hov_i], x, ty, 0.62f, rgb(255, 232, 160), 0.f, 0.f);
    }
}

void draw_character_window(Ui& ui, Game& g) {
    float rx = root_x(ui), ry = INV_ROOT_Y;
    if (!g_inv_locked) ug::quad(rx, ry, INV_W + 0.024f, INV_H + 0.024f, rgba(252, 206, 76, 235));
    ug::quad(rx, ry, INV_W + 0.014f, INV_H + 0.014f, rgba(168, 132, 76, 236));
    ug::quad(rx, ry, INV_W, INV_H, rgba(18, 20, 28, 246));
    std::string title = ui.inv_tab == "inventory"   ? "INVENTORY  (" + std::to_string(g.inventory.active_bag().used_slots()) + "/25)"
                        : ui.inv_tab == "equipment" ? "EQUIPMENT"
                        : ui.inv_tab == "stats"     ? "CHARACTER"
                                                    : "QUEST LOG";
    ug::text(title, rx - 0.25f, ry + 0.348f, 0.80f, rgb(252, 220, 128));
    ug::padlock(rx + 0.212f, ry + 0.336f, g_inv_locked, 0.026f);
    ug::close_x(rx + 0.244f, ry + 0.336f, 0.026f);
    if (ui.inv_tab == "inventory") {
        std::string it_title = "Backpack", it_desc = "Click/drag move  |  Shift-click split  |  Dbl-click equip";
        draw_inventory_tab(ui, g, rx, it_title, it_desc);
        ug::quad(rx, ry - 0.236f, 0.516f, 0.072f, rgba(12, 14, 22, 236));
        T(it_title, rx - 0.244f, ry - 0.212f, 0.64f, rgb(255, 224, 128));
        T(it_desc, rx - 0.244f, ry - 0.240f, 0.52f, rgb(186, 198, 218));
        ug::quad(rx, ry - 0.334f, 0.516f, 0.048f, rgba(12, 15, 24, 242));
        const float xs[4] = {rx - 0.205f, rx - 0.075f, rx + 0.055f, rx + 0.185f};
        coin_row(g.copper, ry - 0.334f, xs);
    } else if (ui.inv_tab == "equipment") {
        draw_equipment_tab(ui, g, rx);
    } else if (ui.inv_tab == "stats") {
        draw_stats_tab(ui, g, rx);
    } else {
        draw_quests_tab(g, rx);
    }
    draw_tab_strip(ui);
}

void draw_drag_ghost_and_tooltips(Ui& ui, Game& g) {
    const auto& bag = g.inventory.active_bag();
    float mx = ug::mouse_x(), my = ug::mouse_y();
    if (ui.drag_src >= 0 && !ui.dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && std::hypot(mx - ui.drag_x0, my - ui.drag_y0) > 0.012f)
        ui.dragging = true;
    if (ui.dragging && ui.drag_src >= 0) {
        if (ItemPtr it = gget(bag, ui.drag_src)) ug::icon(it->icon_key, mx, my, 1.f, 210);
        return;
    }
    // hover tooltip after 1.0 s (InventoryUI._HOVER_DELAY)
    int key = -1000;
    ItemPtr it = nullptr;
    if (ui.inv_tab == "inventory") {
        int s = grid_slot_at(ui);
        if (s >= 0 && (it = gget(bag, s))) key = s;
    } else if (ui.inv_tab == "equipment") {
        int e = eq_slot_at(ui);
        int bi = e >= 0 ? eq_bag_index(g, kEq[e].key) : -1;
        if (bi >= 0 && (it = bag.get(bi))) key = 100 + bi;
    }
    if (key != ui.hover_key) {
        ui.hover_key = key;
        ui.hover_since = GetTime();
    }
    if (it && GetTime() - ui.hover_since >= 1.0 && ui.selected < 0) draw_item_tooltip(g, *it, mx, my, ui.shop_id.empty() ? "Value" : "Sells for",
                                                                                          ui.shop_id.empty() ? -1 : vendor_sell_unit_price(it->value_copper, it->stackable));
}

// ---- Character window mouse handling (InventoryUI.input)
bool Ui::inv_mouse_down(Game& g, bool right) {
    float rx = root_x(*this), ry = INV_ROOT_Y;
    auto& bag = g.inventory.active_bag();
    if (!right) {
        if (ug::mouse_in(rx + 0.244f, ry + 0.336f, 0.03f, 0.03f)) {
            open_inventory(false);
            if (!shop_id.empty()) close_shop(g);
            if (g.cooking.open) g.close_cooking();
            return true;
        }
        if (ug::mouse_in(rx + 0.212f, ry + 0.336f, 0.03f, 0.03f)) {
            g_inv_locked = !g_inv_locked;
            return true;
        }
        if (!tabs_locked && shop_id.empty())
            for (int i = 0; i < 4; ++i) {
                float x, y;
                tab_geo(i, *this, x, y);
                if (ug::mouse_in(x, y, 0.07f, 0.07f)) {
                    inv_tab = kTabs[i];
                    selected = -1;
                    return true;
                }
            }
    }
    if (inv_tab == "stats" && !right && g.progression.unspent_stat_points > 0) {
        static const char* keys[4] = {"strength", "dexterity", "magic", "vitality"};
        for (int i = 0; i < 4; ++i)
            if (ug::mouse_in(rx + kPlusX, ry + 0.168f - i * 0.050f, kPlusSz + 0.01f, kPlusSz + 0.01f)) {
                if (g.progression.spend_stat_point(keys[i])) g.recompute_stats();
                return true;
            }
    }
    if (inv_tab == "equipment") {
        int e = eq_slot_at(*this);
        if (e >= 0) {
            int bi = eq_bag_index(g, kEq[e].key);
            if (bi < 0) return true;
            if (right) {
                g.use_item_charge(bi);
                return true;
            }
            double now = GetTime();
            if (last_click_slot == 100 + bi && now - last_click_t <= 0.5) {
                g.use_slot(bi);  // unequip
                last_click_slot = -100;
            } else {
                last_click_slot = 100 + bi;
                last_click_t = now;
            }
            return true;
        }
    }
    if (inv_tab == "inventory") {
        int s = grid_slot_at(*this);
        if (right) {
            if (selected >= 0) {
                selected = -1;
                return true;
            }
            if (s >= 0 && gget(bag, s)) {
                if (g.cooking.open) {
                    g.cooking_add_from_slot(s);
                } else if (!shop_id.empty() && shop_id != "mercenaries") {
                    g.sell(s);
                } else if (gget(bag, s)->max_charges > 0) {
                    g.use_item_charge(s);
                }
            }
            return inv_pointer_over();
        }
        if (s >= 0) {
            double now = GetTime();
            if (last_click_slot == s && now - last_click_t <= 0.5 && gget(bag, s)) {
                last_click_slot = -100;
                selected = -1;
                drag_src = -1;
                if (!shop_id.empty() && shop_id != "mercenaries") g.sell(s);
                else if (g.cooking.open) g.cooking_add_from_slot(s);
                else g.use_slot(s);
                return true;
            }
            if (selected >= 0) {
                if (s != selected) g.inventory.move_or_swap(selected, s);
                selected = -1;
                last_click_slot = -100;
                return true;
            }
            ItemPtr it = gget(bag, s);
            if (!it) return true;
            if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
                if (it->quantity > 1) {
                    auto empty = bag.find_empty();
                    if (empty) {
                        InventoryItem half = *it;
                        half.quantity = it->quantity / 2;
                        half.equipped = false;
                        it->quantity -= half.quantity;
                        g.inventory.active_bag().set(*empty, std::make_shared<InventoryItem>(half));
                    } else {
                        g.toast("No free slot to split into.", 2.0f);
                    }
                }
                return true;
            }
            last_click_slot = s;
            last_click_t = now;
            drag_src = s;
            drag_x0 = ug::mouse_x();
            drag_y0 = ug::mouse_y();
            dragging = false;
            return true;
        }
    }
    return inv_pointer_over();
}

void Ui::inv_mouse_up(Game& g) {
    if (drag_src < 0) return;
    int src = drag_src;
    drag_src = -1;
    if (!dragging) {
        selected = -1;
        // plain click on an item picks it up for click-to-move unless it was the first half of a double-click
        if (inv_tab == "inventory" && gget(g.inventory.active_bag(), src)) selected = src;
        return;
    }
    dragging = false;
    selected = -1;
    int dst = grid_slot_at(*this);
    if (dst >= 0) {
        if (dst != src) g.inventory.move_or_swap(src, dst);
        return;
    }
    if (inv_pointer_over()) return;
    // dropped outside the window: cooking slots, the merchant (sell) or the ground
    float mx = ug::mouse_x(), my = ug::mouse_y();
    if (g.cooking.open && std::fabs(mx + 0.30f) <= 0.28f && std::fabs(my - 0.04f) <= 0.31f) {
        g.cooking_add_from_slot(src);
    } else if (!shop_id.empty() && std::fabs(mx + 0.34f) <= 0.28f && std::fabs(my - 0.02f) <= 0.41f) {
        if (shop_id != "mercenaries") g.sell(src);
    } else if (!pointer_over_ui(g)) {
        g.drop_slot(src);
    }
}

// =========================================================================== merchant
namespace {
std::vector<ShopEntry> g_stock;
std::string g_stock_id;
const NpcState* shop_npc(const Game& g, const std::string& shop_id) {
    for (const auto& n : g.npcs)
        if (n.shop_id == shop_id || (shop_id == "mercenaries" && n.shop_id == "faire_mercenaries")) return &n;
    return nullptr;
}
const char* shop_noun(const std::string& id) {
    if (id == "faire_armor") return "Armors";
    if (id == "faire_trinkets") return "Trinkets";
    if (id == "faire_apothecary") return "Potions";
    if (id == "faire_magic_weapons") return "Staves";
    if (id == "alpine_hermit") return "Supplies";
    if (id == "mercenaries") return "Mercenaries";
    return "Swords";
}
constexpr float SHOP_X = -0.34f, SHOP_Y = 0.02f, SHOP_W = 0.56f, SHOP_H = 0.82f;
void shop_slot(int i, float& x, float& y) {
    x = SHOP_X - 0.2f + (i % 5) * 0.1f;
    y = SHOP_Y + 0.278f - (i / 5) * 0.1f;
}
int shop_pages() { return std::max(1, static_cast<int>((g_stock.size() + 24) / 25)); }
}  // namespace

void Ui::open_shop(Game& g, const std::string& shop) {
    shop_id = shop;
    shop_page = 0;
    confirm_entry = -1;
    g_stock = g.shop_stock(shop);
    g_stock_id = shop;
    open_inventory(true);
    inv_tab = "inventory";
}

void Ui::close_shop(Game& g) {
    shop_id.clear();
    dialog_npc.clear();
    confirm_entry = -1;
    g.open_shop.clear();
    g.talking_to.clear();
    open_inventory(false);
}

void draw_merchant_dialog(Ui& ui, Game& g) {
    const NpcState* n = nullptr;
    for (const auto& x : g.npcs)
        if (x.id == ui.dialog_npc) n = &x;
    if (!n) return;
    const std::string& sid = n->shop_id;
    ug::quad(0, 0, 2.2f, 1.2f, rgba(8, 10, 16, 148));
    ug::quad(0, 0, 0.68f, 0.44f, rgba(168, 132, 76, 240));
    ug::quad(0, 0, 0.65f, 0.41f, rgba(22, 20, 28, 248));
    std::string up = n->name, tt = n->title;
    for (auto& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (auto& c : tt) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    T(up + "  " + EMDASH + "  " + tt, 0, 0.145f, 0.80f, rgb(252, 220, 128), 0.f, 0.f);
    std::string sub = "Finest blades from across the realm! Care to see my wares?", b1 = "[1]  Show me your wares  (Browse Swords)";
    if (sid == "faire_armor") sub = "Cloth, leather, and forged steel plate! Care to inspect my armor?", b1 = "[1]  Show me your wares  (Browse Armor)";
    else if (sid == "faire_trinkets") sub = "Amulets, scarabs, and lucky pocket charms! Care to see my trinkets?", b1 = "[1]  Show me your wares  (Browse Trinkets)";
    else if (sid == "faire_apothecary") sub = "Freshly brewed potions and healing draughts! Care to see my wares?", b1 = "[1]  Show me your wares  (Browse Potions)";
    else if (sid == "alpine_hermit") sub = "Warm your hands by the fire! I keep a few Healing Potions for mountain travelers.", b1 = "[1]  Show me your supplies  (Browse Potions)";
    else if (sid == "faire_magic_weapons") sub = "Wooden and enchanted staves, plus arcane recharging for spent foci!", b1 = "[1]  Show me your wares  (Browse Staves)";
    else if (sid == "faire_mercenaries") sub = "Sworn sellswords ready to march into the tombs at your side!", b1 = "[1]  Browse mercenaries for hire";
    ug::text(sub, 0, 0.088f, 0.60f, rgb(218, 212, 198), 0.f, 0.f);
    auto btn = [&](float y, float w, float h, Rgba c, const std::string& t, float sc, Rgba tc) {
        bool hov = ug::mouse_in(0, y, w, h);
        ug::quad(0, y, w, h, hov ? rgba(std::min(255, c.r + 24), std::min(255, c.g + 24), std::min(255, c.b + 24), c.a) : c);
        ug::text(t, 0, y, sc, tc, 0.f, 0.f);
    };
    btn(0.008f, 0.52f, 0.062f, rgba(138, 44, 48, 246), b1, 0.66f, rgb(255, 240, 204));
    btn(-0.070f, 0.52f, 0.056f, rgba(46, 48, 66, 242), "[2]  Chat about the Faire", 0.62f, rgb(226, 232, 244));
    bool recharge = sid == "faire_magic_weapons";
    if (recharge) btn(-0.132f, 0.52f, 0.052f, rgba(36, 72, 142, 244), "[3]  Recharge magic staves  (~5% of value)", 0.60f, rgb(198, 240, 255));
    btn(recharge ? -0.188f : -0.144f, 0.30f, 0.048f, rgba(34, 34, 44, 235), "[Esc]  Farewell", 0.58f, rgb(186, 194, 208));
}

static void draw_shop_confirm(Ui& ui, Game& g) {
    if (ui.confirm_entry < 0 || ui.confirm_entry >= static_cast<int>(g_stock.size())) return;
    const ShopEntry& e = g_stock[static_cast<size_t>(ui.confirm_entry)];
    ug::quad(0, 0, 2.4f, 1.4f, rgba(6, 8, 14, 150));
    ug::quad(0, 0.02f, 0.60f, 0.26f, rgba(216, 174, 86, 248));
    ug::quad(0, 0.02f, 0.58f, 0.24f, rgba(16, 20, 30, 250));
    ug::text("CONFIRM PURCHASE", 0, 0.10f, 0.92f, rgb(252, 218, 124), 0.f, 0.f);
    T(e.item.name + (e.item.quantity > 1 ? " x" + std::to_string(e.item.quantity) : ""), 0, 0.055f, 0.70f, rarity_rgb(e.item.rarity), 0.f, 0.f);
    ug::text("Price: " + format_copper(e.price) + "   (Purse: " + format_copper(g.copper) + ")", 0, 0.018f, 0.60f, rgb(210, 220, 236), 0.f, 0.f);
    ug::quad(-0.12f, -0.048f, 0.20f, 0.060f, rgba(46, 120, 62, 245));
    ug::quad(0.12f, -0.048f, 0.20f, 0.060f, rgba(42, 62, 92, 245));
    ug::text("[Y] Buy", -0.12f, -0.048f, 0.72f, rgb(236, 255, 236), 0.f, 0.f);
    ug::text("[N] Cancel", 0.12f, -0.048f, 0.72f, rgb(222, 232, 248), 0.f, 0.f);
}

void draw_shop(Ui& ui, Game& g) {
    if (g_stock_id != ui.shop_id) {
        g_stock = g.shop_stock(ui.shop_id);
        g_stock_id = ui.shop_id;
    }
    const NpcState* n = shop_npc(g, ui.shop_id);
    std::string mname = n ? n->name : "Merchant";
    ug::quad(SHOP_X, SHOP_Y, SHOP_W + 0.014f, SHOP_H + 0.014f, rgba(168, 132, 76, 236));
    ug::quad(SHOP_X, SHOP_Y, SHOP_W, SHOP_H, rgba(18, 20, 28, 246));
    std::string up = mname;
    for (auto& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    T(up + "'S WARES  (" + std::to_string(g_stock.size()) + " " + shop_noun(ui.shop_id) + ")", SHOP_X - 0.25f, SHOP_Y + 0.38f, 0.80f,
      rgb(252, 220, 128));
    float ex = SHOP_X + SHOP_W * 0.5f - 0.044f, ey = SHOP_Y + SHOP_H * 0.5f - 0.038f;
    bool esc_h = ug::mouse_in(ex, ey, 0.048f, 0.032f);
    ug::quad(ex, ey, 0.048f, 0.032f, esc_h ? rgba(140, 48, 52, 245) : rgba(96, 36, 40, 235));
    ug::text("ESC", ex, ey, 0.52f, rgb(246, 224, 212), 0.f, 0.f);
    ui.shop_page = std::clamp(ui.shop_page, 0, shop_pages() - 1);
    int hov = -1;
    for (int i = 0; i < 25; ++i) {
        float x, y;
        shop_slot(i, x, y);
        size_t idx = static_cast<size_t>(ui.shop_page * 25 + i);
        bool has = idx < g_stock.size();
        bool h = has && ug::mouse_in(x, y, SLOT + 0.008f, SLOT + 0.008f) && ui.confirm_entry < 0;
        if (h) hov = static_cast<int>(idx);
        Rgba border = rgba(54, 60, 76, 205), bg = rgba(24, 28, 38, 236);
        if (has) {
            const auto& it = g_stock[idx].item;
            border = h ? rgba(142, 212, 248, 240) : lower(it.rarity) == "common" ? rgba(96, 108, 134, 232) : rarity_rgb(it.rarity, 238);
            bg = h ? rgba(42, 48, 66, 245) : rgba(32, 38, 52, 242);
        }
        draw_slot_frame(x, y, SLOT, border, bg);
        if (!has) continue;
        const ShopEntry& e = g_stock[idx];
        ug::icon(e.item.icon_key, x, y);
        ug::text(format_copper(e.price), x + 0.040f, y - 0.040f, 0.46f, rgb(252, 216, 104), 0.5f, -0.5f);
        if (e.item.quantity > 1) ug::text("x" + std::to_string(e.item.quantity), x - 0.040f, y + 0.040f, 0.45f, rgb(236, 240, 248), -0.5f, 0.5f);
    }
    // paging
    float py = SHOP_Y - 0.192f;
    bool can_prev = ui.shop_page > 0, can_next = ui.shop_page < shop_pages() - 1;
    ug::quad(SHOP_X - 0.155f, py, 0.115f, 0.034f, can_prev ? rgba(52, 72, 110, 240) : rgba(34, 40, 56, 220));
    ug::text("< Prev", SHOP_X - 0.155f, py, 0.56f, can_prev ? rgb(226, 236, 250) : rgb(110, 120, 140), 0.f, 0.f);
    ug::quad(SHOP_X + 0.155f, py, 0.115f, 0.034f, can_next ? rgba(52, 72, 110, 240) : rgba(34, 40, 56, 220));
    ug::text("Next >", SHOP_X + 0.155f, py, 0.56f, can_next ? rgb(226, 236, 250) : rgb(110, 120, 140), 0.f, 0.f);
    ug::text("Page " + std::to_string(ui.shop_page + 1) + " / " + std::to_string(shop_pages()), SHOP_X, py, 0.62f, rgb(252, 220, 128), 0.f, 0.f);
    // footer + purse
    ug::quad(SHOP_X, SHOP_Y - 0.268f, 0.516f, 0.092f, rgba(12, 14, 22, 236));
    std::string ft = mname + "'s Stock", fd = "Click an item to buy  |  Drag/double-click pack item to sell";
    if (hov >= 0) {
        const auto& it = g_stock[static_cast<size_t>(hov)].item;
        ft = it.name + "  [" + titled_cat(it.category) + "]";
        fd = "Price: " + format_copper(g_stock[static_cast<size_t>(hov)].price) + "  |  Click to buy";
    }
    T(ft, SHOP_X - 0.244f, SHOP_Y - 0.234f, 0.64f, rgb(255, 224, 128));
    T(fd, SHOP_X - 0.244f, SHOP_Y - 0.264f, 0.52f, rgb(186, 198, 218));
    ug::quad(SHOP_X, SHOP_Y - 0.354f, 0.516f, 0.048f, rgba(12, 15, 24, 242));
    ug::text("PURSE:", SHOP_X - 0.244f, SHOP_Y - 0.354f, 0.52f, rgb(200, 210, 226), -0.5f, 0.f);
    const float xs[4] = {SHOP_X - 0.115f, SHOP_X - 0.015f, SHOP_X + 0.085f, SHOP_X + 0.185f};
    coin_row(n ? n->purse : 0, SHOP_Y - 0.354f, xs, 0.56f);
    if (hov >= 0 && GetTime() - ui.hover_since > 0.0) {
        const ShopEntry& e = g_stock[static_cast<size_t>(hov)];
        draw_item_tooltip(g, e.item, ug::mouse_x(), ug::mouse_y(), "Price", e.price / std::max(1, e.item.quantity), false);
    }
    draw_shop_confirm(ui, g);
}

bool Ui::shop_click(Game& g) {
    if (!dialog_npc.empty()) {
        const NpcState* n = nullptr;
        for (const auto& x : g.npcs)
            if (x.id == dialog_npc) n = &x;
        if (!n) return false;
        bool recharge = n->shop_id == "faire_magic_weapons";
        if (ug::mouse_in(0, 0.008f, 0.52f, 0.062f)) handle_key(g, "1");
        else if (ug::mouse_in(0, -0.070f, 0.52f, 0.056f)) handle_key(g, "2");
        else if (recharge && ug::mouse_in(0, -0.132f, 0.52f, 0.052f)) handle_key(g, "3");
        else if (ug::mouse_in(0, recharge ? -0.188f : -0.144f, 0.30f, 0.048f)) handle_key(g, "escape");
        return true;
    }
    if (confirm_entry >= 0) {
        if (ug::mouse_in(-0.12f, -0.048f, 0.20f, 0.060f)) {
            g.buy(shop_id, confirm_entry);
            g_stock = g.shop_stock(shop_id);
        }
        confirm_entry = -1;
        return true;
    }
    if (ug::mouse_in(SHOP_X + SHOP_W * 0.5f - 0.044f, SHOP_Y + SHOP_H * 0.5f - 0.038f, 0.048f, 0.032f)) {
        close_shop(g);
        return true;
    }
    if (ug::mouse_in(SHOP_X - 0.155f, SHOP_Y - 0.192f, 0.115f, 0.034f)) {
        shop_page = std::max(0, shop_page - 1);
        return true;
    }
    if (ug::mouse_in(SHOP_X + 0.155f, SHOP_Y - 0.192f, 0.115f, 0.034f)) {
        shop_page = std::min(shop_pages() - 1, shop_page + 1);
        return true;
    }
    for (int i = 0; i < 25; ++i) {
        float x, y;
        shop_slot(i, x, y);
        size_t idx = static_cast<size_t>(shop_page * 25 + i);
        if (idx < g_stock.size() && ug::mouse_in(x, y, SLOT + 0.008f, SLOT + 0.008f)) {
            confirm_entry = static_cast<int>(idx);
            return true;
        }
    }
    return ug::mouse_in(SHOP_X, SHOP_Y, SHOP_W + 0.014f, SHOP_H + 0.014f);
}

// =========================================================================== cooking
namespace {
constexpr float CK_X = -0.30f, CK_Y = 0.04f, CK_W = 0.56f, CK_H = 0.62f;
void ck_slot(int i, float& x, float& y) {
    x = CK_X - 2 * 0.100f + i * 0.100f;
    y = CK_Y + 0.10f;
}
}  // namespace

void draw_cooking(Ui&, Game& g) {
    ug::quad(CK_X, CK_Y, CK_W + 0.012f, CK_H + 0.012f, rgba(214, 150, 66, 235));
    ug::quad(CK_X, CK_Y, CK_W, CK_H, rgba(26, 20, 18, 238));
    ug::text("CAMPFIRE COOKING", CK_X, CK_Y + 0.272f, 1.05f, rgb(255, 214, 120), 0.f, 0.f);
    ug::text("Place fish and herbs here", CK_X, CK_Y + 0.232f, 0.62f, rgb(196, 180, 160), 0.f, 0.f);
    ug::padlock(CK_X + CK_W * 0.5f - 0.068f, CK_Y + CK_H * 0.5f - 0.044f, true, 0.026f);
    ug::close_x(CK_X + CK_W * 0.5f - 0.036f, CK_Y + CK_H * 0.5f - 0.044f, 0.026f);
    std::string name_line;
    for (int i = 0; i < 5; ++i) {
        float x, y;
        ck_slot(i, x, y);
        bool hov = ug::mouse_in(x, y, 0.096f, 0.096f);
        ug::quad(x, y, 0.096f, 0.096f, rgb(96, 70, 44));
        ug::quad(x, y, 0.088f, 0.088f, hov ? rgb(74, 58, 44) : rgb(46, 36, 30));
        if (i >= static_cast<int>(g.cooking.slots.size())) continue;
        const InventoryItem& s = g.cooking.slots[static_cast<size_t>(i)];
        if (s.item_id.empty()) continue;
        ug::icon(s.icon_key, x, y);
        if (s.quantity > 1) ug::text(std::to_string(s.quantity), x + 0.040f, y - 0.040f, 0.72f, rgb(255, 255, 255), 0.5f, -0.5f);
        if (hov) name_line = s.name + " x" + std::to_string(s.quantity);
    }
    auto pv = g.cooking_preview();
    auto it = g.professions.find("cooking");
    int lv = it != g.professions.end() ? it->second.level : 1, xp = it != g.professions.end() ? it->second.xp : 0;
    int nxt = it != g.professions.end() ? it->second.next_level_xp() : 90;
    T(name_line, CK_X, CK_Y + 0.020f, 0.72f, rgb(236, 226, 206), 0.f, 0.f);
    T(pv.status, CK_X, CK_Y - 0.040f, 0.78f, rgb(255, 232, 160), 0.f, 0.f);
    T(pv.chance, CK_X, CK_Y - 0.090f, 0.70f, rgb(176, 214, 176), 0.f, 0.f);
    ug::text("Cooking Lv." + std::to_string(lv) + "   XP " + std::to_string(xp) + "/" + std::to_string(nxt), CK_X, CK_Y - 0.140f, 0.66f,
             rgb(176, 186, 206), 0.f, 0.f);
    T(g.cooking_result, CK_X, CK_Y - 0.185f, 0.72f, rgb(255, 244, 196), 0.f, 0.f);
    bool hc = ug::mouse_in(CK_X - 0.13f, CK_Y - 0.235f, 0.22f, 0.064f), hx = ug::mouse_in(CK_X + 0.13f, CK_Y - 0.235f, 0.22f, 0.064f);
    ug::quad(CK_X - 0.13f, CK_Y - 0.235f, 0.22f, 0.064f, hc ? rgb(206, 104, 46) : rgb(170, 84, 36));
    ug::text("COOK", CK_X - 0.13f, CK_Y - 0.235f, 0.95f, rgb(255, 244, 214), 0.f, 0.f);
    ug::quad(CK_X + 0.13f, CK_Y - 0.235f, 0.22f, 0.064f, hx ? rgb(98, 88, 98) : rgb(70, 62, 70));
    ug::text("CANCEL", CK_X + 0.13f, CK_Y - 0.235f, 0.95f, rgb(230, 226, 236), 0.f, 0.f);
    ug::text("[Esc / F] Cancel  -  unused ingredients return to your pack", CK_X, CK_Y - 0.288f, 0.58f, rgb(150, 140, 128), 0.f, 0.f);
}

bool Ui::cooking_click(Game& g, bool right) {
    if (!g.cooking.open) return false;
    for (int i = 0; i < 5; ++i) {
        float x, y;
        ck_slot(i, x, y);
        if (ug::mouse_in(x, y, 0.096f, 0.096f)) {
            g.cooking_remove(i, !right);
            return true;
        }
    }
    if (right) return false;
    if (ug::mouse_in(CK_X + CK_W * 0.5f - 0.036f, CK_Y + CK_H * 0.5f - 0.044f, 0.03f, 0.03f) ||
        ug::mouse_in(CK_X + 0.13f, CK_Y - 0.235f, 0.22f, 0.064f)) {
        g.close_cooking();
        open_inventory(false);
        return true;
    }
    if (ug::mouse_in(CK_X - 0.13f, CK_Y - 0.235f, 0.22f, 0.064f)) {
        g.cook_slots();
        return true;
    }
    return ug::mouse_in(CK_X, CK_Y, CK_W, CK_H);
}

// =========================================================================== catch book
namespace {
const Json& cb_catalog(const Game& g, const std::string& tab) {
    const char* k = tab == "fishing" ? "fish" : tab == "mining" ? "minerals" : tab == "herbalism" ? "herbs" : "dishes";
    return g.professions_json[k];
}
std::string upper(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
std::string zone_short(const std::string& b) {
    if (b == "mesa" || b == "valley" || b == "alpine" || b == "tomb") return upper(b);
    return upper(b);
}
std::string biome_display(const Game& g, const std::string& b) {
    auto it = g.overworld.biome_names.find(b);
    return it != g.overworld.biome_names.end() ? it->second : upper(b);
}
Rgba prof_rarity(const Game& g, const std::string& r) {
    const Json& c = g.professions_json["rarity_rgb"][r];
    return c.is_array() ? rgb(c[0].i(), c[1].i(), c[2].i()) : rgb(204, 214, 228);
}
std::string prof_rarity_label(const Game& g, const std::string& r) { return g.professions_json["rarity_labels"].get_s(r, upper(r)); }
std::string fmt1(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v);
    return b;
}
std::string cb_icon_key(const std::string& tab, const Json& e, bool shiny) {
    std::string id = e.get_s("id");
    if (tab == "cooking") return e.get_s("item_id", id) + (shiny ? "_mw" : "");
    if (tab == "mining") return "ore_" + id;
    return "ing_" + id + (shiny ? "_shiny" : "");
}
}  // namespace

void draw_catch_book(Ui& ui, Game& g, Renderer& r) {
    const Json& cat = cb_catalog(g, ui.cb_tab);
    int n = static_cast<int>(cat.size());
    ui.cb_idx = std::clamp(ui.cb_idx, 0, std::max(0, n - 1));
    ug::quad(0, 0, ug::aspect() + 0.1f, 1.1f, rgb(20, 24, 36));
    auto lvl = [&](const char* p) {
        auto it = g.professions.find(p);
        return it != g.professions.end() ? it->second : ProfessionProgress{p};
    };
    ProfessionProgress prof = lvl(ui.cb_tab.c_str());
    std::string prof_lbl = ui.cb_tab == "fishing" ? "FISHING" : ui.cb_tab == "mining" ? "MINING" : ui.cb_tab == "herbalism" ? "HERBALISM" : "COOKING";
    std::string var_lbl = ui.cb_tab == "cooking" ? "MASTERWORKS" : ui.cb_tab == "mining" ? "PRISTINE" : "SHINIES";
    std::string odds_lbl = ui.cb_tab == "cooking" ? "MASTERWORK ODDS" : "SHINY ODDS";
    double odds = ui.cb_tab == "fishing" ? std::min(0.25, 0.06 + (prof.level - 1) * 0.015)
                  : ui.cb_tab == "mining" ? std::min(0.26, 0.07 + (prof.level - 1) * 0.015)
                                          : std::min(0.26, 0.06 + (prof.level - 1) * 0.015);
    int disc = 0, shiny = 0;
    for (const auto& e : cat.items()) {
        auto it = g.catch_book.find(e.get_s("id"));
        if (it != g.catch_book.end() && it->second.count > 0) ++disc;
        if (it != g.catch_book.end() && it->second.shiny > 0) ++shiny;
    }
    const Json* sel = n > 0 ? &cat[ui.cb_idx] : nullptr;
    if (ui.cb_tab == "cooking" && sel) {
        Game::Recipe r;
        r.min_level = sel->get_i("min_level", 1);
        odds = Game::masterwork_chance(prof.level, r);
    }
    int fill = static_cast<int>(std::lround(std::min(1.0, prof.xp / std::max(1.0, static_cast<double>(prof.next_level_xp()))) * 10));
    std::string bar = std::string(static_cast<size_t>(fill), '#') + std::string(static_cast<size_t>(10 - fill), '-');
    ug::quad(0, 0.468f, 2.0f, 0.065f, rgba(14, 18, 28, 240));
    ug::text("CATCH BOOK  |  " + prof_lbl + " LV." + std::to_string(prof.level) + " [" + bar + "] " + std::to_string(prof.xp) + "/" +
                 std::to_string(prof.next_level_xp()) + " XP  |  LOGGED: " + std::to_string(disc) + "/" + std::to_string(n) + "  |  " + var_lbl +
                 ": " + std::to_string(shiny) + "/" + std::to_string(n) + "  |  " + odds_lbl + ": " + fmt1(odds * 100) + "%",
             -0.86f, 0.482f, 0.84f, rgb(246, 216, 138));
    ug::quad(-0.64f, -0.01f, 0.46f, 0.84f, rgba(16, 20, 32, 232));
    const char* tabs[4] = {"fishing", "mining", "herbalism", "cooking"};
    const char* tl[4] = {"[1] Fish Lv.", "[2] Mine Lv.", "[3] Herb Lv.", "[4] Cook Lv."};
    const float tx[4] = {-0.822f, -0.710f, -0.598f, -0.486f};
    for (int i = 0; i < 4; ++i) {
        bool act = ui.cb_tab == tabs[i];
        bool hov = ug::mouse_in(tx[i], 0.378f, 0.108f, 0.046f);
        ug::quad(tx[i], 0.378f, 0.108f, 0.046f, act ? rgba(72, 96, 142, 250) : hov ? rgba(58, 74, 110, 250) : rgba(26, 32, 48, 220));
        ug::text(tl[i] + std::to_string(lvl(tabs[i]).level), tx[i], 0.378f, 0.52f, act ? rgb(255, 232, 136) : rgb(156, 170, 196), 0.f, 0.f);
    }
    if (ui.cb_idx < ui.cb_scroll) ui.cb_scroll = ui.cb_idx;
    else if (ui.cb_idx >= ui.cb_scroll + 12) ui.cb_scroll = ui.cb_idx - 11;
    ui.cb_scroll = std::clamp(ui.cb_scroll, 0, std::max(0, n - 12));
    for (int r = 0; r < 12; ++r) {
        int idx = ui.cb_scroll + r;
        if (idx >= n) break;
        const Json& e = cat[idx];
        auto rit = g.catch_book.find(e.get_s("id"));
        bool d = rit != g.catch_book.end() && rit->second.count > 0, sh = rit != g.catch_book.end() && rit->second.shiny > 0;
        float y = 0.318f - r * 0.056f;
        bool selr = idx == ui.cb_idx, hov = ug::mouse_in(-0.64f, y, 0.42f, 0.048f);
        ug::quad(-0.64f, y, 0.42f, 0.048f, selr ? rgba(58, 74, 110, 245) : hov ? rgba(48, 60, 88, 245) : rgba(24, 30, 46, 200));
        std::string mark = sh ? "*" : d ? "+" : ".";
        std::string label = d ? e.get_s("name") : "??? (" + zone_short(e.get_s("biome")) + ")";
        Rgba tc = selr ? (sh ? rgb(255, 242, 178) : rgb(255, 255, 255)) : d ? prof_rarity(g, e.get_s("rarity")) : rgb(106, 118, 138);
        T(" [" + mark + "] " + label, -0.64f - 0.42f * 0.47f, y, 0.72f, tc, -0.5f, 0.f);
    }
    // display board (the original's 3D studio board drawn flat; the specimen itself is 3D, below)
    const Json* selp = sel;
    bool sel_disc = false, sel_has_sh = false;
    if (selp) {
        auto it = g.catch_book.find(selp->get_s("id"));
        sel_disc = it != g.catch_book.end() && it->second.count > 0;
        sel_has_sh = it != g.catch_book.end() && it->second.shiny > 0;
    }
    bool disp_sh = sel_disc && sel_has_sh && ui.cb_shiny;
    // ui/catch_book.py _paint_plaque(trim, face, seam) per tab
    Rgba trim, face;
    if (ui.cb_tab == "fishing") trim = disp_sh ? rgb(224, 178, 66) : rgb(96, 58, 36), face = sel_disc ? rgb(146, 94, 54) : rgb(54, 58, 72);
    else if (ui.cb_tab == "mining") trim = disp_sh ? rgb(246, 198, 72) : rgb(118, 92, 64), face = sel_disc ? rgb(44, 48, 68) : rgb(34, 38, 52);
    else if (ui.cb_tab == "cooking") trim = disp_sh ? rgb(246, 198, 78) : rgb(130, 70, 44), face = sel_disc ? rgb(84, 52, 40) : rgb(46, 40, 42);
    else trim = disp_sh ? rgb(246, 206, 78) : rgb(86, 118, 76), face = sel_disc ? rgb(46, 68, 50) : rgb(36, 46, 42);
    const float bx = 0.269f, by = 0.111f, bw = 1.017f, bh = 0.578f;
    ug::quad(bx, by, bw, bh, trim);
    ug::quad(bx, by, bw - 0.10f, bh - 0.10f, face);
    for (int k = 0; k < 4; ++k)
        ug::quad(bx + (k % 2 ? 1 : -1) * (bw * 0.5f - 0.03f), by + (k / 2 ? 1 : -1) * (bh * 0.5f - 0.03f), 0.028f, 0.028f, rgb(246, 196, 72));
    ug::quad(bx, by - bh * 0.5f + 0.10f, bw * 0.42f, 0.06f, sel_disc ? rgb(246, 212, 96) : rgb(88, 96, 114));
    if (!sel) return;
    const Json& e = *sel;
    auto rit = g.catch_book.find(e.get_s("id"));
    SpecimenRecord rec = rit != g.catch_book.end() ? rit->second : SpecimenRecord{};
    bool d = rec.count > 0, has_sh = rec.shiny > 0, show_sh = has_sh && ui.cb_shiny;
    std::string tag = "spec:" + ui.cb_tab + ":" + e.get_s("id") + (!d ? "@sil" : show_sh ? "@shiny" : "");
    if (const RigDef* rig = r.rig(tag)) {
        // ui/catch_book.py update(): sway sin(t*0.65)*24 + manual spin (Right/E +, Left/Q -, 110 deg/s; RMB drag)
        float dt = GetFrameTime();
        float spin = ((IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_E)) ? 1.f : 0.f) - ((IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_Q)) ? 1.f : 0.f);
        ui.cb_yaw += spin * 110.f * dt;
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) ui.cb_yaw += GetMouseDelta().x / std::max(1, GetScreenHeight()) * 260.f;
        ui.cb_spin += dt * 0.65f;
        float yaw = std::sin(ui.cb_spin) * 24.f + ui.cb_yaw;
        float px = 0, py = -0.34f, pz = -0.44f, sc = 1.18f;
        if (ui.cb_tab == "fishing") py = 0.08f, pz = -0.24f, sc = e.get_s("body_shape") == "titan" ? 0.90f : 1.05f;
        else if (ui.cb_tab == "mining") py = -0.08f, sc = 0.66f;
        else if (ui.cb_tab == "cooking") py = -0.30f, sc = 1.05f;
        CameraState cs;
        cs.position = V3{0.f, 0.22f, -4.85f};
        cs.pitch_deg = 0;
        cs.yaw_deg = 0;
        cs.fov_h = 52.f;
        SceneLighting L;
        L.sun_dir = {0.35f, 0.75f, -0.55f};
        L.fog_near = 400.f, L.fog_far = 800.f;
        r.begin_frame(cs, L, static_cast<float>(GetTime()));
        RigAnim a;
        a.time_s = static_cast<float>(GetTime());
        r.draw_rig(*rig, ursina_local(0.72f, 0.52f, 0.f, 0, yaw, 0, 1, 1, 1) * ursina_local(px, py, pz, 0, 0, 0, sc, sc, sc), a);
        r.end_frame();
    } else {
        std::string ik = cb_icon_key(ui.cb_tab, e, show_sh);
        if (!ug::has_icon(ik)) ik = cb_icon_key(ui.cb_tab, e, false);
        ug::icon(ik, bx, by + 0.02f, 4.2f, d ? 255 : 70);
    }
    // info card
    ug::quad(0.24f, -0.32f, 1.22f, 0.21f, rgba(16, 20, 32, 236));
    std::string rl = prof_rarity_label(g, e.get_s("rarity")), bd = biome_display(g, e.get_s("biome"));
    std::string title, meta, lore = "\"" + e.get_s("lore") + "\"";
    if (ui.cb_tab == "fishing") {
        std::string pref;
        for (const auto& p : e["preferred_phases"].items()) pref += (pref.empty() ? "" : " / ") + p.s();
        if (pref.empty()) pref = "ANY TIME";
        if (d) {
            title = (show_sh ? "Shiny " + e.get_s("name") : e.get_s("name")) + (show_sh ? "  [*SHINY*]" : has_sh ? "  [SHINY UNLOCKED - Press Tab]" : "");
            meta = rl + "  |  " + bd + "  |  ACTIVE: " + pref + "  |  CAUGHT: " + std::to_string(rec.count) + " (SHINY: " + std::to_string(rec.shiny) +
                   ")  |  BEST: " + fmt1(rec.best) + " cm";
        } else {
            title = "???  (Undiscovered Fish)";
            meta = rl + "  |  HABITAT: " + bd + "  |  ACTIVE: " + pref;
            lore = "Cast your line [F] in this zone's waters to log this catch in your Catch Book.";
        }
    } else if (ui.cb_tab == "mining") {
        std::string dep = upper(e.get_s("deposit_type"));
        if (d) {
            title = e.get_s("name") + (show_sh ? "  [*PRISTINE*]" : has_sh ? "  [PRISTINE UNLOCKED - Press Tab]" : "");
            meta = rl + "  |  " + bd + "  |  DEPOSIT: " + dep + "  |  MINED: " + std::to_string(rec.count) + " (PRISTINE: " + std::to_string(rec.shiny) +
                   ")  |  BEST: " + fmt1(rec.best) + " ct";
        } else {
            title = "???  (Undiscovered Mineral)";
            meta = rl + "  |  ZONE: " + bd + "  |  NODE: " + dep;
            lore = "Mine matching ore deposits [F] in this zone to log this mineral in your Catch Book.";
        }
    } else if (ui.cb_tab == "herbalism") {
        if (d) {
            title = (show_sh ? "Shiny " + e.get_s("name") : e.get_s("name")) + (show_sh ? "  [*SHINY*]" : has_sh ? "  [SHINY UNLOCKED - Press Tab]" : "");
            meta = rl + "  |  " + bd + "  |  GATHERED: " + std::to_string(rec.count) + " (SHINY: " + std::to_string(rec.shiny) + ")  |  BEST: " +
                   fmt1(rec.best) + " g";
        } else {
            title = "???  (Undiscovered Herb)";
            meta = rl + "  |  ZONE: " + bd;
            lore = "Gather matching herbs [F] in this zone to log this herb in your Catch Book.";
        }
    } else {
        std::string recipe;
        for (const auto& ing : e["ingredients"].items()) {
            std::string sid = ing[0].s(), nm = sid;
            for (const char* k : {"fish", "herbs"})
                for (const auto& s : g.professions_json[k].items())
                    if (s.get_s("id") == sid) nm = s.get_s("name");
            recipe += (recipe.empty() ? "" : " + ") + std::to_string(ing[1].i(1)) + "x " + nm;
        }
        if (d) {
            int hp = show_sh ? e.get_i("masterwork_hp") : e.get_i("heal_hp");
            title = e.get_s("name") + (show_sh ? "  [*MASTERWORK*]" : has_sh ? "  [MASTERWORK UNLOCKED - Press Tab]" : "");
            meta = rl + "  |  HEALS: " + std::to_string(hp) + " HP  |  COOKED: " + std::to_string(rec.count) + "  |  RECIPE: " + recipe;
        } else {
            title = "???  (Undiscovered Dish)";
            meta = rl + "  |  RECIPE: ???";
            lore = "Combine fish and herbs at a campfire [F] to discover this dish.";
        }
    }
    T(title, -0.34f, -0.235f, 1.08f, d ? prof_rarity(g, e.get_s("rarity")) : rgb(255, 255, 255));
    T(meta, -0.34f, -0.285f, 0.76f, rgb(206, 218, 236));
    auto ll = ug::wrap_words(clean_text(lore), 110);
    for (size_t i = 0; i < ll.size() && i < 2; ++i) ug::text(ll[i], -0.34f, -0.335f - i * ug::line_height(0.74f), 0.74f, rgb(166, 180, 204));
    ug::quad(0, -0.468f, 2.0f, 0.064f, rgba(14, 18, 28, 240));
    ug::text("[1/2/3/4] Fish/Mine/Herb/Cook  |  [Up/Down or Click] Browse  |  [Left/Right or RMB] Spin 3D  |  [Tab] Shiny/Masterwork  |  [C / Esc] Back",
             -0.86f, -0.455f, 0.72f, rgb(176, 188, 206));
}

bool Ui::catch_book_click(Game& g) {
    const char* tabs[4] = {"fishing", "mining", "herbalism", "cooking"};
    const float tx[4] = {-0.822f, -0.710f, -0.598f, -0.486f};
    for (int i = 0; i < 4; ++i)
        if (ug::mouse_in(tx[i], 0.378f, 0.108f, 0.046f)) {
            cb_tab = tabs[i];
            cb_idx = cb_scroll = 0;
            cb_shiny = false;
            return true;
        }
    int n = static_cast<int>(cb_catalog(g, cb_tab).size());
    for (int r = 0; r < 12; ++r)
        if (cb_scroll + r < n && ug::mouse_in(-0.64f, 0.318f - r * 0.056f, 0.42f, 0.048f)) {
            cb_idx = cb_scroll + r;
            return true;
        }
    return true;
}

// =========================================================================== maps
namespace {
std::string phase_of(float h) {
    if (h >= 5.5f && h < 8.5f) return "DAWN";
    if (h >= 8.5f && h < 16.f) return "DAY";
    if (h >= 16.f && h < 19.3f) return "SUNSET";
    return "NIGHT";
}
std::string clock_of(float h) {
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", static_cast<int>(h) % 24, static_cast<int>((h - static_cast<int>(h)) * 60.f) % 60);
    return b;
}
std::string heading8(float facing) {
    static const char* d[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    int i = static_cast<int>(std::lround(std::fmod(std::fmod(facing, 360.f) + 360.f, 360.f) / 45.f)) % 8;
    return d[i];
}
std::string status_line(const Game& g) {
    char b[96];
    std::snprintf(b, sizeof b, "%s %s %s %d FPS %s (%d, %d, %d)", clock_of(g.day_time).c_str(), phase_of(g.day_time).c_str(), MID, GetFPS(), MID,
                  static_cast<int>(std::lround(g.player.x)), static_cast<int>(std::lround(g.player.y)), static_cast<int>(std::lround(g.player.z)));
    return b;
}
struct BiomeMarker {
    const char* key;
    const char* name;
    Rgba col;
    float w, h;
};
const BiomeMarker kMarkers[13] = {
    {"MESA", "RED-ROCK MESA", rgb(224, 118, 76), 0.11f, 0.10f},         {"DWARVEN", "DWARVEN MTNS", rgb(154, 160, 174), 0.16f, 0.14f},
    {"PRAIRIE", "GOLDEN PRAIRIE", rgb(226, 202, 92), 0.12f, 0.10f},     {"VALLEY", "EMERALD VALLEY", rgb(74, 186, 108), 0.12f, 0.10f},
    {"ALPINE", "ALPINE PEAKS", rgb(168, 218, 252), 0.12f, 0.10f},       {"TAIGA", "BOREAL TAIGA", rgb(132, 198, 212), 0.12f, 0.10f},
    {"FEN", "LANTERN FEN", rgb(86, 164, 108), 0.12f, 0.10f},            {"BADLANDS", "PETRIFIED BADLANDS", rgb(206, 184, 146), 0.12f, 0.10f},
    {"COAST", "CORAL COVE", rgb(84, 212, 218), 0.12f, 0.10f},           {"HOLLOW", "MUSHROOM HOLLOW", rgb(186, 128, 242), 0.12f, 0.10f},
    {"CALDERA", "OBSIDIAN CALDERA", rgb(238, 108, 62), 0.12f, 0.10f},   {"DARK_FOREST", "DARK FOREST", rgb(46, 138, 62), 0.24f, 0.08f},
    {"CROWNWATCH", "CROWNWATCH", rgb(148, 166, 194), 0.14f, 0.08f}};
}  // namespace

static void draw_tomb_map(Ui&, Game& g) {
    ug::quad(0, 0, ug::aspect() + 0.1f, 1.1f, rgb(64, 64, 64));
    ug::quad(0, 0, 1.36f, 0.80f, rgba(14, 16, 26, 244));
    const TombDungeonLayout* t = g.tomb();
    ug::text(std::string(t ? upper(clean_text(t->display_name)) : "TOMB") + " " + EMDASH + " DUNGEON MAP", -0.64f, 0.365f, 0.86f, rgb(252, 220, 128));
    ug::text(status_line(g), 0.64f, 0.365f, 0.80f, rgb(236, 242, 252), 0.5f, 0.5f);
    if (!t || t->rooms.empty()) return;
    int minx = 1 << 20, maxx = -(1 << 20), minz = 1 << 20, maxz = -(1 << 20);
    for (const auto& r : t->rooms) {
        minx = std::min(minx, r.gx), maxx = std::max(maxx, r.gx);
        minz = std::min(minz, r.gz), maxz = std::max(maxz, r.gz);
    }
    float cell = std::min(1.1f / std::max(1, maxx - minx + 1), 0.56f / std::max(1, maxz - minz + 1));
    cell = std::min(cell, 0.09f);
    auto pos = [&](const TombRoom& r, float& x, float& y) {
        x = (r.gx - (minx + maxx) * 0.5f) * cell;
        y = -0.02f + (r.gz - (minz + maxz) * 0.5f) * cell;
    };
    for (const auto& r : t->rooms)
        for (const auto& d : r.doors) {
            if (d.second < 0 || d.second >= static_cast<int>(t->rooms.size())) continue;
            float x0, y0, x1, y1;
            pos(r, x0, y0);
            pos(t->rooms[static_cast<size_t>(d.second)], x1, y1);
            ug::quad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, std::max(0.006f, std::fabs(x1 - x0)), std::max(0.006f, std::fabs(y1 - y0)), rgb(86, 96, 120));
        }
    for (const auto& r : t->rooms) {
        float x, y;
        pos(r, x, y);
        bool cur = r.id == g.tomb_room();
        ug::quad(x, y, cell * 0.62f, cell * 0.62f, cur ? rgb(252, 206, 76) : g.tomb_room_solved(r.id) ? rgb(90, 150, 110) : rgb(60, 70, 96));
    }
    ug::text("[YELLOW] You   [GREEN] Cleared   [M] Close   [Esc] Close", -0.64f, -0.352f, 0.66f, rgb(220, 226, 236));
}

void draw_full_map(Ui& ui, Game& g) {
    if (g.zone_kind() == ZoneKind::Tomb) {
        draw_tomb_map(ui, g);
        return;
    }
    ug::quad(0, 0, ug::aspect() + 0.1f, 1.1f, rgb(64, 64, 64));
    ug::quad(0, 0, 1.36f, 0.80f, rgba(14, 16, 26, 244));
    ug::text(std::string("MESA-ADVENTURE ") + EMDASH + " OVERWORLD MAP", -0.64f, 0.365f, 0.86f, rgb(252, 220, 128));
    ug::text(status_line(g), 0.64f, 0.365f, 0.80f, rgb(236, 242, 252), 0.5f, 0.5f);
    char pb[128];
    std::snprintf(pb, sizeof pb, "CURRENT POSITION: XYZ (%+.1f, %+.1f, %+.1f) %s", g.player.x, g.player.y, g.player.z, heading8(g.player.facing_deg).c_str());
    ug::text(pb, -0.64f, 0.315f, 0.68f, rgb(196, 226, 250));
    const float mw = 0.62f, mh = 0.56f, cx = 0.f, cy = -0.015f, WB = g.overworld.world_bound;
    ug::quad(cx, cy, mw, mh, rgba(24, 28, 40, 250));
    ug::quad(cx, cy, 0.0025f, mh * 0.94f, rgba(66, 78, 98, 160));
    ug::quad(cx, cy, mw * 0.94f, 0.0025f, rgba(66, 78, 98, 160));
    auto w2m = [&](float wx, float wz, float& mx, float& my) {
        mx = cx + (wx / WB) * (mw * 0.46f);
        my = cy + (wz / WB) * (mh * 0.46f);
    };
    for (const auto& m : kMarkers)
        for (const auto& c : ui.map_centers)
            if (c.first == m.key) {
                float mx, my;
                w2m(c.second.first, c.second.second, mx, my);
                ug::quad(mx, my, m.w, m.h, rgba(m.col.r, m.col.g, m.col.b, 62));
                ug::text(m.name, mx, my - m.h * 0.36f, 0.40f, m.col, 0.f, 0.f);
            }
    for (const auto& lm : g.overworld.landmarks) {
        float lx, ly;
        w2m(lm.x, lm.z, lx, ly);
        bool tomb = lm.id == "sun_tomb";
        ug::quad(lx, ly, tomb ? 0.015f : 0.010f, tomb ? 0.015f : 0.010f, tomb ? rgb(255, 164, 58) : rgb(106, 224, 246));
    }
    float tx, ty;
    w2m(ui.tomb_ext_x, ui.tomb_ext_z, tx, ty);
    ug::text("TOMB", tx + 0.036f, ty + 0.012f, 0.46f, rgb(255, 188, 86), 0.f, 0.f);
    for (const auto& c : g.camps) {
        float x, y;
        w2m(c.x, c.z, x, y);
        ug::quad(x, y, 0.012f, 0.012f, rgb(96, 232, 128));
    }
    float px, py;
    w2m(g.player.x, g.player.z, px, py);
    ug::arrow(px, py, 0.034f, g.player.facing_deg, rgb(255, 222, 64));
    ug::text("YOU", px, py + 0.024f, 0.50f, rgb(255, 232, 132), 0.f, 0.f);
    ug::text("[YELLOW ARROW] You + Heading   [ORANGE] Sunken Sun Tomb   [GREEN] Player Camps   [CYAN] Landmarks   [M] Minimap   [Esc] Close", -0.64f,
             -0.352f, 0.66f, rgb(220, 226, 236));
}

void draw_minimap(Ui& ui, Game& g) {
    const float cx = -0.695f, cy = 0.295f, sz = 0.260f, R = 38.f, WB = g.overworld.world_bound, my0 = cy - 0.018f;
    ug::quad(cx, cy, 0.358f, 0.376f, rgba(14, 17, 26, 232));
    ug::quad(cx, my0, sz + 0.012f, sz + 0.012f, rgba(186, 152, 92, 220));
    if (ui.minimap_ready) {
        float span = (2.f * R) / (2.f * WB);
        float pu = (g.player.x + WB) / (2.f * WB), pv = (g.player.z + WB) / (2.f * WB);
        Rectangle src{(pu - span * 0.5f) * 256.f, (1.f - pv - span * 0.5f) * 256.f, span * 256.f, span * 256.f};
        Rectangle dst{ug::sx(cx - sz * 0.5f), ug::sy(my0 + sz * 0.5f), ug::upx(sz), ug::upx(sz)};
        DrawTexturePro(ui.minimap_tex, src, dst, {0, 0}, 0.f, WHITE);
    } else {
        ug::quad(cx, my0, sz, sz, rgb(70, 110, 80));
    }
    auto blip = [&](float wx, float wz, float s, Rgba c) {
        float dx = wx - g.player.x, dz = wz - g.player.z;
        if (std::fabs(dx) > R || std::fabs(dz) > R) return;
        ug::quad(cx + dx / R * sz * 0.5f, my0 + dz / R * sz * 0.5f, s, s, c);
    };
    for (const auto& lm : g.overworld.landmarks) blip(lm.x, lm.z, lm.id == "sun_tomb" ? 0.012f : 0.009f, lm.id == "sun_tomb" ? rgb(255, 164, 58) : rgb(106, 224, 246));
    for (const auto& c : g.camps) blip(c.x, c.z, 0.010f, rgb(96, 232, 128));
    for (const auto& o : g.ores)
        if (o.depleted_timer <= 0) blip(o.x, o.z, 0.007f, rgb(238, 204, 118));
    for (const auto& m : g.monsters)
        if (m.alive() && !m.is_player_ally && m.def->ai != AiKind::Static)
            blip(m.x, m.z, 0.008f, m.engaged || m.temperament == "aggressive" ? rgb(236, 72, 64) : rgb(240, 214, 90));
    ug::arrow(cx, my0, 0.026f, g.player.facing_deg, rgb(255, 222, 64));
    float rim = sz * 0.435f;
    const std::pair<const char*, std::pair<float, float>> dirs[4] = {{"N", {0, rim}}, {"S", {0, -rim}}, {"E", {rim, 0}}, {"W", {-rim, 0}}};
    for (const auto& d : dirs) {
        float x = cx + d.second.first, y = my0 + d.second.second;
        Rgba c = d.first[0] == 'N' ? rgb(255, 118, 86) : rgb(242, 246, 255);
        ug::text(d.first, x + 0.0022f, y - 0.0022f, 0.68f, rgba(10, 12, 18, 235), 0.f, 0.f);
        ug::text(d.first, x, y, 0.68f, c, 0.f, 0.f);
        ug::text(d.first, x + 0.0014f, y, 0.68f, c, 0.f, 0.f);
    }
    std::string b = g.overworld.biome_at(g.player.x, g.player.z);
    ug::text(biome_display(g, b), cx, cy + 0.169f, 0.58f, rgb(246, 222, 146), 0.f, 0.f);
    ug::text(status_line(g), cx, cy + 0.141f, 0.54f, rgb(214, 232, 250), 0.f, 0.f);
    ug::text("[M] Hide", cx - 0.088f, cy - 0.168f, 0.48f, rgb(174, 188, 208), 0.f, 0.f);
    ug::padlock(cx + 0.152f, cy - 0.168f, true, 0.028f);
}

// =========================================================================== mercenary pack (O)
void draw_merc_inventory(Ui& ui, Game& g) {
    const Monster* m = nullptr;
    for (const auto& x : g.monsters)
        if (x.is_player_ally && x.alive()) m = &x;
    if (!m) {
        ui.merc_inv = false;
        return;
    }
    const float x = -0.44f, y = 0.10f, w = 0.46f, h = 0.40f;
    ug::quad(x, y, w + 0.014f, h + 0.014f, rgba(168, 132, 76, 236));
    ug::quad(x, y, w, h, rgba(18, 20, 28, 246));
    T(upper(m->def->name) + "  (Lv." + std::to_string(m->level) + ")", x - w * 0.5f + 0.03f, y + h * 0.5f - 0.03f, 0.80f, rgb(252, 220, 128));
    ug::close_x(x + w * 0.5f - 0.03f, y + h * 0.5f - 0.04f, 0.026f);
    float f = clampf(static_cast<float>(m->hp) / std::max(1, m->max_hp()), 0.f, 1.f);
    ug::quad(x, y + 0.08f, 0.40f, 0.028f, rgba(58, 18, 20, 240));
    ug::quad(x - 0.20f + 0.20f * f, y + 0.08f, 0.40f * f, 0.028f, rgb(198, 38, 42));
    ug::text(std::to_string(m->hp) + " / " + std::to_string(m->max_hp()) + " HP", x, y + 0.08f, 0.62f, rgb(252, 246, 242), 0.f, 0.f);
    ug::text("Your sworn mercenary follows you into every zone.", x, y + 0.01f, 0.52f, rgb(186, 198, 218), 0.f, 0.f);
    ug::text("[O] Close", x, y - h * 0.5f + 0.04f, 0.52f, rgb(150, 164, 190), 0.f, 0.f);
}

}  // namespace mesa
