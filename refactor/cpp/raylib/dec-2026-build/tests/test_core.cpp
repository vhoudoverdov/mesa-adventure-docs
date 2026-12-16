// Headless tests for the engine-free core (no raylib linked). Two kinds:
//  * golden parity: values produced by the Python game (tools/golden.py -> data/golden/golden.json)
//  * behaviour: whole-game scenarios driven through Game::update (combat, KO, zoning, tombs, saves, shops)
// Run from the build root:  .\build.ps1 -Test
#include <cmath>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "../src/core/game.hpp"

using namespace mesa;

static int g_fail = 0, g_pass = 0;
static std::string g_cur;
#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (cond) ++g_pass;                                           \
        else {                                                        \
            ++g_fail;                                                 \
            std::printf("  FAIL [%s] %s:%d: ", g_cur.c_str(), __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                                 \
            std::printf("\n");                                        \
        }                                                             \
    } while (0)

static void run(const char* name, const std::function<void()>& fn) {
    g_cur = name;
    int before = g_fail;
    fn();
    std::printf("%s %s\n", g_fail == before ? "[ok]  " : "[FAIL]", name);
}

static Json golden;
static Game* game_ptr = nullptr;
static Game& G() { return *game_ptr; }

// ------------------------------------------------------------------ golden parity
static void t_xp() {
    for (const auto& kv : golden["xp_needed"].entries())
        CHECK(xp_needed_for_next_level(std::stoi(kv.first)) == kv.second.i(), "level %s: %d vs %d", kv.first.c_str(),
              xp_needed_for_next_level(std::stoi(kv.first)), kv.second.i());
    for (const auto& r : golden["scaled_xp"].items())
        CHECK(scaled_monster_xp(r[0].i(), r[1].i(), r[2].i()) == r[3].i(), "scaled_xp(%d,%d,%d)=%d want %d", r[0].i(), r[1].i(), r[2].i(),
              scaled_monster_xp(r[0].i(), r[1].i(), r[2].i()), r[3].i());
}

static void t_economy() {
    for (const auto& r : golden["common_value"].items())
        CHECK(common_item_value(r[0].i(), r[1].b()) == r[2].i(), "common_item_value(%d,%d)", r[0].i(), r[1].b());
    for (const auto& r : golden["rolled_value"].items())
        CHECK(rolled_item_value(r[0].i(), r[1].s(), r[2].num(), r[3].i()) == r[4].i(), "rolled_item_value(%d,%s,%g,%d)=%d want %d", r[0].i(),
              r[1].s().c_str(), r[2].num(), r[3].i(), rolled_item_value(r[0].i(), r[1].s(), r[2].num(), r[3].i()), r[4].i());
    for (const auto& r : golden["vendor"].items()) {
        CHECK(vendor_buy_unit_price(r[0].i(), r[1].b()) == r[2].i(), "buy(%d,%d)=%d want %d", r[0].i(), r[1].b(),
              vendor_buy_unit_price(r[0].i(), r[1].b()), r[2].i());
        CHECK(vendor_sell_unit_price(r[0].i(), r[1].b()) == r[3].i(), "sell(%d,%d)=%d want %d", r[0].i(), r[1].b(),
              vendor_sell_unit_price(r[0].i(), r[1].b()), r[3].i());
    }
    for (const auto& r : golden["staff_recharge"].items())
        CHECK(staff_recharge_cost_per_charge(r[0].i(), r[1].i()) == r[2].i(), "recharge(%d,%d)", r[0].i(), r[1].i());
    for (const auto& r : golden["format_copper"].items())
        CHECK(format_copper(r[0].i64()) == r[1].s(), "format_copper(%lld)='%s' want '%s'", static_cast<long long>(r[0].i64()),
              format_copper(r[0].i64()).c_str(), r[1].s().c_str());
}

static void t_elements_blocking() {
    for (const auto& r : golden["elemental"].items()) {
        double m = elemental_multiplier(r[0].s(), r[1].s(), r[2].s());
        CHECK(std::fabs(m - r[3].num()) < 1e-9, "%s/%s vs %s: %g want %g", r[0].s().c_str(), r[1].s().c_str(), r[2].s().c_str(), m, r[3].num());
    }
    for (const auto& r : golden["block_chance"].items())
        CHECK(std::fabs(block_chance(r[0].num()) - r[1].num()) < 1e-9, "block_chance(%g)", r[0].num());
}

