// Monsters: species table (data/game/monsters.json: live stats + class attributes of all 67 species) and the
// runtime Monster with AI. Behaviours are line ports of assets/monsters/base.py Monster.update_ai (melee chase /
// wander / flee with corner guard / water rules / death slide) and mage.py (caster kiting with SpellSlot and melee
// fallback). Species whose Python class overrides update_ai with bespoke logic are mapped onto the nearest of the
// archetypes below (see README "Fidelity notes").
#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"
#include "pyrandom.hpp"
#include "spells.hpp"
#include "world.hpp"

namespace mesa {

enum class AiKind { Melee, Kiter, ChaserCaster, Support, Critter, Static };

struct MonsterDef {
    std::string id, name, family, cls;
    int max_hp = 5, attack_damage = 1, level = 1, xp_reward = 10;
    float move_speed = 2.5f, wander_speed = 1.2f, sight_range = 11.f, leash_range = 20.f, attack_range = 1.85f;
    float attack_cooldown = 1.4f, collision_radius = 0.42f, preferred_range = 0, retreat_range = 0;
    bool floats = false, aquatic = false, never_engages = false, reflects_magic = false, temperament_locked = false;
    bool has_melee_fallback = false, has_shield = false, flee_when_alone = false;
    float melee_fallback_range = 2.25f, melee_fallback_cooldown = 1.35f;
    int melee_fallback_damage = 2;
    float flee_speed_multiplier = 1.15f, water_wade = 0.65f, flee_hp_ratio = -1.f;
    float physical_phase_chance = 0, incorporeal_miss_chance = 0, overhead_fx_height = 2.34f;
    std::string spell_id;  // primary SpellSlot spell
    AiKind ai = AiKind::Melee;
    bool indoor_allowed = true;
};

class MonsterDB {
public:
    bool load(const std::string& path, std::string* err = nullptr);
    const MonsterDef* get(const std::string& id) const;
    const std::map<std::string, MonsterDef>& all() const { return defs_; }

private:
    std::map<std::string, MonsterDef> defs_;
};

struct AiOutput {
    int damage = 0;          // melee damage dealt to the current target this frame
    std::string damage_type = "physical";
    CastOutput cast;         // spawned projectiles / hazards / beams
    const SpellDef* support_spell = nullptr;  // utility spell to resolve on the target (heal ally / slow player)
};

struct Monster {
    const MonsterDef* def = nullptr;
    std::string id, temperament = "aggressive";
    float home_x = 0, home_z = 0, x = 0, y = 0, z = 0, vx = 0, vz = 0, facing_deg = 0;
    int hp = 1, level = 1;
    bool engaged = false, removed = false;
    float walk_phase = 0, speed_ratio = 0, hit_flash_timer = 0, attack_cooldown_timer = 0, attack_swing_timer = 0;
    float flee_timer = 0, death_timer = 0, cast_anim_timer = -1;
    bool is_fleeing_combat = false;
    float flee_from_x = 0, flee_from_z = 0, wall_pin_timer = 0;
    std::optional<V2> flee_lock;
    // statuses
    float stop_timer = 0, slow_timer = 0, slow_mult = 1, haste_timer = 0, haste_mult = 1, enrage_timer = 0;
    int enrage_bonus = 0;
    float bless_timer = 0, regen_timer = 0, regen_accum = 0, heal_fx_timer = 0, turn_timer = 0;
    int bless_bonus = 0, regen_tick_hp = 0;
    // allies / summons
    bool is_player_ally = false, is_summoned = false, is_mercenary = false;
    float summon_lifetime = -1, materialize_timer = 0, dissipate_timer = 0;
    bool dissipating = false;
    std::string target_id;  // ally: current enemy
    int formation_slot = 0;
    std::optional<SpellSlot> spell;
    PyRandom rng;
    float wander_x = 0, wander_z = 0, wander_wait = 1;
    float support_timer = 3.f;
    // tomb bookkeeping
    std::string tomb_room;
    bool is_trap = false, is_locked = false;

    static Monster spawn(const MonsterDef& d, const SpellDB& spells, const std::string& id, float x, float y, float z,
                         const std::string& temperament, float facing, uint64_t seed);
    bool alive() const { return hp > 0; }
    bool stopped() const { return stop_timer > 0; }
    int max_hp() const { return def->max_hp; }
    float slow_factor() const { return slow_timer > 0 ? slow_mult : 1.f; }
    float water_speed_multiplier(const IWorld& w, float px, float pz) const;
    std::pair<int, bool> take_damage(int amount, float from_x, float from_z, float knockback);
    void trigger_flee(float fx, float fz, float duration = 4.5f);
    bool magic_exhausted() const { return spell && spell->is_depleted(); }
    bool melee_fallback() const { return def->has_melee_fallback && magic_exhausted(); }
    void tick_statuses(float dt);
    int heal(int amount);
    // Advance AI toward/away from a target (the player, or for allies the chosen enemy). `peers` lets allies hold
    // formation. Returns melee damage dealt this frame plus any spell output.
    AiOutput update_ai(float dt, float tx, float tz, float ty, const IWorld& w, bool target_alive);
    void update_follow(float dt, float lx, float lz, float leader_facing, const IWorld& w);

private:
    AiOutput update_melee(float dt, float px, float pz, const IWorld& w, bool alive_t, bool allow_cast);
    AiOutput update_kiter(float dt, float px, float pz, float py, const IWorld& w, bool alive_t);
    bool death_tick(float dt, const IWorld& w);
    void wander(float dt, float& wish_x, float& wish_z, float& target_speed);
    void integrate(float dt, float wish_x, float wish_z, float target_speed, const IWorld& w, bool strict_water);
    std::tuple<bool, float, float, float, float> step_flee(float dt, float wx, float wz, float speed, const IWorld& w);
};

}  // namespace mesa
