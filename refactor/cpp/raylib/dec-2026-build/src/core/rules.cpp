#include "rules.hpp"

#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "mathx.hpp"

namespace mesa {

// ------------------------------------------------------------------ string helpers (mathx.hpp)
std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
std::string title_case(const std::string& s) {
    std::string o = s;
    bool start = true;
    for (auto& c : o) {
        if (std::isalpha(static_cast<unsigned char>(c))) {
            c = static_cast<char>(start ? std::toupper(static_cast<unsigned char>(c)) : std::tolower(static_cast<unsigned char>(c)));
            start = false;
        } else {
            start = true;
        }
    }
    return o;
}
std::string fmt(const char* f, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}

// ------------------------------------------------------------------ leveling
const char* const STAT_KEYS[4] = {"strength", "dexterity", "magic", "vitality"};

const std::array<int, MAX_LEVEL + 1>& xp_table() {
    static const std::array<int, MAX_LEVEL + 1> table = [] {
        std::array<int, MAX_LEVEL + 1> t{};
        t[1] = 500;
        t[2] = 625;
        t[3] = 750;
        t[4] = 875;
        double cur = t[4];
        for (int lvl = 5; lvl < MAX_LEVEL; ++lvl) {
            double base_rate = 1.068 + 0.00065 * (lvl - 5);
            cur *= base_rate;
            if (lvl % 10 == 0) {
                int tier = lvl / 10;
                cur *= 1.18 + 0.03 * tier;
            }
            int rounded;
            if (cur < 5000) rounded = static_cast<int>(pyround(cur / 25.0)) * 25;
            else if (cur < 50000) rounded = static_cast<int>(pyround(cur / 100.0)) * 100;
            else if (cur < 500000) rounded = static_cast<int>(pyround(cur / 500.0)) * 500;
            else rounded = static_cast<int>(pyround(cur / 1000.0)) * 1000;
            t[lvl] = std::max(t[lvl - 1] + 25, rounded);
        }
        t[MAX_LEVEL] = 0;
        return t;
    }();
    return table;
}

int xp_needed_for_next_level(int level) {
    int lvl = clampi(level, MIN_LEVEL, MAX_LEVEL);
    if (lvl >= MAX_LEVEL) return 0;
    return xp_table()[lvl];
}

LevelUpResult CharacterProgression::add_xp(int amount) {
    int gained = std::max(0, amount);
    int old_level = level;
    if (level >= MAX_LEVEL) {
        level = MAX_LEVEL;
        xp = 0;
        return {0, 0, old_level, level, 0, 0};
    }
    xp = std::max(0, xp) + gained;
    while (level < MAX_LEVEL) {
        int req = xp_needed_for_next_level(level);
        if (req <= 0 || xp < req) break;
        xp -= req;
        ++level;
        ++unspent_stat_points;
    }
    if (level >= MAX_LEVEL) {
        level = MAX_LEVEL;
        xp = 0;
    }
    return {gained, level - old_level, old_level, level, xp, xp_needed_for_next_level(level)};
}

bool CharacterProgression::spend_stat_point(const std::string& key) {
    std::string k = lower(trim(key));
    if (stat_index(k) < 0 || unspent_stat_points <= 0) return false;
    --unspent_stat_points;
    allocated[k] = std::max(0, allocated[k]) + 1;
    return true;
}

int CharacterProgression::auto_spend() {
    std::vector<std::string> f;
    for (auto& k : focus)
        if (stat_index(k) >= 0) f.push_back(k);
    if (f.empty()) return 0;
    int spent = 0;
    while (unspent_stat_points > 0) {
        size_t best = 0;
        for (size_t i = 1; i < f.size(); ++i)
            if (allocated[f[i]] < allocated[f[best]]) best = i;
        if (!spend_stat_point(f[best])) break;
        ++spent;
    }
    return spent;
}

void CharacterProgression::set_level(int lvl) {
    level = clampi(lvl, MIN_LEVEL, MAX_LEVEL);
    xp = 0;
    for (auto& kv : allocated) kv.second = 0;
    unspent_stat_points = level - MIN_LEVEL;
}

static const std::map<std::string, std::pair<int, int>>& monster_level_table() {
    static const std::map<std::string, std::pair<int, int>> t = {
        {"loot_chest", {1, 0}}, {"merc_rogue", {8, 0}}, {"merc_barbarian", {10, 0}}, {"merc_hedge_mage", {9, 0}},
        {"butterfly", {1, 0}}, {"church_mouse", {1, 0}}, {"firefly", {1, 0}}, {"glow_moth", {1, 0}}, {"sara", {1, 0}},
        {"crab", {1, 0}}, {"frog", {1, 0}}, {"lizard", {1, 0}}, {"snake", {1, 0}}, {"squirrel", {1, 0}},
        {"stoat", {1, 0}}, {"penguin", {1, 0}}, {"lantern_turtle", {1, 0}}, {"skeleton", {2, 10}},
        {"soot_imp", {2, 10}}, {"brimstone_imp", {3, 12}}, {"cobalt_demon", {5, 16}}, {"goblin", {3, 12}},
        {"mage", {3, 12}}, {"machine_elf", {3, 12}}, {"echo_shade", {3, 12}}, {"mushroom", {3, 12}},
        {"badger", {4, 13}}, {"red_salamander", {4, 13}}, {"snow_wolf", {4, 14}}, {"ink_blot", {4, 14}},
        {"sconce_crawler", {4, 14}}, {"brown_horse", {5, 14}}, {"zombie", {5, 15}}, {"ghost", {5, 15}},
        {"ozone", {5, 15}}, {"undead_cleric", {5, 16}}, {"zombie_dwarf", {5, 16}}, {"acolyte", {6, 16}},
        {"pirate", {6, 16}}, {"seaweed", {6, 16}}, {"dwarven_miner", {6, 16}}, {"forestman", {6, 17}},
        {"seer", {6, 17}}, {"drowned_deckhand", {7, 18}}, {"candelabra_wraith", {7, 18}}, {"censer_bearer", {7, 18}},
        {"sea_hag", {7, 18}}, {"hierophant", {7, 18}}, {"bear", {7, 18}}, {"keep_sapper", {7, 18}},
        {"mummy", {7, 18}}, {"overseer", {8, 19}}, {"crownwatch_guard", {8, 19}}, {"orc", {8, 19}},
        {"dread_skull", {8, 19}}, {"brown_bear", {8, 19}}, {"quicksilver", {9, 20}}, {"banner_shaman", {9, 20}},
        {"chapel_guardian", {9, 20}}, {"ogre", {10, 20}}, {"cosmic_tear", {10, 22}}, {"ogre_mage", {11, 24}},
        {"barnacled_hulk", {11, 25}}, {"tesseract", {12, 28}}, {"yeti", {12, 30}}, {"petrified_golem", {13, 32}},
        {"arch_tesseract", {18, 65}},
    };
    return t;
}

std::pair<int, int> monster_level_and_xp(const std::string& species, int max_hp, int attack_damage, bool never_engages) {
    auto it = monster_level_table().find(species);
    if (it != monster_level_table().end()) return it->second;
    if (never_engages) return {1, 0};
    int est_level = clampi(static_cast<int>(pyround(max_hp / 2.8 + attack_damage * 0.4)), 1, MAX_LEVEL);
    int est_xp = std::max(5, static_cast<int>(pyround(6 + est_level * 1.6)));
    return {est_level, est_xp};
}

int scaled_monster_xp(int base_xp, int monster_level, int player_level) {
    if (base_xp <= 0) return 0;
    int m = std::max(MIN_LEVEL, monster_level);
    int p = std::max(MIN_LEVEL, player_level);
    int grace = clampi(8 + m / 4, 8, 12);
    int full_cap = m + grace;
    if (p < full_cap) return base_xp;
    const int fade_span = 10;
    int over = p - full_cap;
    int remaining = fade_span - (over + 1);
    if (remaining <= 0) return 0;
    return std::max(0, static_cast<int>(pyround(base_xp * (static_cast<double>(remaining) / fade_span))));
}

// ------------------------------------------------------------------ stats
double alloc_curve(int points, double ceiling, double k) {
    int n = std::max(0, points);
    return ceiling * (1.0 - std::exp(-n / k));
}

int stat_index(const std::string& key) {
    for (int i = 0; i < 4; ++i)
        if (key == STAT_KEYS[i]) return i;
    return -1;
}

static int legacy_bonus(int delta) { return delta >= 0 ? delta / 3 : -((-delta) / 4); }

int CharacterStats::max_hp() const {
    int hp = BASE_MAX_HP + non_alloc_delta(3) + pyround_i(alloc_curve(allocated[3], 120.0, 100.0));
    return std::max(10, hp + bonus_max_hp);
}
int CharacterStats::melee_damage_bonus() const {
    return legacy_bonus(non_alloc_delta(0)) + pyround_i(alloc_curve(allocated[0], 12.0, 60.0));
}
int CharacterStats::ranged_damage_bonus() const {
    return legacy_bonus(non_alloc_delta(1)) + pyround_i(alloc_curve(allocated[1], 12.0, 60.0));
}
double CharacterStats::knockback_multiplier() const {
    return std::max(0.75, std::min(1.45, 1.0 + non_alloc_delta(0) * 0.03));
}
double CharacterStats::move_speed_multiplier() const {
    double vit = alloc_curve(allocated[3], 0.08, 55.0);
    return std::max(0.75, std::min(1.50, 1.0 + non_alloc_delta(1) * 0.015 + vit + bonus_move_speed_pct));
}
double CharacterStats::attack_cooldown_multiplier() const {
    double dex = alloc_curve(allocated[1], 0.12, 55.0);
    return std::max(0.65, std::min(1.25, 1.0 - non_alloc_delta(1) * 0.015 - dex - bonus_attack_speed_pct));
}
double CharacterStats::glancing_dodge_chance() const {
    return std::max(0.0, std::min(0.25, non_alloc_delta(1) * 0.012));
}
int CharacterStats::spell_damage_bonus() const {
    int legacy = static_cast<int>(floordiv(non_alloc_delta(2), 3)) + pyround_i(bonus_spell_focus_pct * 10.0);
    return std::max(0, legacy + pyround_i(alloc_curve(allocated[2], 12.0, 60.0)));
}
double CharacterStats::charge_regen_multiplier() const {
    double mag = alloc_curve(allocated[2], 0.20, 55.0);
    return std::max(0.70, std::min(2.20, 1.0 + non_alloc_delta(2) * 0.03 + mag + bonus_charge_refresh_pct));
}
int CharacterStats::magic_resist_flat() const {
    return std::max(0, static_cast<int>(floordiv(non_alloc_delta(2), 6)) + bonus_ward_flat);
}
double CharacterStats::regen_speed_multiplier() const {
    return std::max(0.75, std::min(2.00, 1.0 + non_alloc_delta(3) * 0.025 + bonus_regen_pct));
}

// regex helpers: ([+-]?\d+)\s+(strength|dexterity|magic|vitality)\b  and  ([+-]?\d+)
static bool find_int_at(const std::string& v, size_t start, size_t& pos, size_t& end, int& out) {
    for (size_t i = start; i < v.size(); ++i) {
        size_t j = i;
        if ((v[j] == '+' || v[j] == '-') && j + 1 < v.size() && std::isdigit(static_cast<unsigned char>(v[j + 1]))) ++j;
        if (!std::isdigit(static_cast<unsigned char>(v[j]))) continue;
        size_t k = j;
        while (k < v.size() && std::isdigit(static_cast<unsigned char>(v[k]))) ++k;
        out = std::atoi(v.substr(i, k - i).c_str());
        pos = i;
        end = k;
        return true;
    }
    return false;
}

static bool named_stat_search(const std::string& v, int& value, int& stat) {
    std::string lv = lower(v);
    size_t from = 0, pos, end;
    int num;
    while (find_int_at(lv, from, pos, end, num)) {
        size_t k = end;
        if (k < lv.size() && std::isspace(static_cast<unsigned char>(lv[k]))) {
            while (k < lv.size() && std::isspace(static_cast<unsigned char>(lv[k]))) ++k;
            for (int s = 0; s < 4; ++s) {
                std::string name = STAT_KEYS[s];
                if (lv.compare(k, name.size(), name) == 0) {
                    size_t after = k + name.size();
                    if (after >= lv.size() || !(std::isalnum(static_cast<unsigned char>(lv[after])) || lv[after] == '_')) {
                        value = num;
                        stat = s;
                        return true;
                    }
                }
            }
        }
        from = pos + 1;
    }
    return false;
}

void StatAccumulator::apply_item_stats(const std::vector<std::pair<std::string, std::string>>& stats,
                                       const std::string& category) {
    for (const auto& kv : stats) {
        std::string k = lower(trim(kv.first));
        std::string v = trim(kv.second);
        if (v.empty()) continue;
        int nv, ns;
        if (named_stat_search(v, nv, ns)) {
            gear[ns] += nv;
            continue;
        }
        size_t p, e;
        int val;
        if (!find_int_at(v, 0, p, e, val)) continue;
        int si = stat_index(k);
        if (si >= 0) gear[si] += val;
        else if (k == "max hp") bonus_max_hp += val;
        else if (k == "stride") move += val / 100.0;
        else if (k == "swiftness" || k == "quick-cast") attack += val / 100.0;
        else if (k == "spell focus" || k == "ward potency") focus += val / 100.0;
        else if (k == "charge refresh" || k == "charge efficiency") charge += val / 100.0;
        else if (k == "restorative grace" || k == "sanctuary grace") regen += val / 100.0;
        else if (k == "all wards") ward_flat += val;
        else if (k == "fire ward" || k == "water ward" || k == "shadow ward") elem_ward += val;
        else if (k == "block") block_red += std::abs(val);
        else if (k == "armor") {
            std::string c = lower(category);
            if (c == "shield" || c == "offhand") shield_armor += std::abs(val);
        }
    }
}

void StatAccumulator::apply_affix(const std::string& stat, int value) {
    std::string k = lower(trim(stat));
    int si = stat_index(k);
    if (si >= 0) gear[si] += value;
    else if (k == "max_hp") bonus_max_hp += value;
    else if (k == "fire_ward" || k == "water_ward" || k == "shadow_ward") elem_ward += value;
}

void StatAccumulator::apply_effect(const std::string& spell_id, const std::string& ward_element, int ward_tier, bool is_debuff) {
    std::string sid = lower(spell_id);
    auto has = [&](const char* s) { return sid.find(s) != std::string::npos; };
    if (has("archmage_enrage")) { eff[0] += 5; eff[1] += 2; }
    else if (has("enrage")) { eff[0] += 3; eff[1] += 1; }
    else if (has("fervor")) { eff[0] += 2; eff[2] += 2; }
    else if (has("archmage_haste")) eff[1] += 5;
    else if (has("haste")) eff[1] += 3;
    else if (has("slow")) eff[1] -= 3;
    else if (has("bless")) { eff[2] += 2; eff[3] += 2; }
    else if (has("regen")) eff[3] += 2;
    else if (!ward_element.empty()) eff[2] += std::max(1, ward_tier);
    else if (is_debuff) { eff[0] -= 1; eff[1] -= 1; }
}

CharacterStats StatAccumulator::build() const {
    CharacterStats cs;
    cs.strength = std::max(1, BASE_STAT_VALUE + alloc[0] + gear[0] + eff[0]);
    cs.dexterity = std::max(1, BASE_STAT_VALUE + alloc[1] + gear[1] + eff[1]);
    cs.magic = std::max(1, BASE_STAT_VALUE + alloc[2] + gear[2] + eff[2]);
    cs.vitality = std::max(1, BASE_STAT_VALUE + alloc[3] + gear[3] + eff[3]);
    cs.allocated = alloc;
    cs.gear = gear;
    cs.effect = eff;
    cs.bonus_max_hp = static_cast<int>(bonus_max_hp);
    cs.bonus_move_speed_pct = move;
    cs.bonus_attack_speed_pct = attack;
    cs.bonus_spell_focus_pct = focus;
    cs.bonus_charge_refresh_pct = charge;
    cs.bonus_regen_pct = regen;
    int elem_sum = static_cast<int>(elem_ward);
    cs.bonus_ward_flat = static_cast<int>(ward_flat) + (elem_sum > 0 ? std::max(1, elem_sum / 2) : 0);
    cs.shield_block_reduction = static_cast<int>(block_red);
    cs.shield_armor_bonus = static_cast<int>(shield_armor);
    return cs;
}

// ------------------------------------------------------------------ economy
int scale_income(double legacy) { return legacy > 0 ? static_cast<int>(pyround(legacy * INCOME_SCALE)) : 0; }

int common_item_value(int raw, bool stackable) {
    double scale = stackable ? COMMODITY_VALUE_SCALE : GEAR_VALUE_SCALE;
    return std::max(1, static_cast<int>(pyround(std::max(1, raw) * scale)));
}

int rolled_item_value(int base_copper, const std::string& rarity, double q01, int extra) {
    std::string rid = lower(rarity);
    double q = std::max(0.0, std::min(1.0, q01));
    int base = std::max(1, base_copper);
    if (rid == "common") return common_item_value(base);
    double lo = 1.40, hi = 2.30, premium = 7.0;
    if (rid == "magic") { lo = 0.85; hi = 1.45; premium = 2.5; }
    else if (rid == "renowned") { lo = 1.15; hi = 1.85; premium = 4.0; }
    double mult = lo + (hi - lo) * std::pow(q, QUALITY_EXPONENT);
    double raw = base * mult + std::max(0, extra);
    return std::max(1, static_cast<int>(pyround(raw * GEAR_VALUE_SCALE * premium)));
}

int vendor_buy_unit_price(int value, bool stackable, double mm) {
    if (value <= 0) return 0;
    double markup = stackable ? COMMODITY_BUY_MARKUP : GEAR_BUY_MARKUP;
    return std::max(1, static_cast<int>(std::ceil(value * markup * std::max(0.1, mm))));
}

int vendor_sell_unit_price(int value, bool stackable, double mm) {
    if (value <= 0) return 0;
    double ratio = stackable ? COMMODITY_SELL_RATIO : GEAR_SELL_RATIO;
    return std::max(1, static_cast<int>(value * ratio * std::max(0.1, mm)));
}

int staff_recharge_cost_per_charge(int staff_value, int max_charges) {
    int charges = std::max(1, max_charges);
    return std::max(STAFF_RECHARGE_MIN_PER_CHARGE,
                    static_cast<int>(std::ceil(std::max(0, staff_value) * STAFF_RECHARGE_FRACTION / charges)));
}

// ------------------------------------------------------------------ elements
static const char* kElementNames[] = {"fire", "water", "shadow", "lightning", "holy", "nature", "time", "arcane"};
static const char* kElementLabels[] = {"Fire", "Water", "Shadow", "Lightning", "Holy", "Nature", "Time", "Arcane"};

Element element_of(const std::string& damage_type) {
    std::string dt = lower(trim(damage_type));
    if (dt == "magic" || dt == "arcane") return Element::Arcane;
    for (int i = 0; i < 8; ++i)
        if (dt == kElementNames[i]) return static_cast<Element>(i);
    return Element::None;
}
const char* element_label(Element e) { return e == Element::None ? "" : kElementLabels[static_cast<int>(e)]; }

std::map<Element, double> affinity_for(const std::string& species, const std::string& family) {
    using E = Element;
    const double WEAK = 1.5, VERY_WEAK = 2.0, RESIST = 0.5, IMMUNE = 0.25;
    static const std::map<std::string, std::map<E, double>> fam = {
        {"undead", {{E::Holy, WEAK}, {E::Shadow, RESIST}}},
        {"fiend", {{E::Holy, 1.75}, {E::Shadow, RESIST}}},
        {"aquatic", {{E::Lightning, WEAK}, {E::Water, RESIST}}},
        {"ooze", {{E::Lightning, WEAK}}},
    };
    static const std::map<std::string, std::map<E, double>> sp = {
        {"zombie", {{E::Fire, WEAK}}}, {"zombie_dwarf", {{E::Fire, WEAK}}}, {"mummy", {{E::Fire, VERY_WEAK}}},
        {"skeleton", {{E::Nature, RESIST}}}, {"ghost", {{E::Lightning, RESIST}, {E::Time, WEAK}}},
        {"dread_skull", {{E::Holy, VERY_WEAK}, {E::Shadow, IMMUNE}}}, {"candelabra_wraith", {{E::Water, WEAK}}},
        {"drowned_deckhand", {{E::Lightning, WEAK}, {E::Water, RESIST}}},
        {"brimstone_imp", {{E::Fire, IMMUNE}, {E::Water, WEAK}}}, {"soot_imp", {{E::Fire, RESIST}, {E::Water, WEAK}}},
        {"cobalt_demon", {{E::Fire, RESIST}, {E::Lightning, WEAK}}},
        {"sconce_crawler", {{E::Fire, RESIST}, {E::Water, WEAK}}}, {"tesseract", {{E::Time, WEAK}}},
        {"arch_tesseract", {{E::Time, WEAK}, {E::Arcane, RESIST}}}, {"machine_elf", {{E::Lightning, VERY_WEAK}}},
        {"echo_shade", {{E::Time, WEAK}}}, {"ozone", {{E::Lightning, RESIST}, {E::Water, WEAK}}},
        {"ink_blot", {{E::Fire, WEAK}, {E::Shadow, RESIST}}}, {"quicksilver", {{E::Lightning, VERY_WEAK}}},
        {"cosmic_tear", {{E::Lightning, 1.0}, {E::Time, WEAK}, {E::Arcane, RESIST}}},
        {"seaweed", {{E::Fire, VERY_WEAK}, {E::Nature, RESIST}, {E::Water, RESIST}}},
        {"barnacled_hulk", {{E::Fire, WEAK}}}, {"mushroom", {{E::Fire, WEAK}, {E::Nature, RESIST}}},
        {"red_salamander", {{E::Fire, IMMUNE}, {E::Water, VERY_WEAK}}}, {"yeti", {{E::Fire, WEAK}}},
        {"snow_wolf", {{E::Fire, WEAK}}}, {"penguin", {{E::Fire, WEAK}}}, {"frog", {{E::Lightning, WEAK}}},
        {"lantern_turtle", {{E::Lightning, WEAK}}}, {"crab", {{E::Lightning, WEAK}}}, {"glow_moth", {{E::Fire, WEAK}}},
        {"firefly", {{E::Fire, WEAK}}}, {"chapel_guardian", {{E::Holy, RESIST}, {E::Shadow, WEAK}}},
        {"petrified_golem", {{E::Lightning, RESIST}, {E::Time, WEAK}}},
        {"sea_hag", {{E::Lightning, WEAK}, {E::Water, RESIST}}}, {"forestman", {{E::Fire, WEAK}, {E::Nature, RESIST}}},
        {"hierophant", {{E::Holy, RESIST}, {E::Shadow, WEAK}}}, {"acolyte", {{E::Shadow, WEAK}}},
        {"censer_bearer", {{E::Holy, RESIST}, {E::Water, WEAK}}},
    };
    std::map<E, double> out;
    auto f = fam.find(lower(family));
    if (f != fam.end()) out = f->second;
    auto s = sp.find(species);
    if (s != sp.end())
        for (auto& kv : s->second) out[kv.first] = kv.second;
    for (auto it = out.begin(); it != out.end();) {
        if (std::fabs(it->second - 1.0) <= 1e-9) it = out.erase(it);
        else ++it;
    }
    return out;
}

double elemental_multiplier(const std::string& species, const std::string& family, const std::string& damage_type) {
    Element el = element_of(damage_type);
    if (el == Element::None) return 1.0;
    auto aff = affinity_for(species, family);
    auto it = aff.find(el);
    return it == aff.end() ? 1.0 : it->second;
}

std::vector<ElementalEdge> parse_elemental_edges(const std::vector<std::pair<std::string, std::string>>& stats) {
    std::vector<ElementalEdge> out;
    for (const auto& kv : stats) {
        std::string k = trim(kv.first);
        const std::string suffix = " Damage";
        if (k.size() <= suffix.size() || k.compare(k.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
        std::string word = k.substr(0, k.size() - suffix.size());
        bool alpha = !word.empty();
        for (char c : word) alpha = alpha && std::isalpha(static_cast<unsigned char>(c));
        if (!alpha) continue;
        Element el = element_of(lower(word));
        if (el == Element::None || lower(word) == "magic") continue;
        size_t p, e;
        int lo;
        const std::string& v = kv.second;
        // \+?(\d+)(?:\s*-\s*(\d+))?
        size_t i = 0;
        while (i < v.size() && !std::isdigit(static_cast<unsigned char>(v[i]))) ++i;
        if (i >= v.size()) continue;
        if (!find_int_at(v, i, p, e, lo)) continue;
        int hi = lo;
        size_t q = e;
        while (q < v.size() && std::isspace(static_cast<unsigned char>(v[q]))) ++q;
        if (q < v.size() && v[q] == '-') {
            ++q;
            while (q < v.size() && std::isspace(static_cast<unsigned char>(v[q]))) ++q;
            if (q < v.size() && std::isdigit(static_cast<unsigned char>(v[q]))) hi = std::atoi(v.c_str() + q);
        }
        if (hi >= lo && lo > 0) out.push_back({el, lo, hi});
    }
    return out;
}

std::string fmt_g(double v) { return fmt("%g", v); }

// ------------------------------------------------------------------ blocking
double block_chance(double dex) { return std::max(0.10, std::min(0.85, 0.25 + (dex - BASE_STAT_VALUE) * 0.03)); }

bool is_in_block_arc(float dx_def, float dz_def, float facing_deg, float fx, float fz) {
    float dx = fx - dx_def, dz = fz - dz_def;
    if (std::hypot(dx, dz) <= 1e-4f) return true;
    float diff = wrap_deg(yaw_to(dx, dz) - facing_deg);
    return std::fabs(diff) <= BLOCK_ARC_DEG;
}

float step_raise(float amount, bool raising, float dt) {
    float step = dt / static_cast<float>(SHIELD_RAISE_TIME);
    return raising ? std::min(1.f, amount + step) : std::max(0.f, amount - step);
}

// ------------------------------------------------------------------ currency
static void split_copper(long long t, long long& p, long long& g, long long& s, long long& c) {
    long long rem = std::max(0LL, t);
    p = rem / COPPER_PER_PLATINUM;
    rem %= COPPER_PER_PLATINUM;
    g = rem / COPPER_PER_GOLD;
    rem %= COPPER_PER_GOLD;
    s = rem / COPPER_PER_SILVER;
    c = rem % COPPER_PER_SILVER;
}

std::string format_copper(long long total) {
    long long p, g, s, c;
    split_copper(total, p, g, s, c);
    std::string out;
    bool any = false;
    if (p) { out += std::to_string(p) + "p "; any = true; }
    if (g || any) { out += std::to_string(g) + "g "; any = true; }
    if (s || any) { out += std::to_string(s) + "s "; }
    out += std::to_string(c) + "c";
    return out;
}

std::string format_copper_long(long long total) {
    long long p, g, s, c;
    split_copper(total, p, g, s, c);
    std::vector<std::string> parts;
    if (p) parts.push_back(std::to_string(p) + " platinum");
    if (g) parts.push_back(std::to_string(g) + " gold");
    if (s) parts.push_back(std::to_string(s) + " silver");
    if (c || parts.empty()) parts.push_back(std::to_string(c) + " copper");
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) out += (i ? " " : "") + parts[i];
    return out;
}

int roll_monster_currency_drop(const std::string& species, const std::string& temperament, bool never_engages, PyRandom& rng) {
    if (species == "loot_chest" || never_engages || temperament != "aggressive") return 0;
    if (rng.random() >= CURRENCY_DROP_CHANCE) return 0;
    if (species == "ogre" || species == "ogre_mage") return scale_income(static_cast<double>(rng.randint(15, 25)));
    return scale_income(static_cast<double>(rng.randint(1, 15)));
}

}  // namespace mesa
