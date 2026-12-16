// Line-for-line ports of the small, pure rule modules of the Python game:
//   core/leveling.py, core/stats.py, core/economy.py, core/elements.py, core/blocking.py, core/currency.py
// Golden-parity tested against values computed by the Python originals (tests/test_core.cpp).
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

#include "pyrandom.hpp"

namespace mesa {

// ------------------------------------------------------------------ leveling
constexpr int MAX_LEVEL = 99;
constexpr int MIN_LEVEL = 1;
const std::array<int, MAX_LEVEL + 1>& xp_table();
int xp_needed_for_next_level(int level);
struct LevelUpResult {
    int xp_gained = 0, levels_gained = 0, old_level = 1, new_level = 1, current_xp = 0, next_level_xp = 0;
};
extern const char* const STAT_KEYS[4];
struct CharacterProgression {
    int level = MIN_LEVEL;
    int xp = 0;
    int unspent_stat_points = 0;
    std::map<std::string, int> allocated{{"strength", 0}, {"dexterity", 0}, {"magic", 0}, {"vitality", 0}};
    std::vector<std::string> focus;
    LevelUpResult add_xp(int amount);
    bool spend_stat_point(const std::string& key);
    int auto_spend();
    void set_level(int lvl);
};
std::pair<int, int> monster_level_and_xp(const std::string& species, int max_hp = 5, int attack_damage = 1,
                                         bool never_engages = false);
int scaled_monster_xp(int base_xp, int monster_level, int player_level);

// ------------------------------------------------------------------ stats
constexpr int BASE_STAT_VALUE = 10;
constexpr int BASE_MAX_HP = 20;
double alloc_curve(int points, double ceiling, double k);

struct StatBlock {  // strength/dexterity/magic/vitality keyed
    int v[4] = {0, 0, 0, 0};
    int& operator[](int i) { return v[i]; }
    int operator[](int i) const { return v[i]; }
};
int stat_index(const std::string& key);  // -1 when unknown

struct CharacterStats {
    int strength = BASE_STAT_VALUE, dexterity = BASE_STAT_VALUE, magic = BASE_STAT_VALUE, vitality = BASE_STAT_VALUE;
    StatBlock allocated, gear, effect;
    int bonus_max_hp = 0;
    double bonus_move_speed_pct = 0, bonus_attack_speed_pct = 0, bonus_spell_focus_pct = 0;
    double bonus_charge_refresh_pct = 0, bonus_regen_pct = 0;
    int bonus_ward_flat = 0, shield_block_reduction = 0, shield_armor_bonus = 0;

    int value(int idx) const { return idx == 0 ? strength : idx == 1 ? dexterity : idx == 2 ? magic : vitality; }
    int non_alloc_delta(int idx) const { return value(idx) - BASE_STAT_VALUE - allocated[idx]; }
    int max_hp() const;
    int melee_damage_bonus() const;
    int ranged_damage_bonus() const;
    double knockback_multiplier() const;
    double move_speed_multiplier() const;
    double attack_cooldown_multiplier() const;
    double glancing_dodge_chance() const;
    int spell_damage_bonus() const;
    double charge_regen_multiplier() const;
    int magic_resist_flat() const;
    double regen_speed_multiplier() const;
};

// Accumulator used by compute_character_stats (items fold their stats/affixes into it).
struct StatAccumulator {
    StatBlock alloc, gear, eff;
    double bonus_max_hp = 0, move = 0, attack = 0, focus = 0, charge = 0, regen = 0, ward_flat = 0, elem_ward = 0;
    double block_red = 0, shield_armor = 0;
    void apply_item_stats(const std::vector<std::pair<std::string, std::string>>& stats, const std::string& category);
    void apply_affix(const std::string& stat, int value);
    void apply_effect(const std::string& spell_id, const std::string& ward_element, int ward_tier, bool is_debuff);
    CharacterStats build() const;
};

// ------------------------------------------------------------------ economy
constexpr int GEAR_VALUE_SCALE = 6;
constexpr double COMMODITY_VALUE_SCALE = 2.5;
constexpr double QUALITY_EXPONENT = 1.5;
constexpr double GEAR_BUY_MARKUP = 1.25, GEAR_SELL_RATIO = 0.35, COMMODITY_BUY_MARKUP = 1.10, COMMODITY_SELL_RATIO = 0.50;
constexpr int INCOME_SCALE = 4;
constexpr int ROOM_RENT_NIGHT_COPPER = 60;
constexpr int ROOM_BUY_PERMANENT_COPPER = 25000;
constexpr int FOREST_TOLL_COPPER = 60;
constexpr int MERCENARY_COST_SCALE = 10;
constexpr double STAFF_RECHARGE_FRACTION = 0.05;
constexpr int STAFF_RECHARGE_MIN_PER_CHARGE = 4;
int scale_income(double legacy_copper);
int common_item_value(int raw_copper, bool stackable = false);
int rolled_item_value(int base_copper, const std::string& rarity, double quality01, int extra_copper = 0);
int vendor_buy_unit_price(int value_copper, bool stackable, double market_mult = 1.0);
int vendor_sell_unit_price(int value_copper, bool stackable, double market_mult = 1.0);
int staff_recharge_cost_per_charge(int staff_value_copper, int max_charges);

// ------------------------------------------------------------------ elements
enum class Element { None = -1, Fire, Water, Shadow, Lightning, Holy, Nature, Time, Arcane };
Element element_of(const std::string& damage_type);
const char* element_label(Element e);
std::map<Element, double> affinity_for(const std::string& species, const std::string& family);
double elemental_multiplier(const std::string& species, const std::string& family, const std::string& damage_type);
struct ElementalEdge {
    Element el;
    int lo, hi;
};
std::vector<ElementalEdge> parse_elemental_edges(const std::vector<std::pair<std::string, std::string>>& stats);
constexpr double TURN_UNDEAD_CHANCE = 0.6, TURN_UNDEAD_SECONDS = 3.5, BANISH_SLOW_SECONDS = 4.0, BANISH_SLOW_MULT = 0.55;
std::string fmt_g(double v);  // Python "{:g}"

// ------------------------------------------------------------------ blocking
constexpr double SHIELD_RAISE_TIME = 0.20, BLOCK_ARC_DEG = 75.0;
double block_chance(double dexterity);
bool is_in_block_arc(float dx_def, float dz_def, float facing_deg, float fx, float fz);
float step_raise(float amount, bool raising, float dt);

// ------------------------------------------------------------------ currency
constexpr int COPPER_PER_SILVER = 100, COPPER_PER_GOLD = 10000, COPPER_PER_PLATINUM = 1000000;
constexpr double CURRENCY_DROP_CHANCE = 0.72;
std::string format_copper(long long total);
std::string format_copper_long(long long total);
int roll_monster_currency_drop(const std::string& species, const std::string& temperament, bool never_engages,
                               PyRandom& rng);

}  // namespace mesa
