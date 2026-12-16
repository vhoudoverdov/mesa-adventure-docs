// Engine-free game orchestrator: the C++ counterpart of main.py's per-frame loop + CombatController + zone
// manager + professions + vendors + persistence. Everything here is deterministic given an InputFrame stream and
// a seed, has zero raylib dependencies, and is exercised headlessly by tests/test_core.cpp.
#pragma once
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "items.hpp"
#include "monsters.hpp"
#include "player.hpp"
#include "rules.hpp"
#include "spells.hpp"
#include "world.hpp"

namespace mesa {

struct InputFrame {
    float move_fwd = 0, move_right = 0;
    bool sprint = false, jump = false;
    bool attack = false;       // left click / J (pressed this frame)
    bool attack_held = false;  // held: auto-repeat swings
    bool cast = false;         // right click / K: staff spell or item right-click spell
    bool interact = false;     // F
    bool shield = false;       // hold Shift+Right / L to raise an equipped shield
    float yaw_in = 0, pitch_in = 0, mouse_dx = 0, mouse_dy = 0, zoom_factor = 1;
    bool mouse_orbit = false;
    std::string emote;         // "sit" | "wave" | "bow" | "dance" | "cheer"
    bool respawn = false;
    bool reel = false;         // Space while fishing / mining (strike)
};

// Chat log entry (assets/npcs/mmo_sim.py ChatMessage): `channel` is "general" | "dialogue" | "combat";
// system notices are general + is_system and only show on the "All" tab.
struct LogLine {
    std::string text;
    Rgb color{230, 230, 230};
    float t = 0;
    std::string channel = "general", sender, biome;
    bool is_system = true;
};
struct PlayerCamp {  // explorer camp pitched with [B] (main.py try_pitch_camp)
    float x = 0, y = 0, z = 0, yaw = 0;
};
struct FloatText {
    std::string text;
    V3 pos;
    Rgb color;
    float age = 0, life = 1.2f;
};
struct ItemDrop {
    InventoryItem item;
    V3 pos, vel;
    float age = 0;
    bool settled = false;
};
struct CoinDrop {
    long long copper = 0;
    V3 pos, vel;
    float age = 0;
};
struct HerbNodeState {
    std::string id, herb_id, biome, label;
    float x, y, z, scale, rot;
    bool depleted = false;
    float respawn_timer = 0, respawn_duration = 35;
};
struct OreNodeState {
    std::string id, type, biome, label;
    float x, y, z, scale, rot;
    float depleted_timer = 0;
};
struct NpcState {
    std::string id, name, title, role, shop_id, zone, rig;
    float x, y, z, facing;
    std::vector<std::string> lines;
    int line_idx = 0;
    long long purse = 0;
    std::string chat;
    float chat_until = 0;
};
struct WandererState {  // MMO-sim "simulated players" strolling the overworld (assets/npcs/mmo_sim.py)
    std::string name, rig, cls;
    float x, y, z, facing, tx, tz, speed, walk_phase = 0, speed_ratio = 0, wait = 0;
    std::string chat;
    float chat_until = 0;
};
struct FishingState {
    enum Phase { Idle, Waiting, Bite, Reeling } phase = Idle;
    float timer = 0, window = 1.1f;
    V3 bobber;
};
struct GatherAnim {
    std::string kind;  // "mine" | "herb"
    float timer = 0, duration = 0;
    std::string node_id;
};
struct ProfessionProgress {
    std::string name;
    int level = 1, xp = 0, total = 0, shiny = 0;
    int next_level_xp() const { return 90 + (level - 1) * 65 + (level - 1) * (level - 1) * 20; }
    bool add_xp(int amount);
};
struct SpecimenRecord {
    int count = 0, shiny = 0;
    float best = 0;
};
struct ShopEntry {
    InventoryItem item;
    int price = 0;
};

enum class ZoneKind { Overworld, Interior, Tomb };

class Game {
public:
    bool load(const std::string& data_dir, const std::string& art_meta_path, std::string* err);
    void new_game(uint64_t seed = 1);
    void update(float dt, const InputFrame& in);

