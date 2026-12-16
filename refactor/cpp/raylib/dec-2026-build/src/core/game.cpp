#include "game.hpp"

#include <algorithm>
#include <cmath>

namespace mesa {

static const Rgb kWhite{230, 230, 230}, kGold{255, 214, 96}, kRed{255, 110, 96}, kGreen{120, 230, 140},
    kBlue{130, 190, 255}, kPurple{214, 150, 255}, kGrey{170, 170, 176};

static bool is_physical(const std::string& t) {
    std::string d = lower(trim(t));
    return d.empty() || d == "physical" || d == "slashing" || d == "piercing" || d == "bludgeoning";
}

bool ProfessionProgress::add_xp(int amount) {
    xp += std::max(0, amount);
    bool lv = false;
    while (xp >= next_level_xp()) {
        xp -= next_level_xp();
        ++level;
        lv = true;
    }
    return lv;
}

std::vector<TombDungeonLayout> load_tomb_layouts(const Json& meta, const std::string& theme) {
    std::vector<TombDungeonLayout> out;
    for (const auto& lj : meta["tomb_layouts"][theme].items()) {
        TombDungeonLayout L;
        L.theme = theme;
        L.display_name = tomb_display_name(theme);
        L.seed = lj.get_i("seed");
        L.art_file = lj.get_s("file");
        for (const auto& rj : lj["rooms"].items()) {
            TombRoom r;
            r.id = rj.get_i("id");
            r.gx = rj.get_i("gx");
            r.gz = rj.get_i("gz");
            r.depth = rj.get_i("depth");
            r.name = rj.get_s("name");
            r.archetype = rj.get_s("archetype");
            r.center = rj.get_s("center");
            r.puzzle = rj.get_s("puzzle", "none");
            r.hx = rj.get_f("hx", 10);
            r.hz = rj.get_f("hz", 10);
            r.ceil = rj.get_f("ceil", 7);
            for (const auto& d : rj["doors"].entries()) r.doors.emplace_back(d.first, d.second.i());
            for (const auto& p : rj["pillars"].items()) r.pillars.push_back({p[0].f(), p[1].f()});
            for (const auto& p : rj["braziers"].items()) r.braziers.push_back({p[0].f(), p[1].f()});
            if (rj["portal"].is_array()) r.portal = V2{rj["portal"][0].f(), rj["portal"][1].f()};
            for (const auto& o : rj["ores"].items())
                r.ores.push_back({o.get_s("type", o.get_s("deposit_type")), o.get_f("x"), o.get_f("y"), o.get_f("z"),
                                  o.get_f("scale", 1.f), o.get_f("rot", o.get_f("rot_deg"))});
            for (const auto& m : rj["monsters"].items())
                r.monsters.push_back({m.get_s("species"), m.get_s("id"), m.get_s("temperament", "aggressive"), m.get_f("x"),
                                      m.get_f("y"), m.get_f("z"), m.get_f("facing"), m.get_b("locked")});
            L.rooms.push_back(std::move(r));
        }
        out.push_back(std::move(L));
    }
    return out;
}

// ======================================================================= loading
bool Game::load(const std::string& dir, const std::string& art_meta_path, std::string* err) {
    data_dir = dir;
    if (!items.load(dir + "/items.json", err)) return false;
    if (!spells.load(dir + "/spells.json", err)) return false;
    if (!monster_db.load(dir + "/monsters.json", err)) return false;
    if (!overworld.load(dir, err)) return false;
    professions_json = Json::load_file(dir + "/professions.json", err);
    npcs_json = Json::load_file(dir + "/npcs.json", err);
    interiors_json = Json::load_file(dir + "/interior_fields.json", err);
    art_meta = Json::load_file(art_meta_path, err);
    for (const auto& kv : art_meta["tomb_layouts"].entries()) tomb_layouts[kv.first] = load_tomb_layouts(art_meta, kv.first);
    load_recipes();
    loaded_ = true;
    return true;
}

void Game::load_recipes() {
    recipes_.clear();
    for (const auto& d : professions_json["dishes"].items()) {
        Recipe r;
        r.dish_id = d.get_s("id");
        r.name = d.get_s("name");
        r.item_id = d.get_s("item_id", r.dish_id);
        r.rarity = d.get_s("rarity");
        r.heal_hp = d.get_i("heal_hp");
        r.min_level = d.get_i("min_level", 1);
        r.masterwork_hp = d.get_i("masterwork_hp", r.heal_hp);
        r.masterwork_item_id = d.get_s("masterwork_item_id", r.dish_id + "_mw");
        r.masterwork_name = d.get_s("masterwork_name", "Masterwork " + r.name);
        for (const auto& ing : d["ingredients"].items()) r.ingredients.emplace_back("ing_" + ing[0].s(), ing[1].i(1));
        recipes_.push_back(std::move(r));
    }
}

void Game::new_game(uint64_t seed) {
    rng.seed(seed);
    progression = CharacterProgression{};
    inventory = Inventory::starter(items);
    inventory.requirement_provider = [this]() {
        StatBlock a;
        for (int k = 0; k < 4; ++k) a[k] = progression.allocated[STAT_KEYS[k]];
        return std::make_pair(progression.level, a);
    };
    inventory.set_paper_doll(true);
    copper = 0;  // PlayerProfile.currency starts empty
    weapon_drawn = true;
    camps.clear();
    cooking = {};
    known_dishes.clear();
    day_time = 17.5f;  // main.py: atmosphere starts at the 17.5h "Mesa Sunset" preset
    time_speed = 0.015f;
    log.clear();
    for (const char* p : {"fishing", "mining", "herbalism", "cooking"}) professions[p] = ProfessionProgress{p};
    effects.clear();
    recompute_stats();
    hp = max_hp();
    // Start at the Emerald Valley fast-travel spot (the Python game's default spawn region).
    const FastTravelSpot* start = overworld.fast_travel.empty() ? nullptr : &overworld.fast_travel[0];
    for (const auto& s : overworld.fast_travel)
        if (s.biome == "valley") start = &s;
    enter_overworld(start ? start->x : 0.f, start ? start->z : 0.f, start ? start->facing : 0.f);
    if (start) camera.snap_to(player, world(), start->cam_yaw);
    system_chat("Mesa Commons (" + std::to_string(wanderers.size() + 1) + " online).", {146, 224, 252});
}

void Game::recompute_stats() {
    StatBlock a;
    for (int k = 0; k < 4; ++k) a[k] = progression.allocated[STAT_KEYS[k]];
    StatAccumulator eff;
    for (const auto& kv : effects.active())
        eff.apply_effect(kv.second.spell_id, kv.second.ward_element, kv.second.ward_tier, kv.second.is_debuff);
    stats = inventory.compute_stats(a, {}, &eff);
    weapon.reset();
    if (auto w = inventory.get_equipped("weapon")) weapon = items.weapon_for(*w);
    if (!weapon) {  // bare-handed fallback (Python keeps the starter sword equipped; unequipped = fists)
        WeaponStats fists;
        fists.id = "fists";
        fists.name = "Fists";
        fists.min_damage = 1;
        fists.max_damage = 2;
        fists.reach = 1.9f;
        fists.cooldown = 0.45f;
        fists.damage_type = "bludgeoning";
        weapon = fists;
    }
    auto sh = inventory.get_equipped("offhand");
    player.has_shield = sh && lower(sh->subtype) == "shield";
    player.two_handed_grip = weapon->two_handed && !weapon->dual_wield;
    player.dual_wield_grip = weapon->dual_wield;
    if (hp > max_hp()) hp = max_hp();
}

void Game::message(const std::string& text, Rgb) { toast(text, 2.4f); }

void Game::toast(const std::string& text, float duration) {
    toast_text = text;
    toast_until = time_s + duration;
}

static void push_log(std::deque<LogLine>& log, LogLine l) {
    log.push_back(std::move(l));
    while (log.size() > 120) log.pop_front();  // mmo_sim chat_log cap
}

void Game::combat_log(const std::string& text, Rgb color, bool also_toast) {
    LogLine l{text, color, time_s, "combat", "Combat", "Combat", false};
    push_log(log, l);
    if (also_toast) toast(text, 2.8f);
}

void Game::system_chat(const std::string& text, Rgb color) { push_log(log, {text, color, time_s, "general", "System", "", true}); }

void Game::dialogue(const std::string& sender, const std::string& biome, const std::string& text, Rgb color) {
    push_log(log, {text, color, time_s, "dialogue", sender, biome, false});
}

void Game::float_text(const std::string& text, V3 pos, Rgb color) { floats.push_back({text, pos, color, 0, 1.25f}); }

int Game::ally_count() const {
    int n = 0;
    for (const auto& m : monsters) n += (m.is_player_ally && m.alive() && !m.removed) ? 1 : 0;
    return n;
}

// ======================================================================= zones
const IWorld& Game::world() const {
    if (zone_kind_ == ZoneKind::Interior && interior_) return *interior_;
    if (zone_kind_ == ZoneKind::Tomb && tomb_world_) return *tomb_world_;
    return overworld;
}

std::string Game::zone_display() const {
    if (zone_kind_ == ZoneKind::Overworld) return overworld.biome_display(overworld.biome_at(player.x, player.z));
    if (zone_kind_ == ZoneKind::Tomb && tomb_layout_) {
        const TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(tomb_room_)];
        return tomb_layout_->display_name + " - " + r.name;
    }
    std::string n = zone_id_;
    if (!n.empty()) n[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(n[0])));
    for (auto& c : n)
        if (c == '_') c = ' ';
    return n;
}

static std::vector<Monster> extract_allies(std::vector<Monster>& ms) {
    std::vector<Monster> allies;
    for (auto& m : ms)
        if (m.is_player_ally && m.alive() && !m.removed) allies.push_back(m);
    return allies;
}

void Game::enter_overworld(float x, float z, float facing) {
    auto allies = extract_allies(monsters);
    zone_kind_ = ZoneKind::Overworld;
    zone_id_ = "overworld";
    interior_.reset();
    tomb_world_.reset();
    tomb_layout_ = nullptr;
    projectiles.clear();
    hazards.clear();
    beams.clear();
    item_drops.clear();
    coin_drops.clear();
    player.teleport(overworld, x, z, facing);
    camera.snap_to(player, overworld, facing - 14.f, false);
    spawn_overworld_monsters();
    for (auto& a : allies) {
        a.x = x + std::sin(a.formation_slot * 1.3f) * 1.8f;
        a.z = z + std::cos(a.formation_slot * 1.3f) * 1.8f;
        a.y = overworld.sample_ground(a.x, a.z, 0).y;
        monsters.push_back(a);
    }
    // gather nodes + npcs (rebuilt each visit; depletion timers survive in the node vectors)
    if (herbs.empty())
        for (const auto& h : overworld.raw["herb_nodes"].items())
            herbs.push_back({h.get_s("id"), h.get_s("herb_id"), h.get_s("biome"), h.get_s("label"), h.get_f("x"), h.get_f("y"),
                             h.get_f("z"), h.get_f("scale", 1), h.get_f("rot_deg"), false, 0, h.get_f("respawn_duration", 35)});
    if (ores.empty())
        for (const auto& o : overworld.raw["ore_deposits"].items())
            ores.push_back({o.get_s("id"), o.get_s("deposit_type"), o.get_s("biome"), o.get_s("label"), o.get_f("x"), o.get_f("y"),
                            o.get_f("z"), o.get_f("scale", 1), o.get_f("rot_deg"), 0});
    if (npcs.empty()) {
        for (const auto& n : overworld.raw["overworld_npcs"].items()) {
            NpcState s;
            s.id = n.get_s("npc_id");
            s.name = n.get_s("name");
            s.title = n.get_s("title");
            s.role = n.get_s("role");
            s.shop_id = n.get_s("shop_id");
            s.zone = n.get_s("zone", "overworld");
            s.rig = "townsfolk:" + s.id;
            s.x = n.get_f("x");
            s.y = n.get_f("y");
            s.z = n.get_f("z");
            s.facing = n.get_f("facing_deg");
            for (const auto& l : n["dialogue_lines"].items()) s.lines.push_back(l.s());
            s.purse = static_cast<long long>(n["purse"].is_object() ? n["purse"].get_i("copper", 40000) : n["purse"].num(40000));
            npcs.push_back(std::move(s));
        }
        for (const auto& w : npcs_json["wanderers"].items()) {
            WandererState s;
            s.name = w.get_s("handle");
            s.rig = "wanderer:" + s.name;
            s.cls = w.get_s("role");
            const Json& wp = w["waypoints"];
            s.x = wp.size() ? wp[0][0].f() : 0;
            s.z = wp.size() ? wp[0][1].f() : 0;
            s.y = overworld.sample_ground(s.x, s.z, 0).y;
            s.facing = 0;
            s.tx = s.x;
            s.tz = s.z;
            s.speed = 1.6f + static_cast<float>(rng.uniform(0, 0.8));
            s.wait = static_cast<float>(rng.uniform(0.5, 4.0));
            wanderers.push_back(s);
        }
    }
    portal_cooldown_ = 1.0f;
}