static void t_pyrandom() {
    for (const auto& kv : golden["pyrandom"].entries()) {
        PyRandom r(std::stoull(kv.first));
        const Json& e = kv.second;
        for (const auto& v : e["random"].items()) CHECK(r.random() == v.num(), "seed %s random()", kv.first.c_str());
        for (const auto& v : e["randint"].items()) CHECK(r.randint(0, 100) == v.i64(), "seed %s randint", kv.first.c_str());
        for (const auto& v : e["bits"].items()) CHECK(r.getrandbits(32) == static_cast<uint64_t>(v.i64()), "seed %s getrandbits", kv.first.c_str());
        for (const auto& v : e["uniform"].items()) CHECK(std::fabs(r.uniform(-3, 5) - v.num()) < 1e-12, "seed %s uniform", kv.first.c_str());
        std::vector<int> pool;
        for (int i = 0; i < 17; ++i) pool.push_back(i);
        for (const auto& v : e["choice"].items()) CHECK(r.choice(pool) == v.i(), "seed %s choice", kv.first.c_str());
    }
}

static void t_terrain() {
    const OverworldWorld& w = G().overworld;
    double err_sum = 0, err_max = 0;
    int n = 0, biome_ok = 0, water_ok = 0;
    for (const auto& r : golden["terrain"].items()) {
        float x = r[0].f(), z = r[1].f();
        double e = std::fabs(w.terrain.height(x, z) - r[2].num());
        err_sum += e;
        err_max = std::max(err_max, e);
        biome_ok += w.terrain.biome(x, z) == r[4].i();
        water_ok += std::fabs(w.terrain.water(x, z) - r[3].num()) < 0.05;
        ++n;
    }
    std::printf("        terrain: mean |dh| %.4f, max %.3f, biome agreement %.1f%%, water %.1f%% over %d random points\n", err_sum / n, err_max,
                100.0 * biome_ok / n, 100.0 * water_ok / n, n);
    CHECK(err_sum / n < 0.06, "mean height error %.4f", err_sum / n);
    CHECK(biome_ok >= n * 0.95, "biome agreement %d/%d", biome_ok, n);
    CHECK(water_ok >= n * 0.95, "water agreement %d/%d", water_ok, n);
}

// ------------------------------------------------------------------ data integrity
static void t_catalogs() {
    CHECK(G().monster_db.all().size() >= 60, "monsters: %zu", G().monster_db.all().size());
    CHECK(G().spells.all().size() >= 40, "spells: %zu", G().spells.all().size());
    CHECK(G().items.all_ids().size() >= 200, "items: %zu", G().items.all_ids().size());
    int casts = 0;
    PyRandom rng(3);
    for (const auto& kv : G().spells.all()) {
        CastOutput o = cast_spell(kv.second, "t", "T", {0, 1, 0}, {5, 1, 5}, rng, true);
        casts += static_cast<int>(o.projectiles.size() + o.hazards.size() + o.beams.size());
    }
    CHECK(casts >= 10, "offensive spells produced %d effects", casts);
    // every spawn references a known species, every NPC has a rig name, every recipe a known output item
    for (const auto& m : G().overworld.raw["monsters"].items())
        CHECK(G().monster_db.get(m.get_s("species")) != nullptr, "unknown species %s", m.get_s("species").c_str());
    for (const auto& r : G().recipes()) CHECK(G().items.get(r.item_id) != nullptr, "recipe %s -> %s", r.name.c_str(), r.item_id.c_str());
}

static void t_tomb_graphs() {
    int layouts = 0;
    for (const auto& kv : G().tomb_layouts)
        for (const auto& L : kv.second) {
            ++layouts;
            CHECK(!L.rooms.empty(), "%s empty", kv.first.c_str());
            bool exit = false;
            std::set<int> seen{0};
            std::vector<int> stack{0};
            while (!stack.empty()) {
                int r = stack.back();
                stack.pop_back();
                for (const auto& d : L.rooms[static_cast<size_t>(r)].doors) {
                    if (d.second == OVERWORLD_EXIT_ID) {
                        exit = true;
                        continue;
                    }
                    CHECK(d.second >= 0 && d.second < static_cast<int>(L.rooms.size()), "bad door target");
                    const TombRoom& t = L.rooms[static_cast<size_t>(d.second)];
                    CHECK(t.door_target(dir_opposite(d.first)) == r, "%s seed %d: door %d.%s -> %d not mirrored", kv.first.c_str(), L.seed, r,
                          d.first.c_str(), d.second);
                    if (seen.insert(d.second).second) stack.push_back(d.second);
                }
            }
            CHECK(exit, "%s seed %d has no overworld exit", kv.first.c_str(), L.seed);
            CHECK(seen.size() == L.rooms.size(), "%s seed %d: %zu/%zu rooms reachable", kv.first.c_str(), L.seed, seen.size(), L.rooms.size());
        }
    CHECK(layouts == 32, "tomb layouts: %d", layouts);
}