    // ---- zones
    void enter_overworld(float x, float z, float facing);
    void enter_interior(const std::string& name, float ret_x, float ret_z, float ret_facing);
    void enter_tomb(const std::string& theme, float ret_x, float ret_z, float ret_facing, int variant = -1);
    void enter_tomb_room(int room_id, const std::string& entry_dir);
    bool fast_travel(const std::string& key);
    const IWorld& world() const;
    ZoneKind zone_kind() const { return zone_kind_; }
    const std::string& zone_id() const { return zone_id_; }
    std::string zone_display() const;
    const TombDungeonLayout* tomb() const { return tomb_layout_; }
    int tomb_room() const { return tomb_room_; }
    bool tomb_room_solved(int room) const;
    bool tomb_door_blocked(const std::string& dir) const;

    // ---- inventory / vendors / crafting
    void use_slot(int idx);        // equip / consume (double-click semantics)
    void drop_slot(int idx);
    std::vector<ShopEntry> shop_stock(const std::string& shop_id);
    bool buy(const std::string& shop_id, int entry_idx);
    bool sell(int slot_idx);
    bool recharge_staves();
    struct Recipe {
        std::string dish_id, name, item_id, rarity;
        std::vector<std::pair<std::string, int>> ingredients;
        int heal_hp = 0, min_level = 1, masterwork_hp = 0;
        std::string masterwork_item_id, masterwork_name;
    };
    const std::vector<Recipe>& recipes() const { return recipes_; }
    bool can_cook(const Recipe& r) const;
    bool cook(const Recipe& r);
    bool hire_mercenary(const std::string& species);
    bool near_campfire(float r = 4.0f) const;

    // ---- persistence
    Json to_json() const;
    bool from_json(const Json& j);
    bool save(const std::string& path) const;
    bool load_save(const std::string& path);

    // ---- player
    Explorer player;
    CameraRig camera;
    CameraState cam_state;
    CharacterProgression progression;
    Inventory inventory;
    PlayerEffects effects;
    CharacterStats stats;
    long long copper = 0;
    int hp = 20;
    bool ko = false;
    float ko_timer = 0;
    std::string ko_summary;
    float attack_cooldown = 0, hurt_grace = 0, out_of_combat = 0, swing_timer = 0, swing_duration = 0.26f;
    float cast_cooldown = 0, cast_anim = 0;
    bool shield_raised = false;
    std::optional<WeaponStats> weapon;
    std::map<std::string, ProfessionProgress> professions;
    std::map<std::string, SpecimenRecord> catch_book;
    int total_defeated = 0;
    FishingState fishing;
    GatherAnim gather;
    std::string interact_hint;  // context prompt for the HUD
    std::string talking_to;     // npc id whose dialogue/shop is open
    std::string open_shop;      // shop_id currently open (UI)

    // ---- world state
    std::vector<Monster> monsters;  // live monsters in the current zone (incl. allies)
    std::vector<Projectile> projectiles;
    std::vector<GroundHazard> hazards;
    std::vector<ChanneledBeam> beams;
    std::vector<ItemDrop> item_drops;
    std::vector<CoinDrop> coin_drops;
    std::vector<HerbNodeState> herbs;
    std::vector<OreNodeState> ores;
    std::vector<NpcState> npcs;
    std::vector<WandererState> wanderers;
    std::deque<LogLine> log;
    std::vector<FloatText> floats;
    float time_s = 0;
    float day_time = 17.5f;  // game hours [0, 24)

    // ---- data
    ItemDB items;
    SpellDB spells;
    MonsterDB monster_db;
    OverworldWorld overworld;
    Json professions_json, npcs_json, interiors_json, art_meta;
    std::map<std::string, std::vector<TombDungeonLayout>> tomb_layouts;
    PyRandom rng;
    std::string data_dir;