void Game::enter_interior(const std::string& name, float rx, float rz, float rf) {
    auto w = std::make_unique<InteriorWorld>();
    std::string err;
    if (!w->load(data_dir, name, &err)) {
        message("The way into the " + name + " is barred. (" + err + ")", kRed);
        return;
    }
    auto allies = extract_allies(monsters);
    ret_x_ = rx;
    ret_z_ = rz;
    ret_facing_ = rf;
    interior_ = std::move(w);
    zone_kind_ = ZoneKind::Interior;
    zone_id_ = name;
    monsters.clear();
    projectiles.clear();
    hazards.clear();
    beams.clear();
    item_drops.clear();
    coin_drops.clear();
    player.teleport(*interior_, interior_->entry_spawn.x, interior_->entry_spawn.z, interior_->entry_spawn.y);
    camera.snap_to(player, *interior_, std::nullopt, true);
    for (size_t i = 0; i < allies.size(); ++i) {
        allies[i].x = player.x + std::sin(static_cast<float>(i)) * 1.5f;
        allies[i].z = player.z - 1.4f;
        interior_->resolve(allies[i].x, allies[i].z, 0.4f, player.y);
        allies[i].y = interior_->sample_ground(allies[i].x, allies[i].z, player.y).y;
        monsters.push_back(allies[i]);
    }
    message("Entered the " + zone_display() + ".", kBlue);
    portal_cooldown_ = 1.0f;
}

void Game::enter_tomb(const std::string& theme, float rx, float rz, float rf, int variant) {
    auto it = tomb_layouts.find(theme);
    if (it == tomb_layouts.end() || it->second.empty()) {
        message("This dungeon entrance is sealed.", kRed);
        return;
    }
    int v = variant >= 0 ? variant % static_cast<int>(it->second.size()) : static_cast<int>(rng.randbelow(it->second.size()));
    tomb_layout_ = &it->second[static_cast<size_t>(v)];
    tomb_runtime_ = *tomb_layout_;
    tomb_cleared_.clear();
    tomb_puzzle_solved_.clear();
    tomb_history_.clear();
    ret_x_ = rx;
    ret_z_ = rz;
    ret_facing_ = rf;
    zone_kind_ = ZoneKind::Tomb;
    zone_id_ = "tomb:" + theme;
    message("You descend into " + tomb_layout_->display_name + "...", kPurple);
    enter_tomb_room(0, "S");
}

void Game::enter_tomb_room(int room_id, const std::string& entry_dir) {
    if (!tomb_layout_ || room_id < 0 || room_id >= static_cast<int>(tomb_runtime_.rooms.size())) return;
    auto allies = extract_allies(monsters);
    if (tomb_world_) tomb_history_.push_back(tomb_room_);
    tomb_room_ = room_id;
    TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(room_id)];
    r.visited = true;
    tomb_world_ = std::make_unique<TombRoomWorld>(r, tomb_runtime_.theme);
    monsters.clear();
    projectiles.clear();
    hazards.clear();
    beams.clear();
    item_drops.clear();
    coin_drops.clear();
    V3 sp = r.spawn_for_entry(entry_dir);
    player.teleport(*tomb_world_, sp.x, sp.z, sp.y);
    camera.snap_to(player, *tomb_world_, std::nullopt, true);
    spawn_tomb_room_monsters();
    for (size_t i = 0; i < allies.size(); ++i) {
        allies[i].x = sp.x + (static_cast<float>(i) - 0.5f) * 1.4f;
        allies[i].z = sp.z;
        tomb_world_->resolve(allies[i].x, allies[i].z, 0.4f, 0);
        allies[i].y = 0;
        monsters.push_back(allies[i]);
    }
    portal_cooldown_ = 0.8f;
    message(r.name + (r.puzzle != "none" && !tomb_puzzle_solved_[room_id] ? "  (a mechanism hums here - press F at the centre)" : ""), kPurple);
}

bool Game::tomb_room_solved(int room) const {
    auto c = tomb_cleared_.find(room);
    bool cleared = c != tomb_cleared_.end() && c->second;
    if (room == tomb_room_ && zone_kind_ == ZoneKind::Tomb) {
        cleared = true;
        for (const auto& m : monsters)
            if (m.alive() && !m.removed && !m.is_player_ally && m.def->family != "critter" && m.def->family != "destructible")
                cleared = false;
    }
    const TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(room)];
    bool puzzle_ok = r.puzzle == "none" || r.puzzle == "treasure_chest";
    auto p = tomb_puzzle_solved_.find(room);
    if (p != tomb_puzzle_solved_.end() && p->second) puzzle_ok = true;
    return cleared && puzzle_ok;
}

bool Game::tomb_door_blocked(const std::string& dir) const {
    if (!tomb_layout_) return false;
    const TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(tomb_room_)];
    int target = r.door_target(dir);
    if (target == OVERWORLD_EXIT_ID) return false;
    if (target < 0) return true;
    bool visited = tomb_runtime_.rooms[static_cast<size_t>(target)].visited;
    return !visited && !tomb_room_solved(tomb_room_);
}

bool Game::fast_travel(const std::string& key) {
    // main.py fast_travel(): allowed from anywhere (interiors / tombs are exited first) unless time-stopped.
    if (effects.is_stopped()) {
        toast("Frozen in time by Archmage's Stop!", 3.4f);
        return false;
    }
    for (const auto& s : overworld.fast_travel)
        if (s.key == key || s.biome == key) {
            if (zone_kind_ != ZoneKind::Overworld) {
                interior_.reset();
                tomb_world_.reset();
                tomb_layout_ = nullptr;
            }
            enter_overworld(s.x, s.z, s.facing);
            camera.snap_to(player, overworld, s.cam_yaw);
            toast("Fast-traveled to " + s.label);
            return true;
        }
    return false;
}

void Game::spawn_overworld_monsters() {
    monsters.clear();
    for (const auto& mj : overworld.raw["monsters"].items()) {
        std::string id = mj.get_s("id");
        if (overworld_respawn_.count(id) && overworld_respawn_[id] > 0) continue;
        const MonsterDef* d = monster_db.get(mj.get_s("species"));
        if (!d) continue;
        Monster m = Monster::spawn(*d, spells, id, mj.get_f("x"), mj.get_f("y"), mj.get_f("z"), mj.get_s("temperament", "aggressive"),
                                   mj.get_f("facing"), static_cast<uint64_t>(mj.get_i("seed", 1)));
        m.home_x = mj.get_f("home_x", m.x);
        m.home_z = mj.get_f("home_z", m.z);
        m.level = mj.get_i("level", d->level);
        m.is_locked = mj.get_b("locked");
        monsters.push_back(std::move(m));
    }
}

void Game::spawn_tomb_room_monsters() {
    if (tomb_cleared_[tomb_room_]) return;
    const TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(tomb_room_)];
    for (const auto& s : r.monsters) {
        const MonsterDef* d = monster_db.get(s.species);
        if (!d) continue;
        Monster m = Monster::spawn(*d, spells, s.id, s.x, s.y, s.z, s.temperament, s.facing,
                                   static_cast<uint64_t>(tomb_layout_->seed * 131 + tomb_room_ * 17 + static_cast<int>(s.x * 7)));
        m.is_locked = s.locked;
        m.tomb_room = std::to_string(tomb_room_);
        monsters.push_back(std::move(m));
    }
}

// ======================================================================= main update
void Game::update(float dt, const InputFrame& in) {
    dt = std::clamp(dt, 0.f, 0.05f);
    time_s += dt;
    day_time = std::fmod(day_time + dt * time_speed, 24.f);  // main.py: T cycles LIVE 0.015 / BRISK 0.15 / PAUSED
    if (portal_cooldown_ > 0) portal_cooldown_ -= dt;
    if (tomb_world_) tomb_world_->update_tide(time_s);

    auto [regen, expired] = effects.tick(dt);
    if (regen > 0 && !ko) hp = std::min(max_hp(), hp + regen);
    for (const auto& e : expired) message(e + " has worn off.", kGrey);
    if (!expired.empty()) recompute_stats();
    for (auto& it : inventory.tick_staff_charges(dt * stats.charge_regen_multiplier()))
        message(it->name + " regained a charge.", kBlue);

    if (ko) {
        ko_timer += dt;
        player.ko_time = ko_timer;
        float dur = player.ko_style == "fallback" ? 1.5f : 2.4f;
        if (in.respawn && ko_timer >= dur + 0.6f) respawn_player();
    }
    update_player(dt, in);
    if (!ko) update_combat_input(dt, in);
    update_monsters(dt);
    update_projectiles(dt);
    update_hazards_beams(dt);
    update_drops(dt);
    update_professions(dt, in);
    update_npcs(dt);
    if ((in.interact || (in.reel && fishing.phase == FishingState::Bite)) && !ko) handle_interact();
    if (!ko) update_zone_transitions();

    // passive out-of-combat regeneration (overworld + interiors only, faster by a campfire)
    bool any_engaged = false;
    for (const auto& m : monsters) any_engaged = any_engaged || (m.engaged && m.alive() && !m.is_player_ally);
    if (zone_kind_ != ZoneKind::Tomb && !any_engaged && hp < max_hp() && !ko) {
        float interval = near_campfire(5.f) ? 1.6f : 3.5f;
        interval = std::max(0.8f, interval / static_cast<float>(std::max(0.5, stats.regen_speed_multiplier())));
        out_of_combat += dt;
        if (out_of_combat >= interval) {
            out_of_combat = 0;
            hp = std::min(max_hp(), hp + 1);
        }
    } else if (zone_kind_ == ZoneKind::Tomb) {
        out_of_combat = 0;
    }
    for (auto& f : floats) {
        f.age += dt;
        f.pos.y += dt * 0.9f;
    }
    floats.erase(std::remove_if(floats.begin(), floats.end(), [](const FloatText& f) { return f.age >= f.life; }), floats.end());
    // overworld respawn timers: re-add monsters once the player is far from their home
    if (zone_kind_ == ZoneKind::Overworld) {
        for (auto it = overworld_respawn_.begin(); it != overworld_respawn_.end();) {
            it->second -= dt;
            if (it->second <= 0) {
                for (const auto& mj : overworld.raw["monsters"].items())
                    if (mj.get_s("id") == it->first &&
                        std::hypot(mj.get_f("x") - player.x, mj.get_f("z") - player.z) > 30.f) {
                        const MonsterDef* d = monster_db.get(mj.get_s("species"));
                        if (d) {
                            Monster m = Monster::spawn(*d, spells, it->first, mj.get_f("x"), mj.get_f("y"), mj.get_f("z"),
                                                       mj.get_s("temperament", "aggressive"), mj.get_f("facing"),
                                                       static_cast<uint64_t>(mj.get_i("seed", 1) + seq_++));
                            m.level = mj.get_i("level", d->level);
                            monsters.push_back(std::move(m));
                        }
                        break;
                    }
                it = overworld_respawn_.erase(it);
            } else {
                ++it;
            }
        }
    }
    cam_state = camera.update(dt, player, world(), in.yaw_in, in.pitch_in, in.mouse_dx, in.mouse_dy, in.mouse_orbit);
    if (in.zoom_factor != 1.f) camera.adjust_zoom(in.zoom_factor);
}

