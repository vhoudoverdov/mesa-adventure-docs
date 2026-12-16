#include "monsters.hpp"

#include <cmath>

#include "mathx.hpp"

namespace mesa {

static constexpr float kTau = 6.28318530717958647692f;

bool MonsterDB::load(const std::string& path, std::string* err) {
    Json root = Json::load_file(path, err);
    if (!root.is_object()) return false;
    for (const auto& kv : root.entries()) {
        const Json& j = kv.second;
        const Json& a = j["attrs"];
        MonsterDef d;
        d.id = kv.first;
        d.name = j.get_s("name", a.get_s("name", d.id));
        d.cls = j.get_s("class");
        d.family = a.get_s("family", j.get_s("family_class", "generic"));
        d.max_hp = std::max(1, j.get_i("max_hp", 5));
        d.attack_damage = j.get_i("attack_damage", 1);
        d.level = j.get_i("level", 1);
        d.xp_reward = j.get_i("xp_reward", 10);
        d.move_speed = j.get_f("move_speed", 2.5f);
        d.wander_speed = j.get_f("wander_speed", 1.2f);
        d.sight_range = j.get_f("sight_range", 11.f);
        d.leash_range = j.get_f("leash_range", 20.f);
        d.attack_range = j.get_f("attack_range", 1.85f);
        d.attack_cooldown = j.get_f("attack_cooldown", 1.4f);
        d.collision_radius = j.get_f("collision_radius", 0.42f);
        d.preferred_range = j["preferred_range"].f(0.f);
        d.retreat_range = j["retreat_range"].f(0.f);
        d.has_shield = j.get_b("has_shield_equipped");
        d.temperament_locked = j.get_b("temperament_locked");
        d.floats = a.get_b("floats");
        d.aquatic = a.get_b("aquatic");
        d.never_engages = a.get_b("never_engages");
        d.reflects_magic = a.get_b("reflects_magic");
        d.has_melee_fallback = a.get_b("has_melee_fallback_weapon");
        d.melee_fallback_range = a.get_f("melee_fallback_range", 2.25f);
        d.melee_fallback_damage = a.get_i("melee_fallback_damage", 2);
        d.melee_fallback_cooldown = a.get_f("melee_fallback_cooldown", 1.35f);
        d.flee_speed_multiplier = a.get_f("flee_speed_multiplier", 1.15f);
        d.water_wade = a.get_f("WATER_WADE_SPEED_MULTIPLIER", 0.65f);
        d.flee_hp_ratio = a["flee_hp_ratio"].is_number() ? a.get_f("flee_hp_ratio") : -1.f;
        d.flee_when_alone = a.get_b("flee_when_alone");
        d.physical_phase_chance = a.get_f("physical_phase_chance");
        d.incorporeal_miss_chance = a.get_f("incorporeal_miss_chance");
        d.overhead_fx_height = a.get_f("overhead_fx_height", 2.34f);
        d.indoor_allowed = a.get_b("indoor_allowed", true);
        const Json& slot = j["spell_slot"];
        if (slot.is_object()) d.spell_id = slot["attack"].get_s("id");
        if (d.id == "loot_chest") d.ai = AiKind::Static;
        else if (d.never_engages || d.family == "critter") d.ai = AiKind::Critter;
        else if (!d.spell_id.empty() && d.preferred_range > 0) d.ai = AiKind::Kiter;
        else if (!d.spell_id.empty()) d.ai = AiKind::ChaserCaster;
        else if (d.attack_damage <= 0) d.ai = AiKind::Support;
        else d.ai = AiKind::Melee;
        defs_[d.id] = std::move(d);
    }
    return !defs_.empty();
}

const MonsterDef* MonsterDB::get(const std::string& id) const {
    auto it = defs_.find(id);
    return it == defs_.end() ? nullptr : &it->second;
}

static uint64_t fnv1a(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

Monster Monster::spawn(const MonsterDef& d, const SpellDB& spells, const std::string& id, float x, float y, float z,
                       const std::string& temperament, float facing, uint64_t seed) {
    Monster m;
    m.def = &d;
    m.id = id;
    m.temperament = d.ai == AiKind::Critter ? "passive" : (d.temperament_locked && !d.spell_id.empty() ? "aggressive" : temperament);
    m.home_x = m.x = x;
    m.home_z = m.z = z;
    m.y = y;
    m.facing_deg = facing;
    m.hp = d.max_hp;
    m.level = d.level;
    m.rng.seed(seed ^ (fnv1a(id) & 0xffffffffULL));
    m.wander_x = x;
    m.wander_z = z;
    m.wander_wait = static_cast<float>(m.rng.uniform(0.8, 2.6));
    if (!d.spell_id.empty())
        if (const SpellDef* s = spells.get(d.spell_id)) m.spell.emplace(s);
    if (d.ai == AiKind::Support) {
        const char* sid = d.id == "machine_elf" ? "adept_slow" : "apprentice_heal";
        if (const SpellDef* s = spells.get(sid)) m.spell.emplace(s);
    }
    return m;
}

float Monster::water_speed_multiplier(const IWorld& w, float px, float pz) const {
    float slow = slow_factor();
    if (def->floats || def->aquatic) return slow;
    return (w.sample_ground(px, pz, y).water ? def->water_wade : 1.f) * slow;
}

std::pair<int, bool> Monster::take_damage(int amount, float from_x, float from_z, float knockback) {
    if (!alive()) return {0, false};
    int dmg = std::max(1, amount);
    int actual = std::min(hp, dmg);
    hp -= actual;
    engaged = def->ai != AiKind::Critter;
    hit_flash_timer = 0.24f;
    float dx = x - from_x, dz = z - from_z, dist = std::hypot(dx, dz);
    bool killed = hp <= 0;
    if (killed) {
        stop_timer = 0;
        death_timer = 0;
        speed_ratio = 0;
    }
    if (stopped()) {
        vx = vz = 0;
    } else if (dist > 1e-4f) {
        vx = dx / dist * knockback;
        vz = dz / dist * knockback;
    }
    if (def->ai == AiKind::Critter && !killed) trigger_flee(from_x, from_z, 4.5f);
    return {actual, killed};
}

void Monster::trigger_flee(float fx, float fz, float duration) {
    if (!alive()) return;
    engaged = false;
    flee_timer = std::max(flee_timer, duration);
    flee_from_x = fx;
    flee_from_z = fz;
}

int Monster::heal(int amount) {
    if (!alive() || amount <= 0) return 0;
    int before = hp;
    hp = std::min(def->max_hp, hp + amount);
    heal_fx_timer = 1.6f;
    return hp - before;
}

void Monster::tick_statuses(float dt) {
    auto dec = [dt](float& t) {
        if (t > 0) t = std::max(0.f, t - dt);
    };
    dec(stop_timer);
    dec(slow_timer);
    dec(haste_timer);
    dec(enrage_timer);
    dec(bless_timer);
    dec(heal_fx_timer);
    dec(turn_timer);
    if (regen_timer > 0) {
        regen_timer = std::max(0.f, regen_timer - dt);
        regen_accum += dt;
        while (regen_accum >= 4.f) {
            regen_accum -= 4.f;
            heal(regen_tick_hp);
        }
    }
    if (materialize_timer > 0) materialize_timer = std::max(0.f, materialize_timer - dt);
    if (summon_lifetime > 0) {
        summon_lifetime -= dt;
        if (summon_lifetime <= 0 && !dissipating) {
            dissipating = true;
            dissipate_timer = 0.9f;
        }
    }
    if (dissipating) {
        dissipate_timer -= dt;
        if (dissipate_timer <= 0) removed = true;
    }
}

bool Monster::death_tick(float dt, const IWorld& w) {
    if (alive()) return false;
    death_timer += dt;
    if (death_timer < 0.30f) {
        float nx = x + vx * dt, nz = z + vz * dt;
        w.resolve(nx, nz, def->collision_radius, y);
        x = nx;
        z = nz;
        y = w.sample_ground(x, z, y).y;
        float damp = std::exp(-8.f * dt);
        vx *= damp;
        vz *= damp;
    }
    if (death_timer >= 1.25f) removed = true;
    return true;
}

std::tuple<bool, float, float, float, float> Monster::step_flee(float dt, float wish_x, float wish_z, float speed, const IWorld& w) {
    float dir_x = wish_x, dir_z = wish_z;
    if (flee_lock) {
        dir_x = flee_lock->x;
        dir_z = flee_lock->z;
    }
    float step_d = std::max(1e-4f, speed * dt);
    float rx = x + dir_x * step_d, rz = z + dir_z * step_d;
    w.resolve(rx, rz, def->collision_radius, y);
    float actual = std::hypot(rx - x, rz - z);
    if (actual >= step_d * 0.35f) {
        wall_pin_timer = std::max(0.f, wall_pin_timer - dt * 2.f);
        return {false, rx, rz, dir_x, dir_z};
    }
    wall_pin_timer += dt;
    if (wall_pin_timer < 0.12f) return {false, rx, rz, dir_x, dir_z};
    wall_pin_timer = 0;
    if (rng.random() < 0.5) {
        flee_lock.reset();
        return {true, x, z, dir_x, dir_z};
    }
    float probe = std::max(0.75f, speed * 0.35f);
    float cands[4][2] = {{-wish_z, wish_x},
                         {wish_z, -wish_x},
                         {-wish_z * 0.8f + wish_x * 0.6f, wish_x * 0.8f + wish_z * 0.6f},
                         {wish_z * 0.8f + wish_x * 0.6f, -wish_x * 0.8f + wish_z * 0.6f}};
    std::optional<V2> best;
    float best_clear = 0;
    for (auto& c : cands) {
        float cl = std::max(1e-4f, std::hypot(c[0], c[1]));
        float ux = c[0] / cl, uz = c[1] / cl;
        float px = x + ux * probe, pz = z + uz * probe;
        w.resolve(px, pz, def->collision_radius, y);
        float clear = std::hypot(px - x, pz - z);
        if (clear > best_clear) {
            best_clear = clear;
            best = V2{ux, uz};
        }
    }
    if (best && best_clear >= probe * 0.45f) {
        flee_lock = best;
        float tx = x + best->x * step_d, tz = z + best->z * step_d;
        w.resolve(tx, tz, def->collision_radius, y);
        return {false, tx, tz, best->x, best->z};
    }
    flee_lock.reset();
    return {true, x, z, dir_x, dir_z};
}

void Monster::wander(float dt, float& wish_x, float& wish_z, float& target_speed) {
    float wdx = wander_x - x, wdz = wander_z - z, wdist = std::hypot(wdx, wdz);
    if (wdist < 0.65f) {
        wander_wait -= dt;
        if (wander_wait <= 0) {
            float ang = static_cast<float>(rng.uniform(0.0, 2.0 * kPi));
            float rad = static_cast<float>(rng.uniform(1.2, 4.2));
            wander_x = home_x + std::cos(ang) * rad;
            wander_z = home_z + std::sin(ang) * rad;
            wander_wait = static_cast<float>(rng.uniform(1.8, 4.5));
        }
    } else {
        wish_x = wdx / wdist;
        wish_z = wdz / wdist;
        target_speed = def->wander_speed;
        float tgt = std::atan2(wish_x, wish_z) * kRad2Deg;
        float diff = wrap_deg(tgt - facing_deg);
        facing_deg = wrap_deg(facing_deg + diff * (1.f - std::exp(-7.f * dt)));
    }
}

void Monster::integrate(float dt, float wish_x, float wish_z, float target_speed, const IWorld& w, bool strict_water) {
    float blend = 1.f - std::exp(-7.5f * dt);
    vx += (wish_x * target_speed - vx) * blend;
    vz += (wish_z * target_speed - vz) * blend;
    float nx = x + vx * dt, nz = z + vz * dt;
    w.resolve(nx, nz, def->collision_radius, y);
    GroundSample g = w.sample_ground(nx, nz, y);
    bool blocked;
    if (strict_water) {
        blocked = g.water;
    } else {
        bool shallow = w.high_tide() || (g.water && g.y >= -0.35f);
        if (def->floats) blocked = false;
        else if (def->aquatic) blocked = !g.water;
        else blocked = g.water && !shallow;
    }
    if (blocked || std::fabs(g.y - y) > 0.95f) {
        nx = x;
        nz = z;
        vx *= -0.25f;
        vz *= -0.25f;
        g = w.sample_ground(nx, nz, y);
        if (!engaged) {
            wander_x = home_x;
            wander_z = home_z;
        }
    }
    x = nx;
    y = g.y;
    z = nz;
    float h = std::hypot(vx, vz);
    speed_ratio = std::min(1.f, h / std::max(0.5f, def->move_speed));
    if (h > 0.2f) {
        walk_phase = std::fmod(walk_phase + dt * (4.5f + h * 1.65f), kTau);
    } else {
        float wr = std::fmod(walk_phase + kPi, kTau);
        if (wr < 0) wr += kTau;
        walk_phase = (wr - kPi) * std::exp(-6.f * dt);
    }
}

AiOutput Monster::update_melee(float dt, float px, float pz, const IWorld& w, bool alive_t, bool allow_cast) {
    AiOutput out;
    if (attack_cooldown_timer > 0) attack_cooldown_timer = std::max(0.f, attack_cooldown_timer - dt);
    if (attack_swing_timer > 0) attack_swing_timer = std::max(0.f, attack_swing_timer - dt);
    if (flee_timer > 0) flee_timer = std::max(0.f, flee_timer - dt);
    if (death_tick(dt, w)) return out;
    float dx = px - x, dz = pz - z, dist = std::hypot(dx, dz);
    float dist_home = std::hypot(x - home_x, z - home_z);
    if (def->never_engages) engaged = false;
    else if (is_fleeing_combat && flee_timer > 0) engaged = false;
    else if (alive_t && (temperament == "aggressive" || is_player_ally) && dist <= def->sight_range) engaged = true;
    else if (!alive_t || dist > def->leash_range || (!is_player_ally && dist_home > def->leash_range * 1.4f)) engaged = false;
    float wish_x = 0, wish_z = 0, target_speed = 0;
    if (flee_timer > 0 && !engaged) {
        float fx = x - flee_from_x, fz = z - flee_from_z, fd = std::hypot(fx, fz);
        if (fd < 1e-4f) { fx = 1; fz = 0; fd = 1; }
        wish_x = fx / fd;
        wish_z = fz / fd;
        float spd = def->move_speed * def->flee_speed_multiplier * water_speed_multiplier(w, x, z);
        auto [halt, rx, rz, ux, uz] = step_flee(dt, wish_x, wish_z, spd, w);
        (void)rx;
        (void)rz;
        if (halt) {
            flee_timer = 0;
            is_fleeing_combat = false;
            flee_lock.reset();
            vx = vz = 0;
            wish_x = wish_z = 0;
            if (!def->never_engages && alive_t && dist <= def->leash_range) engaged = true;
        } else {
            wish_x = ux;
            wish_z = uz;
            target_speed = def->move_speed * def->flee_speed_multiplier;
            facing_deg = std::atan2(wish_x, wish_z) * kRad2Deg;
        }
    } else if (engaged && alive_t) {
        flee_lock.reset();
        wall_pin_timer = 0;
        bool fb = melee_fallback();
        float eff_range = fb ? def->melee_fallback_range : (def->ai == AiKind::ChaserCaster ? std::min(def->attack_range, 2.4f) : def->attack_range);
        if (def->ai == AiKind::ChaserCaster && def->attack_range <= 2.6f) eff_range = def->attack_range;
        float eff_cd = fb ? def->melee_fallback_cooldown : def->attack_cooldown;
        int eff_dmg = fb ? def->melee_fallback_damage : std::max(1, def->attack_damage);
        if (dist > 1e-4f) facing_deg = std::atan2(dx, dz) * kRad2Deg;
        if (dist > eff_range * 0.86f) {
            wish_x = dx / std::max(1e-4f, dist);
            wish_z = dz / std::max(1e-4f, dist);
            target_speed = def->move_speed * (haste_timer > 0 ? haste_mult : 1.f);
        }
        if (dist <= eff_range && attack_cooldown_timer <= 0 && def->attack_damage > 0) {
            attack_cooldown_timer = eff_cd;
            attack_swing_timer = 0.30f;
            out.damage = eff_dmg + (enrage_timer > 0 ? enrage_bonus : 0) + (bless_timer > 0 ? bless_bonus : 0);
        } else if (allow_cast && spell && spell->can_cast() && dist > 3.0f && dist <= static_cast<float>(spell->attack->cast_range)) {
            // spell-slinging bruisers (Tesseracts, Seaweed): ranged volley while closing the distance
            float inv = 1.f / std::max(1e-4f, dist);
            V3 o{x + dx * inv * 0.55f, y + 1.18f, z + dz * inv * 0.55f};
            V3 t{px, w.sample_ground(px, pz, y).y + 0.95f, pz};
            if (spell->try_consume()) {
                out.cast = cast_spell(*spell->attack, id, def->name, o, t, rng, false);
                attack_swing_timer = 0.38f;
                cast_anim_timer = 0;
            }
        }
    } else {
        wander(dt, wish_x, wish_z, target_speed);
    }
    target_speed *= water_speed_multiplier(w, x, z);
    integrate(dt, wish_x, wish_z, target_speed, w, false);
    return out;
}

AiOutput Monster::update_kiter(float dt, float px, float pz, float py, const IWorld& w, bool alive_t) {
    (void)py;
    AiOutput out;
    if (attack_swing_timer > 0) attack_swing_timer = std::max(0.f, attack_swing_timer - dt);
    if (alive() && melee_fallback()) return update_melee(dt, px, pz, w, alive_t, false);
    attack_cooldown_timer = spell ? static_cast<float>(spell->cooldown_timer) : 0.f;
    if (death_tick(dt, w)) return out;
    float dx = px - x, dz = pz - z, dist = std::hypot(dx, dz);
    float dist_home = std::hypot(x - home_x, z - home_z);
    if (alive_t && (temperament == "aggressive" || is_player_ally) && dist <= def->sight_range) engaged = true;
    else if (!alive_t || dist > def->leash_range || (!is_player_ally && dist_home > def->leash_range * 1.4f)) engaged = false;
    float wish_x = 0, wish_z = 0, target_speed = 0;
    float pref = def->preferred_range > 0 ? def->preferred_range : 8.f;
    float retreat = def->retreat_range > 0 ? def->retreat_range : 4.2f;
    float cast_range = spell ? static_cast<float>(spell->attack->cast_range) : def->attack_range;
    if (engaged && alive_t) {
        if (dist > 1e-4f) facing_deg = std::atan2(dx, dz) * kRad2Deg;
        float inv = 1.f / std::max(1e-4f, dist);
        float dir_x = dx * inv, dir_z = dz * inv;
        bool depleted = !spell || spell->is_depleted();
        if (dist > pref && !depleted) {
            wish_x = dir_x;
            wish_z = dir_z;
            target_speed = def->move_speed;
        } else if (dist < retreat || (depleted && dist < pref)) {
            wish_x = -dir_x;
            wish_z = -dir_z;
            target_speed = def->move_speed * 0.72f;
        }
        if (spell && dist <= cast_range && spell->can_cast()) {
            if (def->ai == AiKind::Support) {
                support_timer -= dt;
                if (support_timer <= 0 && spell->try_consume()) {
                    out.support_spell = spell->attack;
                    support_timer = static_cast<float>(rng.uniform(4.0, 7.0));
                    attack_swing_timer = 0.38f;
                    cast_anim_timer = 0;
                }
            } else {
                V3 o{x + dir_x * 0.55f, y + 1.18f, z + dir_z * 0.55f};
                V3 t{px, w.sample_ground(px, pz, y).y + 0.95f, pz};
                if (spell->try_consume()) {
                    out.cast = cast_spell(*spell->attack, id, def->name, o, t, rng, false);
                    attack_swing_timer = 0.38f;
                    attack_cooldown_timer = static_cast<float>(spell->cooldown_timer);
                    cast_anim_timer = 0;
                }
            }
        }
    } else {
        wander(dt, wish_x, wish_z, target_speed);
    }
    integrate(dt, wish_x, wish_z, target_speed * slow_factor(), w, !def->floats);
    return out;
}

AiOutput Monster::update_ai(float dt, float tx, float tz, float ty, const IWorld& w, bool target_alive) {
    dt = std::min(dt, 0.05f);
    if (hit_flash_timer > 0) hit_flash_timer = std::max(0.f, hit_flash_timer - dt);
    if (cast_anim_timer >= 0) {
        cast_anim_timer += dt;
        if (cast_anim_timer > 0.449f) cast_anim_timer = -1;
    }
    tick_statuses(dt);
    if (spell) spell->tick(dt);
    if (stopped()) {
        vx = vz = 0;
        return {};
    }
    if (turn_timer > 0 && alive()) {  // Turn Undead: flee from the turner
        flee_timer = std::max(flee_timer, 0.2f);
        engaged = false;
    }
    switch (def->ai) {
        case AiKind::Static: {
            AiOutput o;
            if (hit_flash_timer > 0) hit_flash_timer = std::max(0.f, hit_flash_timer - dt);
            death_tick(dt, w);
            return o;
        }
        case AiKind::Kiter:
        case AiKind::Support: return update_kiter(dt, tx, tz, ty, w, target_alive);
        case AiKind::ChaserCaster: return update_melee(dt, tx, tz, w, target_alive, true);
        case AiKind::Critter:
        case AiKind::Melee:
        default: return update_melee(dt, tx, tz, w, target_alive, false);
    }
}

// Port of update_follower_follow + compute_follower_follow_step (simplified formation seek).
void Monster::update_follow(float dt, float lx, float lz, float leader_facing, const IWorld& w) {
    dt = std::min(dt, 0.05f);
    if (hit_flash_timer > 0) hit_flash_timer = std::max(0.f, hit_flash_timer - dt);
    tick_statuses(dt);
    if (spell) spell->tick(dt);
    if (stopped() || !alive()) {
        vx = vz = 0;
        if (!alive()) death_tick(dt, w);
        return;
    }
    if (attack_cooldown_timer > 0) attack_cooldown_timer = std::max(0.f, attack_cooldown_timer - dt);
    if (attack_swing_timer > 0) attack_swing_timer = std::max(0.f, attack_swing_timer - dt);
    static const float kForm[8][2] = {{1.35f, -1.35f}, {1.35f, 1.35f}, {-1.35f, -1.45f}, {-1.35f, 1.45f},
                                      {0.05f, -2.35f}, {0.05f, 2.35f}, {-2.35f, -0.05f}, {2.35f, 0.05f}};
    const float* f = kForm[formation_slot % 8];
    float yr = leader_facing * kDeg2Rad;
    float fx = std::sin(yr), fz = std::cos(yr), rx = std::cos(yr), rz = -std::sin(yr);
    float gx = lx - fx * (2.2f - f[0] * 0.6f) + rx * f[1], gz = lz - fz * (2.2f - f[0] * 0.6f) + rz * f[1];
    float dp = std::hypot(lx - x, lz - z);
    float actual_step = 0;
    if (dp > 22.f) {
        float nx = gx, nz = gz;
        w.resolve(nx, nz, def->collision_radius, y);
        x = nx;
        z = nz;
    } else {
        float ddx = gx - x, ddz = gz - z, dd = std::hypot(ddx, ddz);
        if (dd > 0.45f) {
            float spd = def->move_speed * (dp > 6.f ? 1.6f : 1.05f) * std::min(1.f, dd / 1.2f + 0.35f);
            spd *= water_speed_multiplier(w, x, z);
            float step = std::min(dd, spd * dt);
            float nx = x + ddx / dd * step, nz = z + ddz / dd * step;
            w.resolve(nx, nz, def->collision_radius, y);
            GroundSample g = w.sample_ground(nx, nz, y);
            bool shallow = w.high_tide() || (g.water && g.y >= -0.35f);
            bool blocked = def->floats ? false : (def->aquatic ? !g.water : (g.water && !shallow));
            if (!blocked && std::fabs(g.y - y) <= 0.95f) {
                actual_step = std::hypot(nx - x, nz - z);
                x = nx;
                z = nz;
            }
            facing_deg = std::atan2(ddx, ddz) * kRad2Deg;
        } else {
            float diff = wrap_deg(leader_facing - facing_deg);
            facing_deg = wrap_deg(facing_deg + diff * (1.f - std::exp(-4.f * dt)));
        }
    }
    y = w.sample_ground(x, z, y).y;
    home_x = x;
    home_z = z;
    float spd_now = actual_step / std::max(1e-3f, dt);
    if (spd_now > 0.16f) {
        float tsr = std::min(1.f, spd_now / std::max(0.5f, def->move_speed));
        speed_ratio += (tsr - speed_ratio) * (1.f - std::exp(-10.f * dt));
        walk_phase = std::fmod(walk_phase + dt * (4.f + spd_now * 1.55f), kTau);
    } else {
        speed_ratio = std::max(0.f, speed_ratio - dt * 6.5f);
    }
}

}  // namespace mesa