static void t_interiors() {
    for (const char* z : {"tavern", "library", "temple", "fortress", "bell_shrine", "castle"}) {
        InteriorWorld w;
        std::string err;
        CHECK(w.load(G().data_dir, z, &err), "%s: %s", z, err.c_str());
        GroundSample s = w.sample_ground(w.entry_spawn.x, w.entry_spawn.z, 0.6f);
        CHECK(std::fabs(s.y) < 0.6f, "%s entry floor y=%.2f", z, s.y);
        CHECK(w.camera_bounds(w.entry_spawn.x, 0, w.entry_spawn.z).has_value(), "%s has camera bounds", z);
    }
}

// ------------------------------------------------------------------ behaviour
static void fresh(uint64_t seed = 11) {
    G().new_game(seed);
    G().monsters.clear();
}

static void t_inventory() {
    fresh();
    Inventory& inv = G().inventory;
    CHECK(inv.get_equipped("weapon") && inv.get_equipped("weapon")->item_id == "short_sword", "starter weapon");
    CHECK(inv.get_equipped("profession", "pickaxe") != nullptr, "starter pickaxe equipped");
    // a requirement-gated weapon cannot be equipped at level 1 with base dexterity
    const ItemDef* estoc = G().items.get("estoc");
    if (estoc) {
        inv.add_item(G().items.make_base("estoc"));
        int idx = -1;
        for (int i = 0; i < static_cast<int>(inv.active_bag().slots.size()); ++i)
            if (inv.get_slot(i) && inv.get_slot(i)->item_id == "estoc") idx = i;
        auto [ok, msg] = inv.equip_slot(idx);
        CHECK(!ok, "estoc should be gated (msg: %s)", msg.c_str());
    }
    // consumables heal
    G().hp = 5;
    inv.add_item(G().items.make_base(G().recipes().front().item_id));
    for (int i = 0; i < static_cast<int>(inv.active_bag().slots.size()); ++i)
        if (inv.get_slot(i) && lower(inv.get_slot(i)->category) == "consumable") {
            G().use_slot(i);
            break;
        }
    CHECK(G().hp > 5, "eating a dish heals (hp=%d)", G().hp);
}

static void t_melee_kill_rewards() {
    fresh();
    const MonsterDef* d = G().monster_db.get("skeleton");
    CHECK(d != nullptr, "skeleton def");
    if (!d) return;
    Explorer& p = G().player;
    Monster m = Monster::spawn(*d, G().spells, "test_skel", p.x, p.y, p.z + 1.4f, "passive", 180.f, 99);
    G().monsters.push_back(m);
    p.facing_deg = 0;
    G().hp = 9999;  // keep the player standing for the duration of the duel
    int xp0 = G().progression.xp, lvl0 = G().progression.level;
    for (int f = 0; f < 60 * 40 && G().total_defeated == 0; ++f) {
        InputFrame in;
        in.attack_held = true;
        if (!G().monsters.empty()) p.facing_deg = std::atan2(G().monsters[0].x - p.x, G().monsters[0].z - p.z) * kRad2Deg;
        G().update(1.f / 60.f, in);
        G().hp = std::max(G().hp, 500);
    }
    CHECK(G().total_defeated == 1, "skeleton defeated (hp left %d)", G().monsters.empty() ? -1 : G().monsters[0].hp);
    CHECK(G().progression.xp > xp0 || G().progression.level > lvl0, "XP awarded");
}

static void t_monster_engages_and_ko() {
    fresh();
    const MonsterDef* d = G().monster_db.get("wolf");
    if (!d) d = &G().monster_db.all().begin()->second;
    Explorer& p = G().player;
    for (int k = 0; k < 4; ++k)
        G().monsters.push_back(Monster::spawn(*d, G().spells, "wolf_" + std::to_string(k), p.x + 3.f + k, p.y, p.z + 3.f, "aggressive", 0, 5 + k));
    bool ko = false;
    for (int f = 0; f < 60 * 120 && !ko; ++f) {
        G().update(1.f / 60.f, InputFrame{});
        ko = G().ko;
    }
    CHECK(ko, "four aggressive %s eventually knock out an idle level-1 player", d->id.c_str());
    // respawn
    for (int f = 0; f < 60 * 4; ++f) {
        InputFrame in;
        in.respawn = true;
        G().update(1.f / 60.f, in);
    }
    CHECK(!G().ko && G().hp == G().max_hp(), "respawned at full HP");
}