void Game::update_player(float dt, const InputFrame& in) {
    if (hurt_grace > 0) hurt_grace = std::max(0.f, hurt_grace - dt);
    if (attack_cooldown > 0) attack_cooldown = std::max(0.f, attack_cooldown - dt);
    if (cast_cooldown > 0) cast_cooldown = std::max(0.f, cast_cooldown - dt);
    if (swing_timer > 0) {
        swing_timer = std::max(0.f, swing_timer - dt);
        float u = 1.f - swing_timer / std::max(0.05f, swing_duration);
        if (weapon && weapon->thrusting) player.thrust_t = swing_timer > 0 ? u : 0;
        else player.swing_t = swing_timer > 0 ? u : 0;
    } else {
        player.swing_t = player.thrust_t = 0;
    }
    if (cast_anim > 0) cast_anim = std::max(0.f, cast_anim - dt);
    // main.py _sync_player_weapon_grip: grips only while the weapon is visibly drawn and no profession is busy
    {
        bool active = weapon_drawn && has_weapon_equipped() && gather.kind.empty() && fishing.phase == FishingState::Idle;
        player.two_handed_grip = active && weapon && weapon->two_handed && !weapon->dual_wield;
        player.dual_wield_grip = active && weapon && weapon->dual_wield;
    }
    shield_raised = player.has_shield && in.shield && !ko;
    player.guarding = shield_raised;
    player.shield_raise = step_raise(player.shield_raise, shield_raised, dt);
    bool moving = std::fabs(in.move_fwd) > 0.01f || std::fabs(in.move_right) > 0.01f || in.jump;
    if (!in.emote.empty() && !ko) {
        player.active_emote = in.emote;
        player.emote_timer = 0;
        message(in.emote == "sit" ? "You sit down cross-legged." : in.emote == "dance" ? "You break into a dance!" : "You " + in.emote + ".", kGrey);
    }
    if (fishing.phase != FishingState::Idle && moving) {
        fishing.phase = FishingState::Idle;
        message("You reel in your line.", kGrey);
    }
    if (!gather.kind.empty() && moving) gather = {};
    double sp = effects.total_speed_multiplier() * stats.move_speed_multiplier();
    bool frozen = ko || effects.is_stopped() || fishing.phase == FishingState::Reeling;
    player.update_physics(world(), dt, frozen ? 0.f : in.move_fwd, frozen ? 0.f : in.move_right, camera.yaw_deg,
                          in.sprint, in.jump && !frozen, static_cast<float>(sp), frozen);
    if (zone_kind_ == ZoneKind::Overworld) {
        float b = overworld.world_bound;
        player.x = clampf(player.x, -b, b);
        player.z = clampf(player.z, -b, b);
    }
}

// ======================================================================= player combat
Monster* Game::pick_target(float range, float arc_deg, bool allies) {
    Monster* best = nullptr;
    float best_score = 1e9f;
    for (auto& m : monsters) {
        if (!m.alive() || m.removed || m.is_player_ally != allies) continue;
        if (!allies && m.def->ai == AiKind::Critter) continue;
        float dx = m.x - player.x, dz = m.z - player.z, d = std::hypot(dx, dz);
        if (d > range) continue;
        float diff = std::fabs(wrap_deg(std::atan2(dx, dz) * kRad2Deg - player.facing_deg));
        if (diff > arc_deg) continue;
        float score = d + diff * 0.05f;
        if (score < best_score) {
            best_score = score;
            best = &m;
        }
    }
    return best;
}

void Game::update_combat_input(float, const InputFrame& in) {
    if (!weapon) return;
    bool wants_attack = in.attack || (in.attack_held && attack_cooldown <= 0);
    if (wants_attack && !has_weapon_equipped()) {
        toast("No weapon equipped! Double-click a weapon in your inventory [I] to equip it.", 2.6f);
        wants_attack = false;
    }
    if (wants_attack && effects.is_stopped()) {
        toast("Frozen in time by Archmage's Stop!", 2.0f);
        wants_attack = false;
    }
    if (wants_attack && attack_cooldown <= 0 && !shield_raised) {
        if (fishing.phase != FishingState::Idle) fishing.phase = FishingState::Idle;  // attacking cancels fishing / mining
        gather = {};
        weapon_drawn = true;  // CombatController.try_attack draws a sheathed weapon
        player.active_emote.clear();
        auto wi = inventory.get_equipped("weapon");
        if (weapon->is_staff && wi && !weapon->spell_id.empty() && wi->charges > 0) {
            if (const SpellDef* s = spells.get(weapon->spell_id)) {
                if (player_cast_spell(*s, wi->name, wi.get())) {
                    attack_cooldown = static_cast<float>(std::clamp(s->cooldown, 0.9, 1.6) * stats.attack_cooldown_multiplier());
                    return;
                }
            }
        }
        if (weapon->ranged) player_ranged_attack(*weapon);
        else player_melee_attack();
    }
    if (in.cast && cast_cooldown <= 0 && !ko) {
        player.active_emote.clear();
        // Right-click: a charged item spell (armor/trinket/mace) first, else the staff's spell.
        for (auto& it : inventory.equipped_items()) {
            if (it->has_usable_spell_charges() && it->charges > 0) {
                if (const SpellDef* s = spells.get(it->spell_id)) {
                    if (player_cast_spell(*s, it->name, it.get())) cast_cooldown = 0.9f;
                    return;
                }
            }
        }
        auto wi = inventory.get_equipped("weapon");
        if (wi && weapon->is_staff && !weapon->spell_id.empty()) {
            if (wi->charges <= 0) {
                message(wi->name + " is out of charges. Recharge it at the Magic Weapons Merchant.", kRed);
                cast_cooldown = 0.5f;
                return;
            }
            if (const SpellDef* s = spells.get(weapon->spell_id))
                if (player_cast_spell(*s, wi->name, wi.get())) cast_cooldown = 0.9f;
            return;
        }
        message("You have nothing equipped that can cast a spell.", kGrey);
        cast_cooldown = 0.6f;
    }
}

void Game::player_melee_attack() {
    const WeaponStats& w = *weapon;
    attack_cooldown = static_cast<float>(pyround(w.cooldown * stats.attack_cooldown_multiplier() * 1000.0) / 1000.0);
    swing_duration = std::max(0.12f, w.swing_duration);
    swing_timer = swing_duration;
    bool hit_any = false;
    for (auto& m : monsters) {
        if (!m.alive() || m.removed || m.is_player_ally) continue;
        if (!w.can_hit(player.x, player.z, player.facing_deg, m.x, m.z, m.def->collision_radius)) continue;
        hit_any = true;
        out_of_combat = 0;
        if (m.def->physical_phase_chance > 0 && is_physical(w.damage_type) && rng.random() < m.def->physical_phase_chance) {
            m.engaged = true;
            float_text("phased", {m.x, m.y + 1.5f, m.z}, kGrey);
            combat_log(m.def->name + " phased right through your " + w.name + "!", kGrey);
            continue;
        }
        if (m.def->incorporeal_miss_chance > 0 && lower(w.damage_type) != "bludgeoning" && rng.random() < m.def->incorporeal_miss_chance) {
            m.engaged = true;
            float_text("miss", {m.x, m.y + 1.5f, m.z}, kGrey);
            combat_log("Your " + w.name + " passed right through " + m.def->name + "!", kGrey);
            continue;
        }
        if (m.is_locked) {
            m.hit_flash_timer = 0.24f;
            message(m.def->name + " is reinforced and cannot be broken! Press [F] to inspect the lock.", kGold);
            continue;
        }
        int dmg = std::max(1, w.roll_damage(rng) + stats.melee_damage_bonus() + effects.total_damage_bonus());
        for (const auto& e : w.edges) {
            int ed = static_cast<int>(rng.randint(e.lo, e.hi));
            double mult = elemental_multiplier(m.def->id, m.def->family, lower(element_label(e.el)));
            dmg += std::max(0, static_cast<int>(pyround(ed * mult)));
        }
        double mult = elemental_multiplier(m.def->id, m.def->family, w.damage_type);
        if (mult != 1.0) dmg = std::max(1, static_cast<int>(pyround(dmg * mult)));
        damage_monster(m, dmg, w.damage_type, player.x, player.z, static_cast<float>(w.knockback * stats.knockback_multiplier()), w.name, true);
    }
    if (!hit_any) {
        // swinging at a gather node is handled by interact; nothing else to resolve
    }
}