    // Notifications, mirroring main.py: message() = set_toast (banner only); combat_log() = mmo.push_combat + toast;
    // system_chat() = mmo.push_system; dialogue() = mmo.push_dialogue ("[biome] sender: text").
    void message(const std::string& text, Rgb color = {230, 230, 230});
    void toast(const std::string& text, float duration = 2.4f);
    void combat_log(const std::string& text, Rgb color = {255, 198, 126}, bool also_toast = true);
    void system_chat(const std::string& text, Rgb color = {255, 224, 118});
    void dialogue(const std::string& sender, const std::string& biome, const std::string& text, Rgb color = {236, 236, 236});
    std::string toast_text;
    float toast_until = 0;
    // ---- original key actions (main.py handle_input)
    bool attack_button();           // J / LMB
    bool toggle_sheath();           // Z
    bool use_item_charge(int bag_idx);  // right-click an item with spell charges (InventoryUI right-click)
    void wave();                    // Y
    bool try_pitch_camp();          // B
    void set_time_preset();         // N
    void cycle_time_speed();        // T
    void toggle_enemy_bars();       // X
    void reframe_camera();          // V
    std::string biome_short() const;  // chat biome tag ("Emerald", "Crownwatch", ...)
    bool weapon_drawn = true;
    bool has_weapon_equipped() const;
    bool show_enemy_bars = true;
    float time_speed = 0.015f;      // game hours per real second (LIVE)
    int time_preset_idx = -1;
    std::vector<PlayerCamp> camps;
    // ---- slot-based campfire cooking (ui/cooking_ui.py + assets/professions/cooking.py)
    struct CookingSession {
        bool open = false;
        std::vector<InventoryItem> slots;  // up to 5 stacks moved out of the pack
    } cooking;
    void open_cooking();
    void close_cooking();            // ingredients return to the pack
    bool cooking_add_from_slot(int bag_idx);
    void cooking_remove(int slot, bool all_units = true);
    std::map<std::string, int> cooking_contents() const;  // species id -> units
    const Recipe* match_recipe(const std::map<std::string, int>& contents, int* portions) const;
    static float cook_success_chance(int level, const Recipe& r);
    static float masterwork_chance(int level, const Recipe& r);
    std::string cooking_result;
    struct CookPreview {
        std::string status;          // recipe line
        std::string chance;          // chance line
        const Recipe* recipe = nullptr;
        int portions = 0;
        bool unknown = false, known = false;
    };
    CookPreview cooking_preview() const;
    bool cook_slots();               // COOK button
    std::set<std::string> known_dishes;
    void float_text(const std::string& text, V3 pos, Rgb color);
    int max_hp() const { return stats.max_hp(); }
    void recompute_stats();
    int ally_count() const;

private:
    void update_player(float dt, const InputFrame& in);
    void update_combat_input(float dt, const InputFrame& in);
    void player_melee_attack();
    void player_ranged_attack(const WeaponStats& w);
    bool player_cast_spell(const SpellDef& s, const std::string& source_label, InventoryItem* charge_item);
    Monster* pick_target(float range, float arc_deg, bool allies = false);
    void damage_monster(Monster& m, int dmg, const std::string& damage_type, float from_x, float from_z, float kb,
                        const std::string& source, bool by_player);
    void on_monster_killed(Monster& m, bool by_player);
    void apply_player_damage(int dmg, const std::string& attacker, const std::string& damage_type);
    void update_monsters(float dt);
    void update_projectiles(float dt);
    void update_hazards_beams(float dt);
    void update_drops(float dt);
    void update_professions(float dt, const InputFrame& in);
    void update_npcs(float dt);
    void update_zone_transitions();
    void handle_interact();
    void spawn_overworld_monsters();
    void spawn_tomb_room_monsters();
    void spawn_item_drop(const InventoryItem& it, V3 pos);
    void spawn_coins(long long copper, V3 pos);
    void roll_monster_item_drop(const Monster& m);
    void roll_chest_items(V3 pos);
    void respawn_player();
    void summon(const SpellDef& s, bool for_player);
    void apply_monster_spell_on_player(const SpellDef& s, const std::string& caster);
    void load_recipes();

    ZoneKind zone_kind_ = ZoneKind::Overworld;
    std::string zone_id_ = "overworld";
    std::unique_ptr<InteriorWorld> interior_;
    std::unique_ptr<TombRoomWorld> tomb_world_;
    const TombDungeonLayout* tomb_layout_ = nullptr;
    TombDungeonLayout tomb_runtime_;  // mutable copy (visited / cleared flags)
    int tomb_room_ = 0;
    std::map<int, bool> tomb_cleared_, tomb_puzzle_solved_;
    std::vector<int> tomb_history_;
    float ret_x_ = 0, ret_z_ = 0, ret_facing_ = 0;
    float portal_cooldown_ = 0;
    std::map<std::string, float> overworld_respawn_;  // monster id -> seconds until respawn
    std::vector<Recipe> recipes_;
    int seq_ = 0;
    bool loaded_ = false;
    friend struct GameTestAccess;
};

std::vector<TombDungeonLayout> load_tomb_layouts(const Json& art_meta, const std::string& theme);

}  // namespace mesa
