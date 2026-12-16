// Spells: catalog (data/game/spells.json, exported from assets/magic MAGIC_CATALOG), SpellSlot charges/cooldown/
// recharge (exact port), projectile / ground-hazard / channeled-beam runtime records, and the player's active
// effect tracker (port of core/player_effects.py: wards 25/50/75%, regen ticks, speed/damage stacking, Stop).
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"
#include "mathx.hpp"
#include "pyrandom.hpp"

namespace mesa {

struct Rgb {
    unsigned char r = 255, g = 255, b = 255;
};

struct SpellDef {
    std::string id, name, description, school = "projectile", effect_type = "damage", target_type = "enemy";
    std::string element = "arcane", damage_type = "magic", rank = "APPRENTICE", aura_style, ward_element, icon_style;
    int rank_tier = 1;
    int min_damage = 0, max_damage = 0, healing_min = 0, healing_max = 0, damage_bonus = 0;
    int max_uses = 6, regen_tick_hp = 0;
    double cooldown = 1.95, cast_range = 12.5, buff_duration = 0, cast_fx_duration = 1.6;
    double recharge_seconds = 10.0;  // <0: never recharges
    double projectile_speed = 9.5, projectile_radius = 0.28, max_age = 2.6, speed_multiplier = 1.0;
    double regen_tick_interval = 0, zone_radius = 2.4, tick_interval = 1.0, max_tether_range = 17.5;
    bool is_restorative = false, is_beneficial = true, is_time_stop = false, is_summon = false;
    std::string summon_species;  // for summon spells
    std::string summon_alt;
    double summon_alt_chance = 0, summon_hostile_chance = 0;
    double summon_lifetime = 75.0;
    Rgb color{168, 92, 255}, core{242, 224, 255};
    std::vector<std::string> target_monsters, casters;
    int roll_damage(PyRandom& r) const { return max_damage <= 0 ? 0 : static_cast<int>(r.randint(min_damage, std::max(min_damage, max_damage))); }
    int roll_heal(PyRandom& r) const { return healing_max <= 0 ? 0 : static_cast<int>(r.randint(healing_min, std::max(healing_min, healing_max))); }
};

class SpellDB {
public:
    bool load(const std::string& path, std::string* err = nullptr);
    const SpellDef* get(const std::string& id) const;
    const std::map<std::string, SpellDef>& all() const { return defs_; }
    bool is_smite_target(const std::string& species) const;

private:
    std::map<std::string, SpellDef> defs_;
    std::vector<std::string> smite_;
};

struct Projectile {
    std::string spell_id, owner_id, owner_name, damage_type = "magic";
    V3 pos, vel;
    int damage = 1;
    float radius = 0.28f, age = 0, max_age = 2.6f;
    bool alive = true, from_player = false, from_ally = false;
    float gravity = 0, homing_speed = 0, current_hp_pct = 0;
    Rgb color, core;
    std::string target_id;  // homing target (monster id or "player")
};

struct GroundHazard {
    std::string spell_id, owner_id, owner_name, damage_type = "shadow";
    V3 pos;
    float radius = 2.4f, tick_interval = 1.0f, age = 0, max_age = 10.f, tick_timer = 0;
    int damage = 2;
    bool alive = true, from_player = false, burst = false;
    Rgb color{14, 10, 22}, core{106, 54, 178};
};

struct ChanneledBeam {
    std::string spell_id, owner_id, owner_name, target_id, damage_type = "lightning";
    V3 origin, target;
    float tick_interval = 1.0f, tick_timer = 0, age = 0, max_age = 5.f, max_range = 17.5f;
    int min_damage = 3, max_damage = 4;
    bool alive = true, from_player = false;
    Rgb color{140, 200, 255}, core{235, 245, 255};
};

struct CastOutput {
    std::vector<Projectile> projectiles;
    std::vector<GroundHazard> hazards;
    std::vector<ChanneledBeam> beams;
};

// Spawn the projectiles / hazards / beams for a damage spell (port of MagicAttack.cast for each school).
CastOutput cast_spell(const SpellDef& s, const std::string& owner_id, const std::string& owner_name, V3 origin, V3 target,
                      PyRandom& rng, bool from_player);

struct SpellSlot {
    const SpellDef* attack = nullptr;
    int max_uses = 1, uses_remaining = 1;
    double recharge_seconds = -1, cooldown_timer = 0, recharge_timer = 0;
    int cast_seq = 0;
    SpellSlot() = default;
    explicit SpellSlot(const SpellDef* s) : attack(s) {
        max_uses = std::max(1, s ? s->max_uses : 1);
        uses_remaining = max_uses;
        recharge_seconds = s ? s->recharge_seconds : -1;
    }
    bool can_cast() const { return attack && uses_remaining > 0 && cooldown_timer <= 0; }
    bool is_depleted() const { return uses_remaining <= 0; }
    void tick(double dt);
    bool try_consume();
    void restore() {
        uses_remaining = max_uses;
        recharge_timer = 0;
    }
};

struct ActiveEffect {
    std::string spell_id, name, effect_type, ward_element, aura_style, icon_style, caster_name;
    double remaining_s = 0, duration_s = 0;
    bool dispellable = true, is_debuff = false, is_time_stop = false;
    int damage_bonus = 0, regen_tick_hp = 0, ward_tier = 0;
    double speed_multiplier = 1.0, regen_tick_interval = 4.0, regen_accum = 0;
    Rgb color, core;
};

class PlayerEffects {
public:
    ActiveEffect& apply(const SpellDef& s, const std::string& caster_name = "", int is_debuff = -1);
    bool cancel_buff(const std::string& id);
    std::vector<std::string> dispel_all();
    bool has(const std::string& id) const { return active_.count(id) > 0; }
    bool is_stopped() const;
    int total_damage_bonus() const;
    double total_speed_multiplier() const;
    std::pair<int, std::string> mitigate_damage(int amount, const std::string& damage_type) const;
    std::pair<int, std::vector<std::string>> tick(double dt);
    const std::map<std::string, ActiveEffect>& active() const { return active_; }
    void clear() { active_.clear(); }

private:
    std::map<std::string, ActiveEffect> active_;
};

}  // namespace mesa