static void t_spell_combat() {
    fresh();
    // equip a staff and blast a target with it
    std::string staff;
    for (const auto& id : G().items.all_ids()) {
        const ItemDef* d = G().items.get(id);
        if (d->weapon && d->weapon->is_staff && !d->weapon->spell_id.empty()) {
            const SpellDef* s = G().spells.get(d->weapon->spell_id);
            if (s && s->school == "projectile") {
                staff = id;
                break;
            }
        }
    }
    CHECK(!staff.empty(), "found a projectile staff");
    if (staff.empty()) return;
    // meet the staff's requirements the way a player would: levels + allocated Magic
    const Requirements& rq = G().items.get(staff)->base.req;
    G().progression.set_level(std::max(1, rq.level));
    G().progression.allocated["magic"] = std::max(0, rq.stat[2] - 10);
    G().progression.allocated["strength"] = std::max(0, rq.stat[0] - 10);
    G().progression.allocated["dexterity"] = std::max(0, rq.stat[1] - 10);
    G().recompute_stats();
    G().inventory.add_item(G().items.make_base(staff));
    for (int i = 0; i < static_cast<int>(G().inventory.active_bag().slots.size()); ++i)
        if (G().inventory.get_slot(i) && G().inventory.get_slot(i)->item_id == staff) G().use_slot(i);
    CHECK(G().weapon && G().weapon->is_staff, "staff equipped");
    const MonsterDef* d = G().monster_db.get("zombie");
    Explorer& p = G().player;
    G().monsters.push_back(Monster::spawn(*d, G().spells, "z", p.x, p.y, p.z + 6.f, "passive", 180, 2));
    p.facing_deg = 0;
    int hp0 = G().monsters[0].hp;
    bool fired = false;
    for (int f = 0; f < 240; ++f) {
        InputFrame in;
        in.attack = f % 60 == 0;
        G().update(1.f / 60.f, in);
        fired = fired || !G().projectiles.empty();
    }
    CHECK(fired, "staff launched a projectile");
    CHECK(G().monsters.empty() || G().monsters[0].hp < hp0, "projectile damaged the zombie");
}

static void t_tomb_flow() {
    fresh();
    G().enter_tomb("the_ossuary", 10, 10, 0, 1);
    CHECK(G().zone_kind() == ZoneKind::Tomb && G().tomb_room() == 0, "in tomb room 0");
    const TombRoom& r0 = G().tomb()->rooms[0];
    int target = -1;
    std::string dir;
    for (const auto& d : r0.doors)
        if (d.second >= 0) {
            target = d.second;
            dir = d.first;
        }
    bool hostile = false;
    for (const auto& m : G().monsters) hostile = hostile || (m.alive() && m.def->ai != AiKind::Critter && m.def->ai != AiKind::Static);
    if (target >= 0) {
        CHECK(G().tomb_door_blocked(dir) == (hostile || (r0.puzzle != "none" && r0.puzzle != "treasure_chest")), "door seal rule");
        for (auto& m : G().monsters) m.hp = 0;  // clear the room
        G().update(1.f / 60.f, InputFrame{});
        if (r0.puzzle != "none" && r0.puzzle != "treasure_chest") {
            G().player.x = 0;
            G().player.z = 0;
            InputFrame in;
            in.interact = true;
            G().update(1.f / 60.f, in);
        }
        CHECK(!G().tomb_door_blocked(dir), "door opens once the room is solved");
        G().enter_tomb_room(target, dir_opposite(dir));
        CHECK(G().tomb_room() == target, "moved to room %d", target);
        CHECK(!G().tomb_door_blocked(dir_opposite(dir)), "the way back (visited room) is never sealed");
    }
    G().enter_overworld(10, 10, 0);
    CHECK(G().zone_kind() == ZoneKind::Overworld && std::fabs(G().player.x - 10) < 1e-3, "back outside");
}

