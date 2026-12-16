// Items, weapons and the inventory: port of core/inventory.py + the parts of assets/items / assets/weapons that the
// game loop needs. Catalog data (469 items incl. cooking, weapon stats, requirements, 48 pre-rolled variants per
// rollable item) comes from data/game/items.json, exported from the live Python catalogs.
#pragma once
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"
#include "pyrandom.hpp"
#include "rules.hpp"

namespace mesa {

using StatList = std::vector<std::pair<std::string, std::string>>;  // ordered tooltip stats

struct Affix {
    std::string stat, label;
    int value = 0;
};

struct Requirements {
    int level = 1;
    int stat[4] = {0, 0, 0, 0};  // strength, dexterity, magic, vitality
    bool trivial() const { return level <= 1 && !stat[0] && !stat[1] && !stat[2] && !stat[3]; }
};
std::vector<std::string> unmet_requirements(const Requirements& req, int level, const CharacterStats& st);
std::string format_requirements(const Requirements& req);

struct InventoryItem {
    std::string item_id, name, category = "misc", subtype, rarity = "common", icon_key = "generic", description;
    int value_copper = 0;
    int quantity = 1;
    bool stackable = false, equipped = false;
    int charges = 0, max_charges = 0;
    double charge_regen_accum = 0;
    std::string spell_id, ammo_type;
    int rolled_min_damage = 0, rolled_max_damage = 0;
    double roll_quality = -1.0;
    std::vector<Affix> affixes;
    StatList stats;
    Requirements req;

    std::string stat(const std::string& key) const;
    void set_stat(const std::string& key, const std::string& v);
    bool has_usable_spell_charges() const;
    void sync_charge_stat();
    bool consume_charge();
    int recharge_full();
    bool tick_charge_regen(double dt, double interval_s = 45.0);
    Json to_json() const;
    static InventoryItem from_json(const Json& j);
};

struct WeaponStats {
    std::string id, name, category = "melee", damage_type = "physical", ammo_type, spell_id;
    int min_damage = 1, max_damage = 1;
    float reach = 2.5f, cooldown = 0.5f, knockback = 3.0f, arc_half_deg = 75.f, swing_duration = 0.26f;
    float projectile_speed = 0.f;
    bool two_handed = false, dual_wield = false, thrusting = false, is_mace = false, is_staff = false, ranged = false;
    double charge_regen_seconds = 45.0;
    std::vector<ElementalEdge> edges;
    int roll_damage(PyRandom& r) const { return r.randint(min_damage, max_damage); }
    bool can_hit(float px, float pz, float facing_deg, float tx, float tz, float target_radius) const;
};

struct ItemDef {
    std::string id, name, rarity, category, subtype;
    bool in_catalog = true;
    bool two_handed = false, dual_wield = false;
    int heal_hp = 0;
    double charge_regen_seconds = 45.0;
    bool vendor_sold = true, vendor_sold_explicit = false;
    int vendor_bundle_size = 50;
    InventoryItem base;
    std::vector<InventoryItem> variants;
    std::optional<WeaponStats> weapon;
};

class ItemDB {
public:
    bool load(const std::string& path, std::string* err = nullptr);
    const ItemDef* get(const std::string& id) const;
    // Port of make_inventory_item(): rolled items pick one of the exported pre-rolled variants.
    InventoryItem make(const std::string& id, int quantity, PyRandom& rng) const;
    InventoryItem make_base(const std::string& id, int quantity = 1) const;
    std::optional<WeaponStats> weapon_for(const InventoryItem& it) const;
    std::string ammo_type_of(const InventoryItem& it) const;
    bool is_dual_wield(const InventoryItem& it) const;
    bool is_two_handed(const InventoryItem& it) const;
    std::vector<std::string> ids_by_rarity(const std::string& rarity_lower, bool catalog_only = true) const;
    const std::vector<std::string>& all_ids() const { return order_; }
    size_t size() const { return defs_.size(); }

private:
    std::map<std::string, ItemDef> defs_;
    std::vector<std::string> order_;
};

constexpr int DEFAULT_BAG_SLOTS = 25;
constexpr int MAX_STACK_SIZE = 99;
std::optional<std::string> equip_slot_key(const InventoryItem& it);
bool is_paper_doll_item(const InventoryItem* it);

using ItemPtr = std::shared_ptr<InventoryItem>;

struct InventoryBag {
    std::string name = "Backpack";
    int capacity = DEFAULT_BAG_SLOTS, base_capacity = DEFAULT_BAG_SLOTS;
    bool paper_doll = false;
    std::vector<ItemPtr> slots;
    InventoryBag() : slots(DEFAULT_BAG_SLOTS) {}
    int used_slots() const;
    std::optional<int> find_empty();
    bool has_grid_room_for(const InventoryItem* it) const;
    void normalize_equipment();
    ItemPtr get(int idx) const { return idx >= 0 && idx < capacity ? slots[static_cast<size_t>(idx)] : nullptr; }
    bool set(int idx, ItemPtr it);
    std::optional<int> add_item(const InventoryItem& it);
    bool move_or_swap(int src, int dst);
    ItemPtr remove(int idx);
};

struct Inventory {
    std::vector<InventoryBag> bags{InventoryBag{}};
    int active_bag_idx = 0;
    const ItemDB* db = nullptr;
    // owner hook for requirement checks: (level, allocated stats)
    std::function<std::pair<int, StatBlock>()> requirement_provider;

    InventoryBag& active_bag() { return bags[static_cast<size_t>(std::clamp(active_bag_idx, 0, static_cast<int>(bags.size()) - 1))]; }
    const InventoryBag& active_bag() const { return bags[static_cast<size_t>(std::clamp(active_bag_idx, 0, static_cast<int>(bags.size()) - 1))]; }
    void set_paper_doll(bool on);
    void normalize_equipment() {
        for (auto& b : bags) b.normalize_equipment();
    }
    ItemPtr get_slot(int idx) const { return active_bag().get(idx); }
    std::optional<int> add_item(const InventoryItem& it);
    bool move_or_swap(int s, int d) { return active_bag().move_or_swap(s, d); }
    ItemPtr remove_slot(int idx);
    struct ConsumeResult {
        bool ok;
        std::string msg;
        std::optional<InventoryItem> item;
    };
    ConsumeResult consume_slot(int idx);
    ItemPtr get_equipped(const std::string& category, const std::string& subtype = "") const;
    ItemPtr get_equipped_for_item(const InventoryItem* it) const;
    std::pair<bool, std::string> equip_slot(int idx);
    bool has_item(const std::string& id) const;
    int count_ammo(const std::string& ammo) const;
    std::optional<InventoryItem> consume_ammo(const std::string& ammo, int amount = 1);
    std::vector<ItemPtr> tick_staff_charges(double dt);
    std::vector<ItemPtr> equipped_items() const;
    CharacterStats compute_stats(const StatBlock& allocated, const std::vector<const InventoryItem*>& ignoring = {},
                                 const StatAccumulator* effects = nullptr) const;
    std::vector<std::string> unmet_requirements_for(const InventoryItem& it,
                                                    const std::vector<const InventoryItem*>& ignoring = {}) const;
    Json to_json() const;
    static Inventory from_json(const Json& j, const ItemDB& db);
    static Inventory starter(const ItemDB& db);
};

}  // namespace mesa
