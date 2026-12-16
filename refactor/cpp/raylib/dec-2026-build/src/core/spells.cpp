#include "spells.hpp"

#include <cmath>

namespace mesa {

static Rgb rgb_of(const Json& j, Rgb fb) {
    if (!j.is_array() || j.size() < 3) return fb;
    return {static_cast<unsigned char>(j[0].i()), static_cast<unsigned char>(j[1].i()), static_cast<unsigned char>(j[2].i())};
}

struct SummonInfo {
    const char* id;
    const char* species;
    const char* alt;
    double alt_chance, hostile_chance, lifetime;
};
// From assets/magic/spells.py *Summon* classes (summon_species / alt_summon_species / hostile_chance / duration).
static const SummonInfo kSummons[] = {
    {"apprentice_summon_skeleton", "skeleton", "", 0, 0, 75},
    {"apprentice_summon_zombie", "zombie", "", 0, 0, 75},
    {"adept_summon_werebear", "brown_bear", "", 0, 0, 90},
    {"adept_summon_gargoyle", "chapel_guardian", "", 0, 0, 90},
    {"archmage_summon_fiend", "brimstone_imp", "cobalt_demon", 0.35, 0.5, 90},
    {"archmage_summon_stone_golem", "petrified_golem", "", 0, 0, 105},
    {"wizard_summon_undead_cleric", "undead_cleric", "", 0, 0, 120},
};

bool SpellDB::load(const std::string& path, std::string* err) {
    Json root = Json::load_file(path, err);
    if (!root.is_object()) return false;
    std::map<std::string, int> tiers{{"APPRENTICE", 1}, {"ADEPT", 2}, {"ARCHMAGE", 3}, {"WIZARD", 4}};
    for (const auto& kv : root["magic_catalog"].entries()) {
        const Json& j = kv.second;
        SpellDef s;
        s.id = kv.first;
        s.name = j.get_s("name", s.id);
        s.description = j.get_s("description");
        s.school = j.get_s("school", "projectile");
        s.effect_type = j.get_s("effect_type", "damage");
        s.target_type = j.get_s("target_type", "enemy");
        s.element = j.get_s("element", "arcane");
        s.damage_type = j["damage_type"].str("magic");
        s.rank = j.get_s("rank", "APPRENTICE");
        s.rank_tier = tiers.count(s.rank) ? tiers[s.rank] : 1;
        s.aura_style = j.get_s("aura_style");
        s.ward_element = lower(j.get_s("ward_element"));
        if (s.ward_element.empty() && root["element_overrides"].has(s.id) && s.id.find("ward") != std::string::npos)
            s.ward_element = root["element_overrides"].get_s(s.id);
        s.icon_style = j.get_s("icon_style");
        s.min_damage = j.get_i("min_damage");
        s.max_damage = j.get_i("max_damage");
        s.healing_min = j.get_i("healing_min");
        s.healing_max = j.get_i("healing_max");
        s.damage_bonus = j.get_i("damage_bonus");
        s.max_uses = std::max(1, j.get_i("max_uses", 6));
        s.regen_tick_hp = j.get_i("regen_tick_hp");
        s.cooldown = j["cooldown"].num(1.95);
        s.cast_range = j["cast_range"].num(12.5);
        s.buff_duration = j["buff_duration"].num(0);
        s.cast_fx_duration = j["cast_fx_duration"].num(1.6);
        s.recharge_seconds = j["recharge_seconds"].is_null() ? -1.0 : j["recharge_seconds"].num(10.0);
        s.projectile_speed = j["projectile_speed"].num(9.5);
        s.projectile_radius = j["projectile_radius"].num(0.28);
        s.max_age = j["max_age"].num(2.6);
        s.speed_multiplier = j["speed_multiplier"].num(1.0);
        s.regen_tick_interval = j["regen_tick_interval"].num(0);
        s.zone_radius = j["zone_radius"].num(2.4);
        s.tick_interval = j["tick_interval"].num(1.0);
        s.max_tether_range = j["max_tether_range"].num(17.5);
        s.is_restorative = j.get_b("is_restorative");
        s.is_beneficial = j.has("is_beneficial") ? j.get_b("is_beneficial") : s.effect_type != "debuff";
        s.is_time_stop = s.id == "archmage_stop";
        s.color = rgb_of(j["color_rgb"], s.color);
        s.core = rgb_of(j["core_rgb"], s.core);
        for (const auto& t : j["target_monsters"].items()) s.target_monsters.push_back(t.s());
        for (const auto& t : j["casters"].items()) s.casters.push_back(t.s());
        for (const auto& si : kSummons)
            if (s.id == si.id) {
                s.is_summon = true;
                s.school = "summon";
                s.effect_type = "summon";
                s.target_type = "self";
                s.summon_species = si.species;
                s.summon_lifetime = si.lifetime;
                s.summon_alt = si.alt;
                s.summon_alt_chance = si.alt_chance;
                s.summon_hostile_chance = si.hostile_chance;
            }
        defs_[s.id] = std::move(s);
    }
    for (const auto& t : root["smite_species"].items()) smite_.push_back(t.s());
    return !defs_.empty();
}

const SpellDef* SpellDB::get(const std::string& id) const {
    auto it = defs_.find(id);
    return it == defs_.end() ? nullptr : &it->second;
}

bool SpellDB::is_smite_target(const std::string& sp) const {
    for (const auto& s : smite_)
        if (s == sp) return true;
    return false;
}

CastOutput cast_spell(const SpellDef& s, const std::string& owner_id, const std::string& owner_name, V3 o, V3 t,
                      PyRandom& rng, bool from_player) {
    CastOutput out;
    if (s.school == "hazard") {
        GroundHazard h;
        h.spell_id = s.id;
        h.owner_id = owner_id;
        h.owner_name = owner_name;
        h.damage_type = s.damage_type;
        h.from_player = from_player;
        h.radius = static_cast<float>(s.zone_radius);
        h.tick_interval = static_cast<float>(s.tick_interval);
        h.damage = std::max(1, s.roll_damage(rng));
        h.color = s.color;
        h.core = s.core;
        if (s.buff_duration <= 0) {  // instantaneous radial burst centred on the caster (Archmage's Nova)
            h.pos = {o.x, o.y - 1.0f, o.z};
            h.max_age = 0.6f;
            h.burst = true;
        } else {
            h.pos = t;
            h.max_age = static_cast<float>(s.buff_duration);
        }
        out.hazards.push_back(h);
        return out;
    }
    if (s.school == "channeled") {
        ChanneledBeam b;
        b.spell_id = s.id;
        b.owner_id = owner_id;
        b.owner_name = owner_name;
        b.damage_type = s.damage_type;
        b.origin = o;
        b.target = t;
        b.tick_interval = static_cast<float>(s.tick_interval);
        b.max_age = static_cast<float>(std::max(1.0, s.buff_duration));
        b.max_range = static_cast<float>(s.max_tether_range);
        b.min_damage = s.min_damage;
        b.max_damage = s.max_damage;
        b.from_player = from_player;
        b.color = s.color;
        b.core = s.core;
        out.beams.push_back(b);
        return out;
    }
    // projectile school
    V3 d{t.x - o.x, t.y - o.y, t.z - o.z};
    float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    float inv = 1.f / std::max(1e-4f, dist);
    float spd = static_cast<float>(s.projectile_speed > 0 ? s.projectile_speed : 9.5);
    Projectile p;
    p.spell_id = s.id;
    p.owner_id = owner_id;
    p.owner_name = owner_name;
    p.pos = o;
    p.vel = {d.x * inv * spd, d.y * inv * spd, d.z * inv * spd};
    p.damage = s.roll_damage(rng);
    p.damage_type = s.damage_type;
    p.radius = static_cast<float>(s.projectile_radius);
    p.max_age = static_cast<float>(s.max_age);
    p.from_player = from_player;
    p.color = s.color;
    p.core = s.core;
    if (s.id == "archmage_entropic_decay") {  // slow homing orb: severs 50% of current HP on impact
        p.homing_speed = static_cast<float>(s.projectile_speed);
        p.current_hp_pct = 0.5f;
        p.max_age = 20.f;
        p.radius = 0.45f;
    }
    out.projectiles.push_back(p);
    return out;
}

void SpellSlot::tick(double dt) {
    dt = std::max(0.0, dt);
    if (cooldown_timer > 0) cooldown_timer = std::max(0.0, cooldown_timer - dt);
    if (uses_remaining < max_uses && recharge_seconds > 0) {
        recharge_timer += dt;
        while (recharge_timer >= recharge_seconds && uses_remaining < max_uses) {
            recharge_timer -= recharge_seconds;
            ++uses_remaining;
        }
        if (uses_remaining >= max_uses) recharge_timer = 0;
    }
}

bool SpellSlot::try_consume() {
    if (!can_cast()) return false;
    --uses_remaining;
    cooldown_timer = attack->cooldown;
    ++cast_seq;
    return true;
}

// ------------------------------------------------------------------ player effects
ActiveEffect& PlayerEffects::apply(const SpellDef& s, const std::string& caster, int is_debuff) {
    ActiveEffect e;
    double dur = s.buff_duration > 0 ? s.buff_duration : s.cast_fx_duration;
    e.spell_id = s.id;
    e.name = s.name;
    e.effect_type = s.effect_type;
    e.remaining_s = e.duration_s = dur;
    e.is_debuff = is_debuff < 0 ? (s.effect_type == "debuff" || !s.is_beneficial) : is_debuff != 0;
    e.damage_bonus = s.damage_bonus;
    e.speed_multiplier = s.speed_multiplier;
    e.regen_tick_hp = s.regen_tick_hp;
    e.regen_tick_interval = std::max(0.5, s.regen_tick_interval > 0 ? s.regen_tick_interval : 4.0);
    e.color = s.color;
    e.core = s.core;
    if (!s.icon_style.empty()) e.icon_style = s.icon_style;
    else if (s.effect_type == "regen") e.icon_style = "green_cross";
    else if (s.id.find("bless") != std::string::npos || s.school == "restorative") e.icon_style = "blue_cross";
    else e.icon_style = "red_orb";
    e.aura_style = s.aura_style;
    e.ward_element = s.ward_element;
    e.ward_tier = s.ward_element.empty() ? 0 : s.rank_tier;
    e.is_time_stop = s.is_time_stop;
    e.caster_name = caster;
    active_[s.id] = e;
    return active_[s.id];
}

bool PlayerEffects::cancel_buff(const std::string& id) {
    auto it = active_.find(id);
    if (it == active_.end() || it->second.is_debuff || !it->second.dispellable) return false;
    active_.erase(it);
    return true;
}

std::vector<std::string> PlayerEffects::dispel_all() {
    std::vector<std::string> out;
    for (auto it = active_.begin(); it != active_.end();) {
        if (it->second.dispellable) {
            out.push_back(it->second.name);
            it = active_.erase(it);
        } else {
            ++it;
        }
    }
    return out;
}

bool PlayerEffects::is_stopped() const {
    for (const auto& kv : active_)
        if (kv.second.is_time_stop && kv.second.remaining_s > 0) return true;
    return false;
}

int PlayerEffects::total_damage_bonus() const {
    int s = 0;
    for (const auto& kv : active_) s += kv.second.damage_bonus;
    return s;
}

double PlayerEffects::total_speed_multiplier() const {
    if (is_stopped()) return 0.0;
    double boost = 1.0, slow = 1.0;
    for (const auto& kv : active_) {
        double m = kv.second.speed_multiplier;
        if (m > boost) boost = m;
        else if (m > 0 && m < slow) slow = m;
    }
    return boost * slow;
}

std::pair<int, std::string> PlayerEffects::mitigate_damage(int amount, const std::string& damage_type) const {
    if (amount <= 0) return {0, ""};
    std::string dt = lower(trim(damage_type));
    if (dt.empty()) return {amount, ""};
    int best = 0;
    std::string name;
    for (const auto& kv : active_)
        if (!kv.second.ward_element.empty() && kv.second.ward_element == dt && kv.second.ward_tier > best) {
            best = kv.second.ward_tier;
            name = kv.second.name;
        }
    if (best <= 0) return {amount, ""};
    double red = std::min(0.75, 0.25 * best);
    return {std::max(0, static_cast<int>(amount * (1.0 - red) + 1e-9)), name};
}

std::pair<int, std::vector<std::string>> PlayerEffects::tick(double dt) {
    dt = std::clamp(dt, 0.0, 0.25);
    int regen = 0;
    std::vector<std::string> expired;
    for (auto it = active_.begin(); it != active_.end();) {
        ActiveEffect& e = it->second;
        e.remaining_s = std::max(0.0, e.remaining_s - dt);
        if (e.regen_tick_hp > 0 && e.remaining_s > 0) {
            e.regen_accum += dt;
            while (e.regen_accum >= e.regen_tick_interval) {
                e.regen_accum -= e.regen_tick_interval;
                regen += e.regen_tick_hp;
            }
        }
        if (e.remaining_s <= 0) {
            expired.push_back(e.name);
            it = active_.erase(it);
        } else {
            ++it;
        }
    }
    return {regen, expired};
}

}  // namespace mesa