static void t_portals_and_shops() {
    fresh();
    int entered = 0;
    for (const auto& p : G().overworld.portals) {
        G().enter_overworld(p.x + 30.f, p.z + 30.f, 0);  // stand clear first
        G().update(1.f / 60.f, InputFrame{});
        G().player.x = p.x;
        G().player.z = p.z;
        for (int f = 0; f < 80; ++f) G().update(1.f / 60.f, InputFrame{});
        entered += G().zone_kind() != ZoneKind::Overworld;
    }
    CHECK(entered == static_cast<int>(G().overworld.portals.size()), "walked through %d/%zu portals", entered, G().overworld.portals.size());
    fresh();
    for (const char* shop : {"faire_weapons", "faire_armor", "faire_trinkets", "faire_apothecary", "faire_magic_weapons", "mercenaries"}) {
        auto st = G().shop_stock(shop);
        CHECK(!st.empty(), "%s has stock", shop);
    }
    G().copper = 10'000'000;
    auto st = G().shop_stock("faire_weapons");
    int before = G().inventory.active_bag().used_slots();
    CHECK(G().buy("faire_weapons", 0), "buy");
    CHECK(G().inventory.active_bag().used_slots() == before + 1, "bought item in pack");
    long long c0 = G().copper;
    int last = -1;
    for (int i = 0; i < static_cast<int>(G().inventory.active_bag().slots.size()); ++i)
        if (G().inventory.get_slot(i) && !G().inventory.get_slot(i)->equipped) last = i;
    CHECK(last >= 0 && G().sell(last) && G().copper > c0, "sell back");
    CHECK(G().hire_mercenary("merc_barbarian") && G().ally_count() == 1, "hire a mercenary");
}

static void t_professions() {
    fresh();
    // gather the nearest herb node
    auto& h = G().herbs.front();
    G().player.x = h.x + 0.5f;
    G().player.z = h.z;
    InputFrame in;
    in.interact = true;
    G().update(1.f / 60.f, in);
    for (int f = 0; f < 120; ++f) G().update(1.f / 60.f, InputFrame{});
    CHECK(G().professions["herbalism"].xp > 0 || G().professions["herbalism"].level > 1, "herbalism XP from gathering");
    CHECK(h.depleted, "node depleted after gathering");
    CHECK(ProfessionProgress{"x"}.next_level_xp() == 90, "profession L1 xp");
}

static void t_save_roundtrip() {
    fresh(21);
    G().copper = 123456;
    G().progression.add_xp(2000);
    G().professions["fishing"].add_xp(500);
    G().inventory.add_item(G().items.make_base("pickaxe"));
    Json j = G().to_json();
    std::string text = j.dump();
    Game& g = G();
    int lvl = g.progression.level, used = g.inventory.active_bag().used_slots(), fl = g.professions["fishing"].level;
    fresh(99);
    std::string err;
    CHECK(g.from_json(Json::parse(text, &err)), "from_json");
    CHECK(g.copper == 123456, "copper %lld", g.copper);
    CHECK(g.progression.level == lvl, "level %d vs %d", g.progression.level, lvl);
    CHECK(g.inventory.active_bag().used_slots() == used, "items %d vs %d", g.inventory.active_bag().used_slots(), used);
    CHECK(g.professions["fishing"].level == fl, "fishing level");
    CHECK(g.inventory.get_equipped("weapon") != nullptr, "weapon still equipped after load");
}

int main() {
    std::string err;
    golden = Json::load_file("data/golden/golden.json", &err);
    if (!golden.is_object()) {
        std::printf("golden.json missing (%s) - run tools/golden.py\n", err.c_str());
        return 2;
    }
    static Game game;
    game_ptr = &game;
    if (!game.load("data/game", "data/art/art_meta.json", &err)) {
        std::printf("data load failed: %s\n", err.c_str());
        return 2;
    }
    game.new_game(1);
    run("golden: XP table + monster XP scaling", t_xp);
    run("golden: economy, vendor prices, currency formatting", t_economy);
    run("golden: elemental affinities + block chance", t_elements_blocking);
    run("golden: CPython MT19937 random streams", t_pyrandom);
    run("golden: terrain height / water / biome", t_terrain);
    run("data: catalogs, spawns, recipes, spell casts", t_catalogs);
    run("data: tomb door graphs (32 layouts)", t_tomb_graphs);
    run("data: interiors load with floors + camera bounds", t_interiors);
    run("game: inventory equip rules + consumables", t_inventory);
    run("game: melee duel, kill rewards", t_melee_kill_rewards);
    run("game: monster pack aggro, KO and respawn", t_monster_engages_and_ko);
    run("game: staff projectile combat", t_spell_combat);
    run("game: tomb doors, sealing and exit", t_tomb_flow);
    run("game: overworld portals, shops, mercenaries", t_portals_and_shops);
    run("game: herbalism gathering", t_professions);
    run("game: save / load round trip", t_save_roundtrip);
    std::printf("\n%d checks passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
