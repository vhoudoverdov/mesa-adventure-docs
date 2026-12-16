// Key-driven actions of main.py handle_input that are pure game state (sheath, wave, camp, sky presets, ...) and the
// slot-based campfire cooking of ui/cooking_ui.py + assets/professions/cooking.py.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game.hpp"

namespace mesa {

namespace {
const float kTimePresets[4] = {6.8f, 11.8f, 17.5f, 22.2f};
const char* kTimePresetNames[4] = {"Golden Dawn", "High Noon", "Mesa Sunset", "Starlit Night"};
const float kTimeSpeeds[3] = {0.015f, 0.15f, 0.f};
const char* kTimeSpeedNames[3] = {"LIVE", "BRISK", "PAUSED"};
const char* kWaveReplies[] = {"o/", "hey!!", "what's up!", "happy exploring!", "tight lines!", "safe trails! o/",
                              "yo! good to see another adventurer!"};

std::string clock_str(float h) {
    char b[16];
    int hh = static_cast<int>(h) % 24, mm = static_cast<int>((h - static_cast<int>(h)) * 60.f) % 60;
    std::snprintf(b, sizeof b, "%02d:%02d", hh, mm);
    return b;
}

std::string title_case_first_word(const std::string& s) {
    std::string w = s.substr(0, s.find(' '));
    for (size_t i = 0; i < w.size(); ++i) w[i] = static_cast<char>(i == 0 ? std::toupper(static_cast<unsigned char>(w[i]))
                                                                          : std::tolower(static_cast<unsigned char>(w[i])));
    return w;
}

// "ing_<species>[_shiny]" -> species id, else ""
std::string species_of(const std::string& item_id) {
    if (item_id.rfind("ing_", 0) != 0) return "";
    std::string s = item_id.substr(4);
    if (s.size() > 6 && s.compare(s.size() - 6, 6, "_shiny") == 0) s = s.substr(0, s.size() - 6);
    return s;
}
}  // namespace

bool Game::has_weapon_equipped() const { return inventory.get_equipped("weapon") != nullptr; }

std::string Game::biome_short() const {
    if (zone_kind_ == ZoneKind::Tomb) return "Tomb";
    if (zone_kind_ == ZoneKind::Interior) return "Crownwatch";
    std::string b = overworld.biome_at(player.x, player.z);
    auto it = overworld.biome_names.find(b);
    return title_case_first_word(it != overworld.biome_names.end() ? it->second : b);
}

bool Game::toggle_sheath() {
    if (!has_weapon_equipped()) {
        weapon_drawn = false;
        toast("No weapon equipped.", 1.6f);
        return false;
    }
    weapon_drawn = !weapon_drawn;
    toast(weapon_drawn ? "Weapon Drawn" : "Weapon Sheathed", 1.6f);
    return weapon_drawn;
}

bool Game::use_item_charge(int bag_idx) {
    ItemPtr it = inventory.get_slot(bag_idx);
    if (!it || it->max_charges <= 0 || it->spell_id.empty()) return false;
    if (it->charges <= 0) {
        toast(it->name + " is out of charges. Recharge it at the Magic Weapons Merchant.", 2.6f);
        return false;
    }
    const SpellDef* s = spells.get(it->spell_id);
    if (!s || ko || cast_cooldown > 0) return false;
    if (player_cast_spell(*s, it->name, it.get())) {
        cast_cooldown = 0.9f;
        return true;
    }
    return false;
}

void Game::wave() {
    if (effects.is_stopped()) {
        toast("Frozen in time by Archmage's Stop!", 2.0f);
        return;
    }
    if (zone_kind_ == ZoneKind::Tomb) {
        toast("Your echo rings softly through the ancient sandstone hall...", 2.2f);
        return;
    }
    dialogue("You", biome_short(), "waves! o/", {124, 242, 184});
    int replied = 0;
    for (auto& w : wanderers) {
        if (std::hypot(w.x - player.x, w.z - player.z) >= 14.f) continue;
        w.facing = std::atan2(player.x - w.x, player.z - w.z) * kRad2Deg;
        if (replied < 2) {
            w.chat = kWaveReplies[rng.randint(0, 6)];
            w.chat_until = time_s + 3.8f;
            dialogue(w.name, biome_short(), w.chat, {196, 226, 255});
            ++replied;
        }
    }
    if (gather.kind.empty() && fishing.phase == FishingState::Idle && player.grounded) {
        player.active_emote = "wave";
        player.emote_timer = 0;
    }
    toast("You waved to nearby explorers!", 2.2f);
}

bool Game::try_pitch_camp() {
    if (effects.is_stopped()) {
        toast("Frozen in time by Archmage's Stop!", 2.0f);
        return false;
    }
    if (zone_kind_ == ZoneKind::Tomb) {
        toast("Can't pitch a camp inside the Sunken Sun Tomb!", 2.4f);
        return false;
    }
    if (zone_kind_ == ZoneKind::Interior) {
        std::string z = zone_display();
        if (zone_id_.find("tavern") != std::string::npos) toast("No need to pitch a tent \xE2\x80\x94 there are warm beds upstairs!", 2.4f);
        else if (zone_id_.find("library") != std::string::npos) toast("No need to pitch a tent inside Crownwatch Library!", 2.4f);
        else toast("Can't pitch a camp inside " + z + "!", 2.4f);
        return false;
    }
    if (!gather.kind.empty() || fishing.phase != FishingState::Idle) {
        toast("Finish your current activity before pitching camp!", 2.2f);
        return false;
    }
    int nearest = -1;
    float nd = 4.4f;
    for (size_t i = 0; i < camps.size(); ++i) {
        float d = std::hypot(player.x - camps[i].x, player.z - camps[i].z);
        if (d < nd) {
            nd = d;
            nearest = static_cast<int>(i);
        }
    }
    if (nearest >= 0) {
        camps.erase(camps.begin() + nearest);
        toast("Campfire dissipated and camp packed up.", 2.6f);
        return true;
    }
    float rad = player.facing_deg * kDeg2Rad;
    float cx = player.x + std::sin(rad) * 2.85f, cz = player.z + std::cos(rad) * 2.85f;
    const float R = 1.65f, B = overworld.world_bound;
    if (std::fabs(cx) > B - 4.f || std::fabs(cz) > B - 4.f) {
        toast("Too close to the world edge to pitch camp.", 2.6f);
        return false;
    }
    const float pts[5][2] = {{cx, cz}, {cx + R, cz}, {cx - R, cz}, {cx, cz + R}, {cx, cz - R}};
    float lo = 1e9f, hi = -1e9f, cy = 0;
    for (int k = 0; k < 5; ++k) {
        float ty = overworld.terrain.height(pts[k][0], pts[k][1]), wy = overworld.terrain.water(pts[k][0], pts[k][1]);
        GroundSample g = overworld.sample_ground(pts[k][0], pts[k][1], ty + 0.5f);
        if (g.y > ty + 0.3f) {
            toast("Can't pitch camp on a bridge or dock!", 2.6f);
            return false;
        }
        if (ty < wy + 0.08f) {
            toast("Can't pitch camp on water!", 2.6f);
            return false;
        }
        if (k == 0) cy = ty;
        lo = std::min(lo, ty);
        hi = std::max(hi, ty);
    }
    if (hi - lo > 1.25f) {
        toast("Ground is too steep here\xE2\x80\x94" "find a flatter patch for camp!", 2.6f);
        return false;
    }
    for (const auto& c : overworld.circles)
        if (std::hypot(cx - c.x, cz - c.z) < c.r + R) {
            toast("Too close to an object or another camp!", 2.6f);
            return false;
        }
    for (const auto& c : camps)
        if (std::hypot(cx - c.x, cz - c.z) < 1.0f + R) {
            toast("Too close to an object or another camp!", 2.6f);
            return false;
        }
    for (const auto& w : wanderers)
        if (std::hypot(cx - w.x, cz - w.z) < R + 0.65f) {
            toast("Too close to another explorer to pitch camp!", 2.6f);
            return false;
        }
    if (std::hypot(cx - player.x, cz - player.z) < R + 0.65f) {
        toast("Too close to another explorer to pitch camp!", 2.6f);
        return false;
    }
    camps.push_back({cx, cy, cz, std::fmod(player.facing_deg + 180.f, 360.f)});
    toast("Explorer Camp pitched!", 2.8f);
    return true;
}

void Game::set_time_preset() {
    int next = 0;
    for (int i = 0; i < 4; ++i)
        if (kTimePresets[i] > day_time + 0.4f) {
            next = i;
            break;
        }
    day_time = kTimePresets[next];
    time_preset_idx = next;
    toast(std::string("Sky: ") + kTimePresetNames[next] + " (" + clock_str(day_time) + ")");
}

void Game::cycle_time_speed() {
    int idx = 0;
    for (int i = 0; i < 3; ++i)
        if (std::fabs(kTimeSpeeds[i] - time_speed) < 1e-6f) idx = i;
    idx = (idx + 1) % 3;
    time_speed = kTimeSpeeds[idx];
    toast(std::string("Day/Night Cycle: ") + kTimeSpeedNames[idx]);
}

void Game::toggle_enemy_bars() {
    show_enemy_bars = !show_enemy_bars;
    toast(std::string("Enemy Health Bars: ") + (show_enemy_bars ? "ON" : "OFF"), 2.0f);
}

void Game::reframe_camera() {
    camera.reframe(player, world());
    toast("Camera re-framed", 1.2f);
}

// ======================================================================= campfire cooking
void Game::open_cooking() {
    cooking.open = true;
    cooking.slots.assign(5, InventoryItem{});
    cooking_result.clear();
}

void Game::close_cooking() {
    for (auto& s : cooking.slots)
        if (!s.item_id.empty() && s.quantity > 0) inventory.add_item(s);
    cooking.slots.assign(5, InventoryItem{});
    cooking.open = false;
}

bool Game::cooking_add_from_slot(int bag_idx) {
    ItemPtr it = inventory.get_slot(bag_idx);
    if (!it) return false;
    if (species_of(it->item_id).empty()) {
        toast("Only fish and herbs can be cooked.");
        return false;
    }
    if (cooking.slots.size() < 5) cooking.slots.resize(5);
    int target = -1;
    for (int i = 0; i < 5; ++i)
        if (cooking.slots[static_cast<size_t>(i)].item_id == it->item_id) target = i;
    if (target < 0)
        for (int i = 0; i < 5 && target < 0; ++i)
            if (cooking.slots[static_cast<size_t>(i)].item_id.empty()) target = i;
    if (target < 0) {
        toast("All five cooking slots are full.");
        return false;
    }
    InventoryItem& placed = cooking.slots[static_cast<size_t>(target)];
    if (!placed.item_id.empty() && placed.quantity >= 99) return false;
    InventoryItem one = *it;
    one.quantity = 1;
    one.equipped = false;
    if (it->quantity > 1) --it->quantity;
    else inventory.active_bag().remove(bag_idx);
    if (placed.item_id.empty()) placed = one;
    else ++placed.quantity;
    return true;
}

void Game::cooking_remove(int slot, bool all_units) {
    if (slot < 0 || slot >= static_cast<int>(cooking.slots.size())) return;
    InventoryItem& s = cooking.slots[static_cast<size_t>(slot)];
    if (s.item_id.empty()) return;
    int amount = all_units ? s.quantity : 1;
    InventoryItem back = s;
    back.quantity = amount;
    inventory.add_item(back);
    s.quantity -= amount;
    if (s.quantity <= 0) s = InventoryItem{};
}

std::map<std::string, int> Game::cooking_contents() const {
    std::map<std::string, int> out;
    for (const auto& s : cooking.slots) {
        std::string sp = species_of(s.item_id);
        if (!sp.empty()) out[sp] += s.quantity;
    }
    return out;
}

const Game::Recipe* Game::match_recipe(const std::map<std::string, int>& contents, int* portions) const {
    if (contents.size() < 2 || contents.size() > 5) return nullptr;
    for (const auto& r : recipes_) {
        if (r.ingredients.size() != contents.size()) continue;
        int k = 0;
        bool ok = true;
        for (const auto& [ing, need] : r.ingredients) {
            auto it = contents.find(ing.substr(4));
            if (it == contents.end() || need <= 0 || it->second % need != 0) {
                ok = false;
                break;
            }
            int ratio = it->second / need;
            if (k == 0) k = ratio;
            else if (k != ratio) {
                ok = false;
                break;
            }
        }
        if (ok && k > 0) {
            if (portions) *portions = k;
            return &r;
        }
    }
    return nullptr;
}

float Game::cook_success_chance(int level, const Recipe& r) { return std::max(0.45f, std::min(0.97f, 0.70f + 0.04f * (level - r.min_level))); }

float Game::masterwork_chance(int level, const Recipe& r) {
    if (level < r.min_level) return 0.f;
    return std::min(0.80f, 0.08f * (level - r.min_level + 1));
}

Game::CookPreview Game::cooking_preview() const {
    CookPreview p;
    auto contents = cooking_contents();
    auto pit = professions.find("cooking");
    int lv = pit != professions.end() ? pit->second.level : 1;
    if (contents.empty()) {
        p.status = "Add ingredients to begin";
        return p;
    }
    int k = 0;
    const Recipe* r = match_recipe(contents, &k);
    if (!r) {
        p.unknown = contents.size() > 1;
        p.status = p.unknown ? "Unknown recipe - cooking it will ruin the food" : "Add another ingredient";
        return p;
    }
    p.recipe = r;
    p.portions = k;
    p.known = known_dishes.count(r->dish_id) > 0;
    p.status = (p.known ? "Recipe: " + r->name : std::string("Recipe: ??? (new dish)")) + (k > 1 ? "  x" + std::to_string(k) : "");
    char b[128];
    std::snprintf(b, sizeof b, "Success %.0f%%   Masterwork %.0f%%   (Masterwork needs Lv.%d)", cook_success_chance(lv, *r) * 100.0,
                  masterwork_chance(lv, *r) * 100.0, r->min_level);
    p.chance = b;
    return p;
}

bool Game::cook_slots() {
    auto contents = cooking_contents();
    if (contents.empty()) {
        cooking_result = "Place some fish and herbs first.";
        return false;
    }
    auto& prof = professions["cooking"];
    int k = 0;
    const Recipe* r = match_recipe(contents, &k);
    cooking.slots.assign(5, InventoryItem{});  // ingredients are consumed no matter the outcome
    bool leveled = false;
    if (!r) {
        leveled = prof.add_xp(3);
        cooking_result = "That combination makes an inedible mess - ingredients ruined.";
    } else {
        int lv0 = prof.level;
        float sc = cook_success_chance(lv0, *r), mc = masterwork_chance(lv0, *r);
        int base_xp = professions_json["rarity_xp"].get_i(r->rarity, 12);
        int normal = 0, mw = 0, failed = 0, xp = 0;
        for (int i = 0; i < k; ++i) {
            if (rng.random() >= sc) {
                ++failed;
                xp += 4;
                continue;
            }
            bool is_mw = rng.random() < mc;
            if (!known_dishes.count(r->dish_id)) {
                known_dishes.insert(r->dish_id);
                xp += 10;
            }
            auto& rec = catch_book[r->dish_id];
            ++rec.count;
            rec.shiny += is_mw;
            rec.best = std::max(rec.best, static_cast<float>(is_mw ? r->masterwork_hp : r->heal_hp));
            if (is_mw) {
                ++mw;
                xp += base_xp + base_xp / 2;
            } else {
                ++normal;
                xp += base_xp;
            }
        }
        int lost = 0;
        if (normal > 0 && items.get(r->item_id) && !inventory.add_item(items.make_base(r->item_id, normal))) lost += normal;
        if (mw > 0) {
            std::string mid = items.get(r->masterwork_item_id) ? r->masterwork_item_id : r->item_id;
            if (items.get(mid) && !inventory.add_item(items.make_base(mid, mw))) lost += mw;
        }
        std::vector<std::string> parts;
        if (normal) parts.push_back(std::to_string(normal) + "x " + r->name);
        if (mw) parts.push_back(std::to_string(mw) + "x " + r->masterwork_name + "!");
        if (failed) parts.push_back(std::to_string(failed) + " burnt");
        std::string joined;
        for (size_t i = 0; i < parts.size(); ++i) joined += (i ? ", " : "") + parts[i];
        cooking_result = "Cooked: " + joined + "  (+" + std::to_string(xp) + " XP)";
        if (lost) cooking_result += "  [" + std::to_string(lost) + " lost - pack full]";
        leveled = prof.add_xp(xp);
    }
    if (leveled) cooking_result += "  LEVEL UP! Cooking Lv." + std::to_string(prof.level);
    toast(cooking_result, 2.4f);
    return r != nullptr;
}

}  // namespace mesa