void Game::player_ranged_attack(const WeaponStats& w) {
    auto ammo = inventory.consume_ammo(w.ammo_type, 1);
    if (!ammo) {
        message("Out of " + w.ammo_type + "! Buy more from the Weapons Merchant.", kRed);
        attack_cooldown = 0.4f;
        return;
    }
    attack_cooldown = static_cast<float>(pyround(w.cooldown * stats.attack_cooldown_multiplier() * 1000.0) / 1000.0);
    swing_duration = std::max(0.12f, w.swing_duration);
    swing_timer = swing_duration;
    Monster* t = pick_target(w.reach, 40.f);
    float yaw = player.facing_deg * kDeg2Rad;
    V3 o{player.x + std::sin(yaw) * 0.6f, player.y + 1.15f, player.z + std::cos(yaw) * 0.6f};
    V3 tgt = t ? V3{t->x, t->y + 0.9f, t->z} : V3{player.x + std::sin(yaw) * w.reach, player.y + 1.0f, player.z + std::cos(yaw) * w.reach};
    if (t) player.facing_deg = std::atan2(t->x - player.x, t->z - player.z) * kRad2Deg;
    Projectile p;
    p.spell_id = "ammo:" + w.ammo_type;
    p.owner_id = "player";
    p.owner_name = "You";
    p.pos = o;
    V3 d = tgt - o;
    float len = std::max(1e-4f, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
    float spd = w.projectile_speed > 0 ? w.projectile_speed : 16.f;
    p.vel = d * (spd / len);
    int ammo_bonus = 0;
    if (auto s = ammo->stat("Damage"); !s.empty()) ammo_bonus = std::atoi(s.c_str() + (s[0] == '+' ? 1 : 0));
    p.damage = std::max(1, w.roll_damage(rng) + ammo_bonus + stats.ranged_damage_bonus());
    p.damage_type = w.damage_type.empty() ? "piercing" : w.damage_type;
    p.radius = 0.22f;
    p.max_age = w.reach / spd + 0.4f;
    p.from_player = true;
    p.color = {200, 170, 120};
    p.core = {240, 230, 200};
    projectiles.push_back(p);
}

bool Game::player_cast_spell(const SpellDef& s, const std::string& source, InventoryItem* charge_item) {
    (void)source;
    float yaw = player.facing_deg * kDeg2Rad;
    V3 origin{player.x + std::sin(yaw) * 0.55f, player.y + 1.25f, player.z + std::cos(yaw) * 0.55f};
    auto consume = [&]() {
        if (charge_item) {
            charge_item->consume_charge();
            combat_log("Cast " + s.name + " [" + std::to_string(charge_item->charges) + "/" + std::to_string(charge_item->max_charges) + " charges]", kPurple);
        }
        cast_anim = 0.45f;
        player.active_emote.clear();
    };
    std::string eff = s.effect_type, tt = s.target_type;
    if (s.is_summon) {
        if (ally_count() >= 4) {
            message("You cannot control more than four allies at once.", kRed);
            return false;
        }
        consume();
        summon(s, true);
        return true;
    }
    if (s.id == "wizard_unwind") {
        if (zone_kind_ != ZoneKind::Tomb || tomb_history_.empty()) {
            message("There is no previous chamber to unwind to.", kGrey);
            return false;
        }
        consume();
        int prev = tomb_history_.back();
        tomb_history_.pop_back();
        tomb_cleared_[tomb_room_] = false;
        tomb_world_.reset();  // keep history from growing
        enter_tomb_room(prev, "S");
        message("Time unwinds around you...", kPurple);
        return true;
    }
    if (eff == "unlock") {
        Monster* chest = nullptr;
        for (auto& m : monsters)
            if (m.is_locked && m.alive() && std::hypot(m.x - player.x, m.z - player.z) <= s.cast_range) chest = &m;
        if (!chest) {
            message("There is no lock within reach to tinker with.", kGrey);
            return false;
        }
        consume();
        if (rng.random() < (s.id == "wizard_disengage" ? 1.0 : 0.10)) {
            chest->is_locked = false;
            message("The lock clicks open!", kGold);
        } else {
            message("The tumblers refuse to budge.", kGrey);
        }
        return true;
    }
    if (eff == "damage" || eff == "debuff") {
        Monster* t = pick_target(static_cast<float>(s.cast_range), 70.f);
        if (!t) t = pick_target(static_cast<float>(s.cast_range), 180.f);
        if (s.school == "hazard" && s.buff_duration <= 0) {  // Nova: radial burst around the caster
            consume();
            CastOutput o = cast_spell(s, "player", "You", {player.x, player.y + 1.0f, player.z}, {}, rng, true);
            for (auto& h : o.hazards) hazards.push_back(h);
            return true;
        }
        if (!t) {
            message("No target in range for " + s.name + ".", kGrey);
            return false;
        }
        player.facing_deg = std::atan2(t->x - player.x, t->z - player.z) * kRad2Deg;
        consume();
        if (s.id == "archmage_smite") {
            if (!spells.is_smite_target(t->def->id)) {
                combat_log(t->def->name + " is immune to Smite.", kGrey);
                return true;
            }
            if (rng.random() < 0.5) {
                damage_monster(*t, t->hp, "holy", player.x, player.z, 0, s.name, true);
                combat_log("Smite! " + t->def->name + " is engulfed in holy light!", kGold);
            } else {
                combat_log(t->def->name + " withstands the Smite.", kGrey);
            }
            return true;
        }
        if (eff == "debuff") {
            if (s.is_time_stop) t->stop_timer = static_cast<float>(s.buff_duration);
            else {
                t->slow_timer = static_cast<float>(s.buff_duration);
                t->slow_mult = static_cast<float>(s.speed_multiplier);
            }
            t->engaged = true;
            float_text(s.is_time_stop ? "STOPPED" : "slowed", {t->x, t->y + 2.f, t->z}, kBlue);
            return true;
        }
        V3 tgt{t->x, t->y + 0.95f, t->z};
        CastOutput o = cast_spell(s, "player", "You", origin, tgt, rng, true);
        for (auto& p : o.projectiles) {
            p.damage += stats.spell_damage_bonus();
            p.target_id = t->id;
            projectiles.push_back(p);
        }
        for (auto& h : o.hazards) {
            h.damage += stats.spell_damage_bonus() / 2;
            hazards.push_back(h);
        }
        for (auto& b : o.beams) {
            b.target_id = t->id;
            beams.push_back(b);
        }
        return true;
    }
    // beneficial spells on self (or allies)
    consume();
    if (eff == "healing") {
        int amt = s.roll_heal(rng) + stats.spell_damage_bonus() / 2;
        Monster* ally = nullptr;
        for (auto& m : monsters)
            if (m.is_player_ally && m.alive() && m.hp < m.max_hp() && (!ally || m.hp * 1.f / m.max_hp() < ally->hp * 1.f / ally->max_hp()))
                ally = &m;
        if (hp < max_hp() || !ally) {
            int before = hp;
            hp = std::min(max_hp(), hp + amt);
            float_text("+" + std::to_string(hp - before), {player.x, player.y + 2.f, player.z}, kGreen);
        } else {
            int h = ally->heal(amt);
            float_text("+" + std::to_string(h), {ally->x, ally->y + 2.f, ally->z}, kGreen);
        }
        return true;
    }
    effects.apply(s, "You", 0);
    if (s.id.find("enrage") != std::string::npos || s.id.find("haste") != std::string::npos || s.id == "adept_fervor" ||
        tt == "all_allies") {
        for (auto& m : monsters)
            if (m.is_player_ally && m.alive()) {
                if (s.id.find("enrage") != std::string::npos) {
                    m.enrage_timer = static_cast<float>(s.buff_duration);
                    m.enrage_bonus = s.id == "archmage_enrage" ? 3 : 2;
                }
                if (s.id.find("haste") != std::string::npos) {
                    m.haste_timer = static_cast<float>(s.buff_duration);
                    m.haste_mult = static_cast<float>(s.speed_multiplier);
                }
            }
    }
    recompute_stats();
    float_text(s.name, {player.x, player.y + 2.2f, player.z}, kBlue);
    return true;
}

void Game::summon(const SpellDef& s, bool for_player) {
    std::string species = s.summon_species;
    if (!s.summon_alt.empty() && rng.random() < s.summon_alt_chance) species = s.summon_alt;
    bool hostile = for_player && s.summon_hostile_chance > 0 && rng.random() < s.summon_hostile_chance;
    const MonsterDef* d = monster_db.get(species);
    if (!d) return;
    float yaw = player.facing_deg * kDeg2Rad;
    float x = player.x + std::sin(yaw) * 2.4f, z = player.z + std::cos(yaw) * 2.4f;
    world().resolve(x, z, d->collision_radius, player.y);
    Monster m = Monster::spawn(*d, spells, "summon_" + species + "_" + std::to_string(++seq_), x, world().sample_ground(x, z, player.y).y, z,
                               "aggressive", player.facing_deg, rng.getrandbits(32));
    m.is_summoned = true;
    m.materialize_timer = 0.8f;
    if (hostile) {
        m.engaged = true;
        message("The " + d->name + " breaks free of your control!", kRed);
    } else {
        m.is_player_ally = true;
        m.summon_lifetime = static_cast<float>(s.summon_lifetime);
        m.formation_slot = ally_count();
        combat_log("You summon a " + d->name + " to fight at your side.", kPurple);
    }
    monsters.push_back(std::move(m));
}

void Game::damage_monster(Monster& m, int dmg, const std::string& damage_type, float fx, float fz, float kb,
                          const std::string& source, bool by_player) {
    if (!m.alive()) return;
    if (m.def->reflects_magic && !is_physical(damage_type) && by_player) {
        combat_log(m.def->name + " reflects the magic back at you!", kRed);
        apply_player_damage(dmg, m.def->name, damage_type);
        m.hit_flash_timer = 0.24f;
        return;
    }
    auto [actual, killed] = m.take_damage(dmg, fx, fz, kb);
    m.engaged = !m.is_player_ally && m.def->ai != AiKind::Critter && m.def->ai != AiKind::Static;
    float_text(std::to_string(actual), {m.x, m.y + 1.6f, m.z}, by_player ? kGold : Rgb{255, 190, 120});
    if (killed) on_monster_killed(m, by_player);
    else if (by_player) combat_log("Hit " + m.def->name + " with " + source + " for " + std::to_string(actual) + " (" +
                                std::to_string(m.hp) + "/" + std::to_string(m.max_hp()) + " HP)", kWhite);
    // flee evaluation (flee_hp_ratio)
    if (!killed && m.def->flee_hp_ratio > 0 && m.hp * 1.f / m.max_hp() <= m.def->flee_hp_ratio) {
        m.is_fleeing_combat = true;
        m.trigger_flee(fx, fz, 1.5f);
    }
}

void Game::on_monster_killed(Monster& m, bool by_player) {
    bool chest = m.def->id == "loot_chest";
    if (chest) {
        combat_log("Shattered " + m.def->name + "! Treasure bursts onto the floor!", kGold);
        roll_chest_items({m.x, m.y, m.z});
        return;
    }
    if (m.is_player_ally) {
        combat_log("Your " + m.def->name + " has fallen.", kRed);
        return;
    }
    ++total_defeated;
    if (zone_kind_ == ZoneKind::Overworld) overworld_respawn_[m.id] = 90.f;
    long long c = roll_monster_currency_drop(m.def->id, m.temperament, m.def->never_engages, rng);
    if (c > 0) spawn_coins(c, {m.x, m.y, m.z});
    roll_monster_item_drop(m);
    int xp = scaled_monster_xp(m.def->xp_reward, m.level, progression.level);
    std::string who = by_player ? "Defeated " : "Your allies defeated ";
    combat_log(who + m.def->name + "! (+" + std::to_string(xp) + " XP)", kGold);
    if (xp > 0) {
        LevelUpResult r = progression.add_xp(xp);
        if (r.levels_gained > 0) {
            combat_log("LEVEL UP! You are now level " + std::to_string(r.new_level) + ". Spend stat points in the Character window (C).", kGold);
            float_text("LEVEL UP!", {player.x, player.y + 2.6f, player.z}, kGold);
            recompute_stats();
            hp = max_hp();
        }
    }
}

void Game::apply_player_damage(int dmg, const std::string& attacker, const std::string& damage_type) {
    if (dmg <= 0 || hurt_grace > 0 || ko) return;
    if (is_physical(damage_type)) {
        if (shield_raised && stats.shield_block_reduction > 0 && rng.random() < block_chance(stats.dexterity)) {
            dmg = std::max(1, dmg - stats.shield_block_reduction);
            combat_log("Shield blocked " + attacker + "'s blow!", kBlue);
        }
        if (stats.glancing_dodge_chance() > 0 && rng.random() < stats.glancing_dodge_chance()) dmg = std::max(1, dmg - 1);
    } else if (stats.magic_resist_flat() > 0) {
        dmg = std::max(1, dmg - stats.magic_resist_flat());
    }
    auto [mit, ward] = effects.mitigate_damage(dmg, damage_type);
    if (!ward.empty()) {
        if (mit <= 0) {
            hurt_grace = 0.45f;
            combat_log(ward + " absorbed " + attacker + "'s " + damage_type + " damage!", kBlue);
            return;
        }
        dmg = mit;
    }
    hurt_grace = 0.65f;
    out_of_combat = 0;
    hp = std::max(0, hp - dmg);
    float_text("-" + std::to_string(dmg), {player.x, player.y + 2.0f, player.z}, kRed);
    player.active_emote.clear();
    if (hp <= 0) {
        ko = true;
        ko_timer = 0;
        player.ko_style = rng.random() < 0.5 ? "kneel" : "fallback";
        player.ko_time = 0;
        ko_summary = "Knocked out by " + attacker + " (-" + std::to_string(dmg) + " HP)";
        projectiles.clear();
        hazards.clear();
        beams.clear();
        for (auto& m : monsters) {
            m.engaged = false;
            m.stop_timer = 0;
        }
        combat_log(ko_summary + "! Press [Space] or [Enter] to respawn.", kRed);
    } else {
        combat_log(attacker + " hit you for " + std::to_string(dmg) + " (" + std::to_string(hp) + "/" + std::to_string(max_hp()) + " HP)", kRed);
    }
}

void Game::respawn_player() {
    ko = false;
    ko_timer = 0;
    player.ko_style.clear();
    player.ko_time = 0;
    hp = max_hp();
    hurt_grace = 1.0f;
    effects.clear();
    recompute_stats();
    if (zone_kind_ == ZoneKind::Overworld) {
        // nearest campfire
        const V3* best = nullptr;
        float bd = 1e9f;
        for (const auto& c : overworld.campfires) {
            float d = std::hypot(c.x - player.x, c.z - player.z);
            if (d < bd) {
                bd = d;
                best = &c;
            }
        }
        if (best) enter_overworld(best->x + 2.2f, best->z + 1.0f, 200.f);
        else enter_overworld(player.x, player.z, player.facing_deg);
    } else {
        enter_overworld(ret_x_, ret_z_, ret_facing_);
    }
    message("You come to your senses...", kGrey);
}

// ======================================================================= monsters / missiles
void Game::apply_monster_spell_on_player(const SpellDef& s, const std::string& caster) {
    if (s.effect_type == "debuff") {
        effects.apply(s, caster, 1);
        recompute_stats();
        combat_log(caster + " casts " + s.name + " on you!", kPurple);
    }
}

void Game::update_monsters(float dt) {
    const IWorld& w = world();
    bool player_alive = !ko;
    std::vector<CastOutput> casts;
    for (size_t i = 0; i < monsters.size(); ++i) {
        Monster& m = monsters[i];
        if (m.removed) continue;
        if (m.is_player_ally) {
            // pick / keep an enemy target near the player
            Monster* tgt = nullptr;
            float best = 11.f;
            for (auto& o : monsters)
                if (!o.is_player_ally && o.alive() && !o.removed && o.def->ai != AiKind::Critter && o.def->ai != AiKind::Static &&
                    !o.is_locked) {
                    float d = std::hypot(o.x - m.x, o.z - m.z);
                    float dp = std::hypot(o.x - player.x, o.z - player.z);
                    if (dp < 14.f && (o.engaged || d < 6.f) && d < best) {
                        best = d;
                        tgt = &o;
                    }
                }
            if (tgt && !ko) {
                AiOutput out = m.update_ai(dt, tgt->x, tgt->z, tgt->y, w, true);
                if (out.damage > 0) {
                    std::string tid = tgt->id;
                    damage_monster(*tgt, out.damage, "physical", m.x, m.z, 2.5f, m.def->name, false);
                }
                for (auto& p : out.cast.projectiles) {
                    p.from_ally = true;
                    p.target_id = tgt->id;
                }
                casts.push_back(std::move(out.cast));
            } else {
                m.engaged = false;
                m.update_follow(dt, player.x, player.z, player.facing_deg, w);
            }
            continue;
        }
        // hostile: pick the closest of player / allies as the target
        float tx = player.x, tz = player.z, ty = player.y;
        Monster* ally_t = nullptr;
        float dpl = std::hypot(player.x - m.x, player.z - m.z);
        for (auto& o : monsters)
            if (o.is_player_ally && o.alive() && !o.removed) {
                float d = std::hypot(o.x - m.x, o.z - m.z);
                if (d < dpl * 0.8f && d < m.def->sight_range) {
                    dpl = d;
                    ally_t = &o;
                }
            }
        if (ally_t && m.engaged) {
            tx = ally_t->x;
            tz = ally_t->z;
            ty = ally_t->y;
        }
        AiOutput out = m.update_ai(dt, tx, tz, ty, w, player_alive || ally_t);
        if (out.damage > 0) {
            if (ally_t && m.engaged) damage_monster(*ally_t, out.damage, "physical", m.x, m.z, 2.5f, m.def->name, false);
            else if (!ko) apply_player_damage(out.damage, m.def->name, "physical");
        }
        if (out.support_spell) {
            const SpellDef& s = *out.support_spell;
            if (s.effect_type == "healing") {
                Monster* hurt = nullptr;
                for (auto& o : monsters)
                    if (!o.is_player_ally && o.alive() && o.hp < o.max_hp() && std::hypot(o.x - m.x, o.z - m.z) < 12.f) hurt = &o;
                if (hurt) {
                    int h = hurt->heal(s.roll_heal(m.rng));
                    if (h > 0) float_text("+" + std::to_string(h), {hurt->x, hurt->y + 2.f, hurt->z}, kGreen);
                }
            } else if (!ko && dpl <= s.cast_range) {
                apply_monster_spell_on_player(s, m.def->name);
            }
        }
        casts.push_back(std::move(out.cast));
    }
    for (auto& c : casts) {
        for (auto& p : c.projectiles) projectiles.push_back(std::move(p));
        for (auto& h : c.hazards) hazards.push_back(std::move(h));
        for (auto& b : c.beams) {
            b.target_id = "player";
            beams.push_back(std::move(b));
        }
    }
    monsters.erase(std::remove_if(monsters.begin(), monsters.end(), [](const Monster& m) { return m.removed; }), monsters.end());
    // soft separation so packs do not stack (cheap O(n^2) on <= ~40 live monsters)
    for (size_t i = 0; i < monsters.size(); ++i)
        for (size_t j = i + 1; j < monsters.size(); ++j) {
            Monster &a = monsters[i], &b = monsters[j];
            if (!a.alive() || !b.alive()) continue;
            float dx = b.x - a.x, dz = b.z - a.z, d = std::hypot(dx, dz), md = (a.def->collision_radius + b.def->collision_radius) * 0.9f;
            if (d > 1e-4f && d < md) {
                float push = (md - d) * 0.5f;
                a.x -= dx / d * push;
                a.z -= dz / d * push;
                b.x += dx / d * push;
                b.z += dz / d * push;
            }
        }
}

void Game::update_projectiles(float dt) {
    const IWorld& w = world();
    for (auto& p : projectiles) {
        if (!p.alive) continue;
        p.age += dt;
        if (p.age >= p.max_age) {
            p.alive = false;
            continue;
        }
        if (p.homing_speed > 0) {  // Entropic Decay: steer toward the target
            V3 tp{player.x, player.y + 0.95f, player.z};
            if (p.from_player || p.from_ally)
                for (auto& m : monsters)
                    if (m.id == p.target_id && m.alive()) tp = {m.x, m.y + 0.9f, m.z};
            V3 d = tp - p.pos;
            float l = std::max(1e-4f, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
            p.vel = d * (p.homing_speed / l);
        }
        p.vel.y -= p.gravity * dt;
        p.pos = p.pos + p.vel * dt;
        GroundSample g = w.sample_ground(p.pos.x, p.pos.z, p.pos.y);
        if (p.pos.y < g.y - 0.1f) {
            p.alive = false;
            continue;
        }
        float rx = p.pos.x, rz = p.pos.z;
        w.resolve(rx, rz, 0.05f, p.pos.y);
        if (std::hypot(rx - p.pos.x, rz - p.pos.z) > 0.04f) {  // hit a wall / prop
            p.alive = false;
            continue;
        }
        if (p.from_player || p.from_ally) {
            for (auto& m : monsters) {
                if (!m.alive() || m.removed || m.is_player_ally) continue;
                float r = p.radius + m.def->collision_radius;
                float dx = m.x - p.pos.x, dz = m.z - p.pos.z, dy = (m.y + 0.9f) - p.pos.y;
                if (dx * dx + dz * dz <= r * r && std::fabs(dy) < 1.4f) {
                    p.alive = false;
                    int dmg = p.damage;
                    if (p.current_hp_pct > 0) dmg = std::max(1, static_cast<int>(m.hp * p.current_hp_pct));
                    double mult = elemental_multiplier(m.def->id, m.def->family, p.damage_type);
                    dmg = std::max(1, static_cast<int>(pyround(dmg * mult)));
                    if (m.def->incorporeal_miss_chance > 0 && is_physical(p.damage_type) && rng.random() < m.def->incorporeal_miss_chance) {
                        float_text("miss", {m.x, m.y + 1.5f, m.z}, kGrey);
                        break;
                    }
                    damage_monster(m, dmg, p.damage_type, p.pos.x - p.vel.x * 0.1f, p.pos.z - p.vel.z * 0.1f, 2.0f,
                                   p.spell_id.rfind("ammo:", 0) == 0 && weapon ? weapon->name : p.spell_id, p.from_player);
                    break;
                }
            }
        } else {
            // hostile missile: allies first, then the player
            for (auto& m : monsters) {
                if (!m.is_player_ally || !m.alive()) continue;
                float r = p.radius + m.def->collision_radius;
                if ((m.x - p.pos.x) * (m.x - p.pos.x) + (m.z - p.pos.z) * (m.z - p.pos.z) <= r * r) {
                    p.alive = false;
                    damage_monster(m, std::max(1, p.damage), p.damage_type, p.pos.x, p.pos.z, 1.5f, p.owner_name, false);
                    break;
                }
            }
            if (!p.alive || ko) continue;
            float r = p.radius + 0.35f;
            float dx = player.x - p.pos.x, dz = player.z - p.pos.z, dy = (player.y + 0.95f) - p.pos.y;
            if (dx * dx + dz * dz <= r * r && std::fabs(dy) < 1.3f) {
                p.alive = false;
                int dmg = p.damage;
                if (p.current_hp_pct > 0) dmg = std::max(1, static_cast<int>(hp * p.current_hp_pct));
                apply_player_damage(std::max(1, dmg), p.owner_name, p.damage_type);
            }
        }
    }
    projectiles.erase(std::remove_if(projectiles.begin(), projectiles.end(), [](const Projectile& p) { return !p.alive; }), projectiles.end());
}

void Game::update_hazards_beams(float dt) {
    for (auto& h : hazards) {
        h.age += dt;
        if (h.age >= h.max_age) {
            h.alive = false;
            continue;
        }
        if (h.burst) {
            if (h.tick_timer == 0) {
                h.tick_timer = 1;
                if (h.from_player) {
                    for (auto& m : monsters)
                        if (!m.is_player_ally && m.alive() && std::hypot(m.x - h.pos.x, m.z - h.pos.z) <= h.radius + m.def->collision_radius)
                            damage_monster(m, h.damage, h.damage_type, h.pos.x, h.pos.z, 4.0f, "Nova", true);
                } else if (!ko && std::hypot(player.x - h.pos.x, player.z - h.pos.z) <= h.radius) {
                    apply_player_damage(h.damage, h.owner_name, h.damage_type);
                }
            }
            continue;
        }
        h.tick_timer -= dt;
        if (h.tick_timer > 0) continue;
        h.tick_timer = h.tick_interval;
        if (h.from_player) {
            for (auto& m : monsters)
                if (!m.is_player_ally && m.alive() && std::hypot(m.x - h.pos.x, m.z - h.pos.z) <= h.radius)
                    damage_monster(m, h.damage, h.damage_type, h.pos.x, h.pos.z, 0.f, "Void", true);
        } else if (!ko && std::hypot(player.x - h.pos.x, player.z - h.pos.z) <= h.radius) {
            apply_player_damage(h.damage, h.owner_name, h.damage_type);
        }
    }
    hazards.erase(std::remove_if(hazards.begin(), hazards.end(), [](const GroundHazard& h) { return !h.alive; }), hazards.end());
    for (auto& b : beams) {
        b.age += dt;
        Monster* owner = nullptr;
        for (auto& m : monsters)
            if (m.id == b.owner_id) owner = &m;
        if (b.from_player) b.origin = {player.x, player.y + 1.3f, player.z};
        else if (owner && owner->alive()) b.origin = {owner->x, owner->y + 1.3f, owner->z};
        else if (!b.from_player) b.alive = false;
        Monster* tgt = nullptr;
        if (b.target_id == "player") b.target = {player.x, player.y + 1.0f, player.z};
        else
            for (auto& m : monsters)
                if (m.id == b.target_id && m.alive()) {
                    tgt = &m;
                    b.target = {m.x, m.y + 1.0f, m.z};
                }
        float range = std::hypot(b.target.x - b.origin.x, b.target.z - b.origin.z);
        if (b.age >= b.max_age || range > b.max_range || (b.target_id != "player" && !tgt) || (b.target_id == "player" && ko)) {
            b.alive = false;
            continue;
        }
        b.tick_timer -= dt;
        if (b.tick_timer > 0) continue;
        b.tick_timer = b.tick_interval;
        int dmg = static_cast<int>(rng.randint(b.min_damage, std::max(b.min_damage, b.max_damage)));
        if (tgt) damage_monster(*tgt, dmg, b.damage_type, b.origin.x, b.origin.z, 0.5f, "Chain Lightning", b.from_player);
        else apply_player_damage(dmg, b.owner_name, b.damage_type);
    }
    beams.erase(std::remove_if(beams.begin(), beams.end(), [](const ChanneledBeam& b) { return !b.alive; }), beams.end());
}

// ======================================================================= loot
void Game::spawn_item_drop(const InventoryItem& it, V3 pos) {
    ItemDrop d;
    d.item = it;
    d.pos = {pos.x, pos.y + 0.55f, pos.z};
    float a = static_cast<float>(rng.uniform(0, 2 * kPi)), s = static_cast<float>(rng.uniform(1.65, 3.15));
    d.vel = {std::sin(a) * s, 3.4f, std::cos(a) * s};
    item_drops.push_back(d);
}

void Game::spawn_coins(long long c, V3 pos) {
    CoinDrop d;
    d.copper = c;
    d.pos = {pos.x, pos.y + 0.6f, pos.z};
    float a = static_cast<float>(rng.uniform(0, 2 * kPi));
    d.vel = {std::sin(a) * 1.4f, 3.0f, std::cos(a) * 1.4f};
    coin_drops.push_back(d);
}

void Game::roll_monster_item_drop(const Monster& m) {
    const std::string& sp = m.def->id;
    if (sp == "loot_chest" || m.def->family == "critter") return;
    double chance;
    std::vector<std::pair<std::string, double>> w;
    if (sp == "arch_tesseract" || sp == "yeti") {
        chance = 1.0;
        w = {{"common", 10}, {"magic", 55}, {"renowned", 35}};
    } else if (sp == "ogre" || sp == "ogre_mage" || sp == "tesseract" || sp == "chapel_guardian" || sp == "overseer" ||
               sp == "cosmic_tear" || sp == "hierophant" || sp == "mummy") {
        chance = 0.22;
        w = {{"common", 58}, {"magic", 34}, {"renowned", 8}};
    } else {
        chance = 0.10;
        w = {{"common", 72}, {"magic", 25}, {"renowned", 3}};
    }
    if (rng.random() >= chance) return;
    double tot = 0;
    for (auto& p : w) tot += p.second;
    double pick = rng.uniform(0, tot), acc = 0;
    std::string rar = "common";
    for (auto& p : w) {
        acc += p.second;
        if (pick <= acc) {
            rar = p.first;
            break;
        }
    }
    std::vector<std::string> pool;
    for (const auto& id : items.ids_by_rarity(rar))
        if (id != "fragment_of_a_dead_star" && id != "pickaxe" && id != "fishing_rod") pool.push_back(id);
    if (pool.empty()) return;
    const std::string& id = rng.choice(pool);
    const ItemDef* d = items.get(id);
    int qty = d && lower(d->category) == "ammo" ? static_cast<int>(rng.randint(12, 25)) : 1;
    spawn_item_drop(items.make(id, qty, rng), {m.x, m.y, m.z});
}

void Game::roll_chest_items(V3 pos) {
    int n = static_cast<int>(rng.randint(0, 5));
    std::vector<std::string> pool;
    for (const auto& id : items.all_ids())
        if (items.get(id)->in_catalog) pool.push_back(id);
    if (n == 0) message("(No equipment inside.)", kGrey);
    for (int i = 0; i < n; ++i) {
        const std::string& id = rng.choice(pool);
        int qty = lower(items.get(id)->category) == "ammo" ? static_cast<int>(rng.randint(12, 25)) : 1;
        spawn_item_drop(items.make(id, qty, rng), pos);
    }
}

void Game::update_drops(float dt) {
    const IWorld& w = world();
    for (auto& d : item_drops) {
        d.age += dt;
        if (!d.settled) {
            d.vel.y -= 14.f * dt;
            d.pos = d.pos + d.vel * dt;
            float gy = w.sample_ground(d.pos.x, d.pos.z, d.pos.y).y + 0.18f;
            w.resolve(d.pos.x, d.pos.z, 0.15f, d.pos.y);
            if (d.pos.y <= gy) {
                d.pos.y = gy;
                d.vel = {0, 0, 0};
                d.settled = true;
            }
        }
    }
    for (auto& c : coin_drops) {
        c.age += dt;
        c.vel.y -= 14.f * dt;
        c.pos = c.pos + c.vel * dt;
        float gy = w.sample_ground(c.pos.x, c.pos.z, c.pos.y).y + 0.1f;
        if (c.pos.y <= gy) {
            c.pos.y = gy;
            c.vel = {c.vel.x * 0.5f, 0, c.vel.z * 0.5f};
        }
        float d = std::hypot(player.x - c.pos.x, player.z - c.pos.z);
        if (c.age > 0.5f && d < 3.2f && !ko) {  // magnet + collect
            c.pos.x += (player.x - c.pos.x) * std::min(1.f, dt * 8.f);
            c.pos.z += (player.z - c.pos.z) * std::min(1.f, dt * 8.f);
            if (d < 0.7f) {
                copper += c.copper;
                message("Picked up " + format_copper(c.copper) + ".", kGold);
                c.copper = 0;
            }
        }
    }
    coin_drops.erase(std::remove_if(coin_drops.begin(), coin_drops.end(), [](const CoinDrop& c) { return c.copper <= 0; }), coin_drops.end());
}

// ======================================================================= professions & interaction
bool Game::near_campfire(float r) const {
    if (zone_kind_ != ZoneKind::Overworld) return false;
    for (const auto& c : overworld.campfires)
        if (std::hypot(c.x - player.x, c.z - player.z) <= r) return true;
    for (const auto& c : camps)  // explorer camps: the fire sits at the camp centre
        if (std::hypot(c.x - player.x, c.z - player.z) <= r) return true;
    return false;
}

void Game::update_professions(float dt, const InputFrame&) {
    for (auto& h : herbs)
        if (h.depleted) {
            h.respawn_timer -= dt;
            if (h.respawn_timer <= 0) h.depleted = false;
        }
    for (auto& o : ores)
        if (o.depleted_timer > 0) o.depleted_timer -= dt;
    interact_hint.clear();
    if (ko) return;
    // gather animation completes
    if (!gather.kind.empty()) {
        gather.timer += dt;
        player.swing_t = std::fmod(gather.timer * 1.6f, 1.f);
        if (gather.timer >= gather.duration) {
            auto& prof = professions[gather.kind == "mine" ? "mining" : "herbalism"];
            if (gather.kind == "mine") {
                for (auto& o : ores)
                    if (o.id == gather.node_id) {
                        // roll_mineral_yield port
                        int lv = prof.level;
                        std::map<std::string, double> rw{{"common", 52.0}, {"uncommon", 30.0 + (lv - 1) * 1.4},
                                                         {"rare", 15.0 + (lv - 1) * 1.6}, {"mythic", 6.0 + (lv - 1) * 1.1}};
                        std::vector<const Json*> pool;
                        std::vector<double> wts;
                        for (const auto& m : professions_json["minerals"].items())
                            if (m.get_s("deposit_type") == o.type && m.get_s("biome") == o.biome) {
                                pool.push_back(&m);
                                wts.push_back(rw[m.get_s("rarity")] * 4.5);
                            }
                        if (pool.empty())
                            for (const auto& m : professions_json["minerals"].items())
                                if (m.get_s("deposit_type") == o.type) {
                                    pool.push_back(&m);
                                    wts.push_back(rw[m.get_s("rarity")] * 4.5);
                                }
                        if (!pool.empty()) {
                            const Json& m = *pool[rng.choices_index(wts)];
                            bool shiny = rng.random() < std::min(0.26, 0.07 + (lv - 1) * 0.015);
                            float ct = static_cast<float>(m.get_f("min_ct") + (m.get_f("max_ct") - m.get_f("min_ct")) * rng.random());
                            auto& rec = catch_book[m.get_s("id")];
                            ++rec.count;
                            rec.shiny += shiny;
                            rec.best = std::max(rec.best, ct);
                            int xp = professions_json["rarity_xp"].get_i(m.get_s("rarity"), 25);
                            ++prof.total;
                            prof.shiny += shiny;
                            message(std::string("Mined ") + (shiny ? "a PRISTINE " : "") + m.get_s("name") + " (" + fmt_g(std::round(ct * 10) / 10) +
                                        " ct)! +" + std::to_string(xp) + " Mining XP", shiny ? kGold : kGreen);
                            if (prof.add_xp(xp)) message("Mining level " + std::to_string(prof.level) + "!", kGold);
                        }
                        o.depleted_timer = 45.f;
                    }
            } else {
                for (auto& h : herbs)
                    if (h.id == gather.node_id && !h.depleted) {
                        const Json& spec = professions_json["herb_consts"]["HERB_BY_ID"][h.herb_id];
                        int lv = prof.level;
                        double t = std::min(1.0, rng.random() + std::min(0.32, (lv - 1) * 0.03) * 0.45);
                        float g = static_cast<float>(spec.get_f("min_g") + (spec.get_f("max_g") - spec.get_f("min_g")) * t);
                        bool shiny = rng.random() < std::min(0.26, 0.06 + (lv - 1) * 0.015);
                        auto& rec = catch_book[h.herb_id];
                        ++rec.count;
                        rec.shiny += shiny;
                        rec.best = std::max(rec.best, g);
                        std::string iid = "ing_" + h.herb_id + (shiny ? "_shiny" : "");
                        if (items.get(iid)) inventory.add_item(items.make_base(iid));
                        int xp = professions_json["rarity_xp"].get_i(spec.get_s("rarity", "common"), 25);
                        ++prof.total;
                        message(std::string("Gathered ") + (shiny ? "a SHINY " : "") + spec.get_s("name", h.label) + " (" +
                                    fmt_g(std::round(g * 10) / 10) + " g)! +" + std::to_string(xp) + " Herbalism XP", shiny ? kGold : kGreen);
                        if (prof.add_xp(xp)) message("Herbalism level " + std::to_string(prof.level) + "!", kGold);
                        h.depleted = true;
                        h.respawn_timer = h.respawn_duration;
                    }
            }
            gather = {};
            player.swing_t = 0;
        }
    }
    // fishing session
    if (fishing.phase == FishingState::Waiting) {
        fishing.timer -= dt;
        if (fishing.timer <= 0) {
            fishing.phase = FishingState::Bite;
            int lv = professions["fishing"].level;
            fishing.window = 1.1f + std::min(0.75f, (lv - 1) * 0.075f);
            fishing.timer = fishing.window;
            message("Something's biting! Press [F]!", kGold);
        }
    } else if (fishing.phase == FishingState::Bite) {
        fishing.timer -= dt;
        if (fishing.timer <= 0) {
            fishing.phase = FishingState::Idle;
            message("The fish got away...", kGrey);
        }
    }
    // context hints
    if (fishing.phase == FishingState::Bite) interact_hint = "[F] Hook the fish!";
    else if (fishing.phase == FishingState::Waiting) interact_hint = "Waiting for a bite... (move to reel in)";
    else if (zone_kind_ == ZoneKind::Overworld) {
        for (const auto& n : npcs)
            if (std::hypot(n.x - player.x, n.z - player.z) < 3.0f) interact_hint = "[F] Talk to " + n.name;
        if (interact_hint.empty())
            for (const auto& h : herbs)
                if (!h.depleted && std::hypot(h.x - player.x, h.z - player.z) < 1.75f) interact_hint = "[F] Gather " + h.label;
        if (interact_hint.empty())
            for (const auto& o : ores)
                if (o.depleted_timer <= 0 && std::hypot(o.x - player.x, o.z - player.z) < 2.2f) interact_hint = "[F] Mine " + o.label;
        if (interact_hint.empty() && near_campfire(3.5f)) interact_hint = "[F] Cook at the campfire";
        if (interact_hint.empty()) {
            float yaw = player.facing_deg * kDeg2Rad;
            float fx = player.x + std::sin(yaw) * 2.6f, fz = player.z + std::cos(yaw) * 2.6f;
            if (overworld.sample_ground(fx, fz, player.y).water && !player.in_water && inventory.get_equipped("profession", "fishing_rod"))
                interact_hint = "[F] Cast your fishing line";
        }
    } else if (zone_kind_ == ZoneKind::Tomb && tomb_world_) {
        const TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(tomb_room_)];
        if (r.puzzle != "none" && r.puzzle != "treasure_chest" && !tomb_puzzle_solved_[tomb_room_] && std::hypot(player.x, player.z) < 3.2f)
            interact_hint = "[F] Work the " + r.puzzle + " mechanism";
        for (const auto& m : monsters)
            if (m.is_locked && m.alive() && std::hypot(m.x - player.x, m.z - player.z) < 2.4f) interact_hint = "[F] Inspect the lock";
    }
    for (const auto& d : item_drops)
        if (d.settled && std::hypot(d.pos.x - player.x, d.pos.z - player.z) < 1.6f) interact_hint = "[F] Pick up " + d.item.name;
}

void Game::handle_interact() {
    player.active_emote.clear();
    // 1. item drops
    for (size_t i = 0; i < item_drops.size(); ++i) {
        ItemDrop& d = item_drops[i];
        if (d.settled && std::hypot(d.pos.x - player.x, d.pos.z - player.z) < 1.6f) {
            if (inventory.add_item(d.item)) {
                message("Picked up " + d.item.name + (d.item.quantity > 1 ? " x" + std::to_string(d.item.quantity) : "") + ".", kGreen);
                item_drops.erase(item_drops.begin() + static_cast<long>(i));
            } else {
                message("Your pack is full!", kRed);
            }
            return;
        }
    }
    // 2. fishing hook
    if (fishing.phase == FishingState::Bite) {
        auto& prof = professions["fishing"];
        int lv = prof.level;
        std::string biome = overworld.biome_at(player.x, player.z);
        static const std::map<std::string, std::string> bmap{{"taiga", "alpine"}, {"prairie", "valley"}, {"fen", "valley"},
                                                             {"hollow", "valley"}, {"badlands", "mesa"}, {"caldera", "mesa"},
                                                             {"dwarven", "mesa"}};
        if (bmap.count(biome)) biome = bmap.at(biome);
        std::vector<const Json*> pool;
        std::vector<double> wts;
        std::map<std::string, double> bw{{"common", 54.0}, {"uncommon", 28.0 + (lv - 1) * 1.4}, {"rare", 13.0 + (lv - 1) * 1.6},
                                         {"mythic", 4.0 + (lv - 1) * 1.0}};
        for (const auto& f : professions_json["fish"].items())
            if (f.get_s("biome") == biome) pool.push_back(&f);
        if (pool.empty())
            for (const auto& f : professions_json["fish"].items()) pool.push_back(&f);
        for (auto* f : pool) wts.push_back(bw[f->get_s("rarity")]);
        const Json& sp = *pool[rng.choices_index(wts)];
        bool shiny = rng.random() < std::min(0.25, 0.06 + (lv - 1) * 0.015);
        float cm = static_cast<float>(sp.get_f("min_cm") + (sp.get_f("max_cm") - sp.get_f("min_cm")) * rng.random());
        cm = std::round(cm * 10) / 10;
        auto& rec = catch_book[sp.get_s("id")];
        ++rec.count;
        rec.shiny += shiny;
        rec.best = std::max(rec.best, cm);
        std::string iid = "ing_" + sp.get_s("id") + (shiny ? "_shiny" : "");
        if (items.get(iid)) inventory.add_item(items.make_base(iid));
        int xp = professions_json["rarity_xp"].get_i(sp.get_s("rarity"), 25);
        ++prof.total;
        prof.shiny += shiny;
        message(std::string("Caught ") + (shiny ? "a SHINY " : "a ") + sp.get_s("name") + " (" + fmt_g(cm) + " cm)! +" + std::to_string(xp) +
                    " Fishing XP",
                shiny ? kGold : kGreen);
        if (prof.add_xp(xp)) message("Fishing level " + std::to_string(prof.level) + "!", kGold);
        fishing.phase = FishingState::Idle;
        return;
    }
    if (zone_kind_ == ZoneKind::Tomb && tomb_world_) {
        for (auto& m : monsters)
            if (m.is_locked && m.alive() && std::hypot(m.x - player.x, m.z - player.z) < 2.4f) {
                message("A sturdy lock. Cast a Fiddle spell to tinker with it, or find another way.", kGold);
                return;
            }
        const TombRoom& r = tomb_runtime_.rooms[static_cast<size_t>(tomb_room_)];
        if (r.puzzle != "none" && r.puzzle != "treasure_chest" && !tomb_puzzle_solved_[tomb_room_] && std::hypot(player.x, player.z) < 3.2f) {
            tomb_puzzle_solved_[tomb_room_] = true;
            message("The " + r.puzzle + " mechanism grinds into place. The way forward is clear!", kGold);
        }
        return;
    }
    if (zone_kind_ != ZoneKind::Overworld) return;
    // 3. NPCs
    for (auto& n : npcs)
        if (std::hypot(n.x - player.x, n.z - player.z) < 3.0f) {
            talking_to = n.id;
            if (!n.lines.empty()) {
                n.chat = n.lines[static_cast<size_t>(n.line_idx % static_cast<int>(n.lines.size()))];
                n.line_idx++;
                n.chat_until = time_s + 5.f;
                dialogue(n.name, biome_short(), n.chat, {255, 228, 152});
            }
            // Shop-keepers open their stall; everyone else (fortune teller, astronomer, ...) just talks.
            open_shop = n.shop_id == "faire_mercenaries" ? "mercenaries" : n.shop_id;
            return;
        }
    // 4. gather nodes
    for (auto& h : herbs)
        if (!h.depleted && std::hypot(h.x - player.x, h.z - player.z) < 1.75f) {
            gather = {"herb", 0, 1.1f, h.id};
            player.facing_deg = std::atan2(h.x - player.x, h.z - player.z) * kRad2Deg;
            return;
        }
    for (auto& o : ores)
        if (o.depleted_timer <= 0 && std::hypot(o.x - player.x, o.z - player.z) < 2.2f) {
            if (!inventory.get_equipped("profession", "pickaxe")) {
                message("You need to equip a pickaxe to mine.", kRed);
                return;
            }
            float mult = std::max(0.48f, 1.f - (professions["mining"].level - 1) * 0.055f);
            gather = {"mine", 0, 2.2f * mult, o.id};
            player.facing_deg = std::atan2(o.x - player.x, o.z - player.z) * kRad2Deg;
            return;
        }
    // 5. campfire cooking
    if (near_campfire(3.5f)) {
        open_cooking();
        return;
    }
    // 6. fishing cast
    float yaw = player.facing_deg * kDeg2Rad;
    float fx = player.x + std::sin(yaw) * 2.6f, fz = player.z + std::cos(yaw) * 2.6f;
    if (overworld.sample_ground(fx, fz, player.y).water && !player.in_water) {
        if (!inventory.get_equipped("profession", "fishing_rod")) {
            message("You need to equip a fishing rod to fish.", kRed);
            return;
        }
        float mult = std::max(0.48f, 1.f - (professions["fishing"].level - 1) * 0.055f);
        fishing.phase = FishingState::Waiting;
        fishing.timer = static_cast<float>(rng.uniform(2.5, 7.0)) * mult;
        fishing.bobber = {fx, overworld.terrain.water(fx, fz), fz};
        message("You cast your line...", kGrey);
    }
}

void Game::update_npcs(float dt) {
    if (zone_kind_ != ZoneKind::Overworld) return;
    for (auto& n : npcs) {
        float d = std::hypot(n.x - player.x, n.z - player.z);
        if (d < 5.f) {
            float tgt = std::atan2(player.x - n.x, player.z - n.z) * kRad2Deg;
            n.facing = wrap_deg(n.facing + wrap_deg(tgt - n.facing) * (1.f - std::exp(-3.f * dt)));
        }
        if (talking_to == n.id && d > 6.f) {
            talking_to.clear();
            open_shop.clear();
        }
    }
    const Json& idle = npcs_json["lines"]["_IDLE_LINES"];
    for (size_t i = 0; i < wanderers.size(); ++i) {
        WandererState& w = wanderers[i];
        const Json& prof = npcs_json["wanderers"][i];
        const Json& wps = prof["waypoints"];
        float dx = w.tx - w.x, dz = w.tz - w.z, d = std::hypot(dx, dz);
        if (d < 0.3f) {
            w.speed_ratio = std::max(0.f, w.speed_ratio - dt * 4.f);
            w.wait -= dt;
            if (w.wait <= 0 && wps.size() > 0) {
                const Json& p = wps[static_cast<size_t>(rng.randbelow(wps.size()))];
                w.tx = p[0].f() + static_cast<float>(rng.uniform(-1.0, 1.0));
                w.tz = p[1].f() + static_cast<float>(rng.uniform(-1.0, 1.0));
                w.wait = static_cast<float>(rng.uniform(3.0, 9.0));
                std::string bid = overworld.biome_at(w.x, w.z);
                const Json& pool = idle[bid].is_array() && idle[bid].size() > 0 ? idle[bid] : idle["mesa"];  // _IDLE_LINES is per-biome
                if (pool.is_array() && pool.size() > 0 && rng.random() < 0.15) {
                    w.chat = pool[static_cast<size_t>(rng.randbelow(pool.size()))].s();
                    w.chat_until = time_s + 4.f;
                    // MMO general chat: "[Biome] name: text" (shows on the All + Dialogue tabs)
                    auto bn = overworld.biome_names.find(bid);
                    std::string tag = bn != overworld.biome_names.end() ? bn->second.substr(0, bn->second.find(' ')) : bid;
                    for (size_t ci = 1; ci < tag.size(); ++ci) tag[ci] = static_cast<char>(std::tolower(static_cast<unsigned char>(tag[ci])));
                    push_log(log, {w.chat, {196, 226, 255}, time_s, "general", w.name, tag, false});
                }
            }
        } else {
            float step = std::min(d, w.speed * dt);
            float nx = w.x + dx / d * step, nz = w.z + dz / d * step;
            overworld.resolve(nx, nz, 0.35f, w.y);
            w.x = nx;
            w.z = nz;
            w.y = overworld.sample_ground(w.x, w.z, w.y).y;
            w.facing = wrap_deg(w.facing + wrap_deg(std::atan2(dx, dz) * kRad2Deg - w.facing) * (1.f - std::exp(-8.f * dt)));
            w.speed_ratio = std::min(1.f, w.speed_ratio + dt * 4.f) * 0.75f;
            w.walk_phase = std::fmod(w.walk_phase + dt * (4.5f + w.speed * 1.45f), 6.2831853f);
        }
    }
}

void Game::update_zone_transitions() {
    if (portal_cooldown_ > 0) return;
    if (zone_kind_ == ZoneKind::Overworld) {
        if (const Portal* p = overworld.portal_at(player.x, player.z)) {
            if (p->zone.rfind("tomb:", 0) == 0) enter_tomb(p->zone.substr(5), p->ret_x, p->ret_z, p->ret_facing);
            else enter_interior(p->zone, p->ret_x, p->ret_z, p->ret_facing);
        }
        return;
    }
    if (zone_kind_ == ZoneKind::Interior && interior_) {
        if (interior_->near_exit(player.x, player.z)) {
            message("You step back outside.", kBlue);
            enter_overworld(ret_x_, ret_z_, ret_facing_);
        }
        return;
    }
    if (zone_kind_ == ZoneKind::Tomb && tomb_world_) {
        if (tomb_world_->near_return_portal(player.x, player.z)) {
            message("The return portal whisks you back to the surface.", kBlue);
            enter_overworld(ret_x_, ret_z_, ret_facing_);
            return;
        }
        if (const auto* door = tomb_world_->find_nearby_door(player.x, player.z, 1.25f)) {
            if (door->second == OVERWORLD_EXIT_ID) {
                message("You climb back out into daylight.", kBlue);
                enter_overworld(ret_x_, ret_z_, ret_facing_);
                return;
            }
            if (tomb_door_blocked(door->first)) {
                if (static_cast<int>(time_s * 2) % 6 == 0) message("The way is sealed until this chamber is cleared.", kRed);
                portal_cooldown_ = 0.5f;
                return;
            }
            tomb_cleared_[tomb_room_] = tomb_room_solved(tomb_room_);
            enter_tomb_room(door->second, dir_opposite(door->first));
        }
    }
}

// ======================================================================= inventory / vendors / cooking
void Game::use_slot(int idx) {
    ItemPtr it = inventory.get_slot(idx);
    if (!it) return;
    std::string cat = lower(it->category);
    if (cat == "consumable") {
        const ItemDef* d = items.get(it->item_id);
        int heal = d ? d->heal_hp : 0;
        if (heal <= 0) {
            std::string e = it->stat("Effect");
            for (size_t i = 0; i < e.size(); ++i)
                if (std::isdigit(static_cast<unsigned char>(e[i]))) {
                    heal = std::atoi(e.c_str() + i);
                    break;
                }
        }
        auto r = inventory.consume_slot(idx);
        if (r.ok) {
            int before = hp;
            hp = std::min(max_hp(), hp + std::max(0, heal));
            message(r.msg + (hp > before ? " (+" + std::to_string(hp - before) + " HP)" : ""), kGreen);
        }
        return;
    }
    auto [ok, msg] = inventory.equip_slot(idx);
    message(msg, ok ? kWhite : kRed);
    inventory.normalize_equipment();
    recompute_stats();
}

void Game::drop_slot(int idx) {
    ItemPtr it = inventory.get_slot(idx);
    if (!it) return;
    if (it->equipped) {
        message("Unequip " + it->name + " before dropping it.", kRed);
        return;
    }
    InventoryItem copy = *inventory.remove_slot(idx);
    spawn_item_drop(copy, {player.x, player.y, player.z});
    message("Dropped " + copy.name + ".", kGrey);
}

std::vector<ShopEntry> Game::shop_stock(const std::string& shop_id) {
    std::vector<ShopEntry> out;
    auto add = [&](const InventoryItem& it) { out.push_back({it, vendor_buy_unit_price(it.value_copper, it.stackable) * std::max(1, it.quantity)}); };
    PyRandom r(static_cast<uint64_t>(std::hash<std::string>{}(shop_id)) + static_cast<uint64_t>(day_time / 6.f));
    if (shop_id == "mercenaries") {
        for (const char* sp : {"merc_barbarian", "merc_rogue", "merc_hedge_mage"})
            if (const MonsterDef* d = monster_db.get(sp)) {
                InventoryItem it;
                it.item_id = sp;
                it.name = d->name;
                it.category = "mercenary";
                it.description = "Hire " + d->name + " (Lv " + std::to_string(d->level) + ", " + std::to_string(d->max_hp) + " HP) to fight at your side.";
                out.push_back({it, d->level * 150 * MERCENARY_COST_SCALE});
            }
        return out;
    }
    for (const auto& id : items.all_ids()) {
        const ItemDef* d = items.get(id);
        if (!d->in_catalog) continue;
        std::string cat = lower(d->category), sub = lower(d->subtype);
        bool take = false;
        if (shop_id == "faire_armor") take = cat == "armor" || (cat == "shield" && d->vendor_sold_explicit);
        else if (shop_id == "faire_trinkets") take = cat == "trinket" && id != "fragment_of_a_dead_star";
        else if (shop_id == "faire_apothecary" || shop_id == "alpine_hermit") take = cat == "consumable";
        else if (shop_id == "faire_magic_weapons") take = cat == "weapon" && sub == "staff";
        else {
            if (cat == "weapon" && (sub == "sword" || sub == "dagger" || sub == "axe" || sub == "crossbow" || sub == "bow" || sub == "slingshot"))
                take = d->vendor_sold;
            else if (cat == "ammo") {
                InventoryItem it = items.make(id, d->vendor_bundle_size, r);
                add(it);
            }
        }
        if (take) add(items.make(id, 1, r));
    }
    if (shop_id == "faire_weapons" || shop_id.empty()) {
        std::vector<std::string> maces;
        for (const auto& id : items.all_ids()) {
            const ItemDef* d = items.get(id);
            if (d->in_catalog && lower(d->category) == "weapon" && lower(d->subtype) == "mace" && d->vendor_sold_explicit) maces.push_back(id);
        }
        for (int k = 0; k < 5 && !maces.empty(); ++k) {
            std::vector<double> w;
            for (const auto& m : maces) w.push_back(items.get(m)->rarity == "common" ? 3.5 : 1.0);
            size_t i = r.choices_index(w);
            add(items.make(maces[i], 1, r));
            maces.erase(maces.begin() + static_cast<long>(i));
        }
    }
    return out;
}

bool Game::buy(const std::string& shop_id, int idx) {
    auto stock = shop_stock(shop_id);
    if (idx < 0 || idx >= static_cast<int>(stock.size())) return false;
    const ShopEntry& e = stock[static_cast<size_t>(idx)];
    if (shop_id == "mercenaries") return hire_mercenary(e.item.item_id);
    if (copper < e.price) {
        message("Not enough coin! " + e.item.name + " costs " + format_copper(e.price) + ".", kRed);
        return false;
    }
    if (!inventory.add_item(e.item)) {
        message("Your pack is full!", kRed);
        return false;
    }
    copper -= e.price;
    for (auto& n : npcs)
        if (n.shop_id == shop_id) n.purse += e.price;
    message("Bought " + e.item.name + " for " + format_copper(e.price) + ".", kGold);
    return true;
}

bool Game::sell(int slot) {
    ItemPtr it = inventory.get_slot(slot);
    if (!it) return false;
    if (it->equipped) {
        message("Unequip " + it->name + " before selling it.", kRed);
        return false;
    }
    if (it->item_id == "pickaxe" || it->item_id == "fishing_rod") {
        message("You'd better hang on to your profession tools.", kRed);
        return false;
    }
    int price = vendor_sell_unit_price(it->value_copper, it->stackable) * std::max(1, it->quantity);
    copper += price;
    message("Sold " + it->name + (it->quantity > 1 ? " x" + std::to_string(it->quantity) : "") + " for " + format_copper(price) + ".", kGold);
    inventory.remove_slot(slot);
    return true;
}

bool Game::recharge_staves() {
    long long cost = 0;
    int missing = 0;
    std::vector<ItemPtr> dep;
    for (auto& b : inventory.bags)
        for (auto& it : b.slots)
            if (it && it->max_charges > 0 && it->charges < it->max_charges) {
                dep.push_back(it);
                missing += it->max_charges - it->charges;
                cost += static_cast<long long>(it->max_charges - it->charges) * staff_recharge_cost_per_charge(it->value_copper, it->max_charges);
            }
    if (dep.empty()) {
        message("All of your magic staves are already fully charged!", kGrey);
        return false;
    }
    if (copper < cost) {
        message("Not enough coin! Recharging " + std::to_string(missing) + " charge(s) costs " + format_copper(cost) + ".", kRed);
        return false;
    }
    copper -= cost;
    int restored = 0;
    for (auto& it : dep) restored += it->recharge_full();
    message("Recharged " + std::to_string(dep.size()) + (dep.size() == 1 ? " stave" : " staves") + " (+" + std::to_string(restored) +
                " charges) for " + format_copper(cost) + "!",
            kGold);
    return true;
}

bool Game::can_cook(const Recipe& r) const {
    auto it = professions.find("cooking");
    if (it != professions.end() && it->second.level < r.min_level) return false;
    for (const auto& [ing, n] : r.ingredients) {
        int have = 0;
        for (const auto& b : inventory.bags)
            for (const auto& s : b.slots)
                if (s && (s->item_id == ing || s->item_id == ing + "_shiny")) have += s->quantity;
        if (have < n) return false;
    }
    return true;
}

bool Game::cook(const Recipe& r) {
    if (!can_cook(r)) {
        message("You lack the ingredients (or Cooking level) for " + r.name + ".", kRed);
        return false;
    }
    for (const auto& [ing, n] : r.ingredients) {
        int need = n;
        for (auto& b : inventory.bags)
            for (int i = 0; i < static_cast<int>(b.slots.size()) && need > 0; ++i) {
                auto& s = b.slots[static_cast<size_t>(i)];
                if (s && (s->item_id == ing || s->item_id == ing + "_shiny")) {
                    int take = std::min(need, s->quantity);
                    s->quantity -= take;
                    need -= take;
                    if (s->quantity <= 0) b.remove(i);
                }
            }
    }
    inventory.add_item(items.make_base(r.item_id));
    auto& prof = professions["cooking"];
    int xp = professions_json["rarity_xp"].get_i(r.rarity, 25);
    message("Cooked " + r.name + "! +" + std::to_string(xp) + " Cooking XP", kGreen);
    if (prof.add_xp(xp)) message("Cooking level " + std::to_string(prof.level) + "!", kGold);
    return true;
}

bool Game::hire_mercenary(const std::string& species) {
    const MonsterDef* d = monster_db.get(species);
    if (!d) return false;
    for (const auto& m : monsters)
        if (m.is_mercenary && m.alive()) {
            message("You already have a mercenary in your employ.", kRed);
            return false;
        }
    long long cost = static_cast<long long>(d->level) * 150 * MERCENARY_COST_SCALE;
    if (copper < cost) {
        message("Not enough coin! Hiring " + d->name + " costs " + format_copper(cost) + ".", kRed);
        return false;
    }
    copper -= cost;
    float x = player.x + 1.6f, z = player.z - 1.2f;
    world().resolve(x, z, d->collision_radius, player.y);
    Monster m = Monster::spawn(*d, spells, "merc_" + std::to_string(++seq_), x, world().sample_ground(x, z, player.y).y, z, "aggressive",
                               player.facing_deg, rng.getrandbits(32));
    m.is_player_ally = true;
    m.is_mercenary = true;
    m.formation_slot = ally_count();
    monsters.push_back(std::move(m));
    message(d->name + " joins your party for " + format_copper(cost) + "!", kGold);
    return true;
}

// ======================================================================= persistence
Json Game::to_json() const {
    Json j = Json::object();
    j.set("version", 1);
    Json p = Json::object();
    bool outdoors = zone_kind_ == ZoneKind::Overworld;
    p.set("x", outdoors ? player.x : ret_x_);
    p.set("z", outdoors ? player.z : ret_z_);
    p.set("facing", outdoors ? player.facing_deg : ret_facing_);
    p.set("hp", hp);
    p.set("copper", static_cast<double>(copper));
    p.set("total_defeated", total_defeated);
    p.set("day_time", day_time);
    j.set("player", p);
    Json pr = Json::object();
    pr.set("level", progression.level);
    pr.set("xp", progression.xp);
    pr.set("unspent_stat_points", progression.unspent_stat_points);
    Json al = Json::object();
    for (const auto& kv : progression.allocated) al.set(kv.first, kv.second);
    pr.set("allocated", al);
    j.set("progression", pr);
    j.set("inventory", inventory.to_json());
    Json profs = Json::object();
    for (const auto& kv : professions) {
        Json o = Json::object();
        o.set("level", kv.second.level);
        o.set("xp", kv.second.xp);
        o.set("total", kv.second.total);
        o.set("shiny", kv.second.shiny);
        profs.set(kv.first, o);
    }
    j.set("professions", profs);
    Json cb = Json::object();
    for (const auto& kv : catch_book) {
        Json o = Json::object();
        o.set("count", kv.second.count);
        o.set("shiny", kv.second.shiny);
        o.set("best", kv.second.best);
        cb.set(kv.first, o);
    }
    j.set("catch_book", cb);
    Json camps_j = Json::array();
    for (const auto& c : camps) {
        Json o = Json::object();
        o.set("x", c.x);
        o.set("y", c.y);
        o.set("z", c.z);
        o.set("yaw_deg", c.yaw);
        camps_j.push(o);
    }
    j.set("player_camps", camps_j);
    Json kd = Json::array();
    for (const auto& d : known_dishes) kd.push(d);
    j.set("known_dishes", kd);
    Json st = Json::object();
    st.set("weapon_drawn", weapon_drawn);
    st.set("time_speed", time_speed);
    st.set("show_enemy_health_bars", show_enemy_bars);
    j.set("settings", st);
    return j;
}

bool Game::from_json(const Json& j) {
    if (!j.is_object()) return false;
    const Json& pr = j["progression"];
    progression.set_level(std::max(1, pr.get_i("level", 1)));
    progression.xp = pr.get_i("xp");
    progression.unspent_stat_points = pr.get_i("unspent_stat_points");
    for (const auto& kv : pr["allocated"].entries()) progression.allocated[kv.first] = kv.second.i();
    inventory = Inventory::from_json(j["inventory"], items);
    inventory.requirement_provider = [this]() {
        StatBlock a;
        for (int k = 0; k < 4; ++k) a[k] = progression.allocated[STAT_KEYS[k]];
        return std::make_pair(progression.level, a);
    };
    inventory.set_paper_doll(true);
    for (const auto& kv : j["professions"].entries()) {
        auto& p = professions[kv.first];
        p.name = kv.first;
        p.level = kv.second.get_i("level", 1);
        p.xp = kv.second.get_i("xp");
        p.total = kv.second.get_i("total");
        p.shiny = kv.second.get_i("shiny");
    }
    for (const auto& kv : j["catch_book"].entries())
        catch_book[kv.first] = {kv.second.get_i("count"), kv.second.get_i("shiny"), kv.second.get_f("best")};
    const Json& p = j["player"];
    copper = static_cast<long long>(p["copper"].num(0));
    total_defeated = p.get_i("total_defeated");
    day_time = p.get_f("day_time", 17.5f);
    camps.clear();
    for (const auto& c : j["player_camps"].items()) camps.push_back({c.get_f("x"), c.get_f("y"), c.get_f("z"), c.get_f("yaw_deg")});
    known_dishes.clear();
    for (const auto& d : j["known_dishes"].items()) known_dishes.insert(d.s());
    weapon_drawn = j["settings"].get_b("weapon_drawn", true);
    time_speed = j["settings"].get_f("time_speed", 0.015f);
    show_enemy_bars = j["settings"].get_b("show_enemy_health_bars", true);
    recompute_stats();
    hp = std::clamp(p.get_i("hp", max_hp()), 1, max_hp());
    enter_overworld(p.get_f("x"), p.get_f("z"), p.get_f("facing"));
    return true;
}

bool Game::save(const std::string& path) const { return to_json().save_file(path, 1); }

bool Game::load_save(const std::string& path) {
    std::string err;
    Json j = Json::load_file(path, &err);
    if (!j.is_object()) return false;
    return from_json(j);
}

}  // namespace mesa
