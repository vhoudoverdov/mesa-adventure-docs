// Engine-free world adapters (port of world/overworld_data.py, world/tomb_dungeon.py room data and the
// interior *WorldData classes). Every zone implements IWorld: ground sampling, collision push-out and
// optional indoor camera bounds, exactly the duck-typed interface the Python ExplorerController uses.
#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"
#include "mathx.hpp"
#include "pyrandom.hpp"

namespace mesa {

struct GroundSample {
    float y = 0.f;
    bool water = false;
};
struct CamBounds {
    float min_x, max_x, min_z, max_z, max_y;
};

class IWorld {
public:
    virtual ~IWorld() = default;
    virtual GroundSample sample_ground(float x, float z, float cur_y) const = 0;
    virtual void resolve(float& x, float& z, float radius, float cur_y) const = 0;
    virtual std::optional<CamBounds> camera_bounds(float x, float y, float z) const = 0;
    virtual bool indoor() const { return camera_bounds(0, 0, 0).has_value(); }
    virtual bool high_tide() const { return false; }
};

// ------------------------------------------------------------------ overworld
struct CircleCollider {
    float x, z, r;
};
struct BoxCollider {
    float x, z, hx, hz, rot;
    void push_out(float& px, float& pz, float radius) const;
};
struct BridgeDeck {
    float cx, cz, hx, hz, base_y, amp;
    bool axis_x;
    bool height_at(float x, float z, float& out) const;
};
struct Landmark {
    std::string id, name, biome, kind;
    float x, z, radius;
};
struct Portal {  // an overworld entrance trigger: zone id + trigger circle + return spawn
    std::string zone;     // "tomb:sun_tomb", "tavern", "library", ...
    std::string label;
    float x, z, r;
    float ret_x, ret_z, ret_facing;
};
struct FastTravelSpot {
    std::string key, biome, label;
    float x, z, facing, cam_yaw;
};

class TerrainGrid {
public:
    bool load(const std::string& path);
    float height(float x, float z) const;
    float water(float x, float z) const;
    int biome(float x, float z) const;  // index into BIOME_IDS
    bool loaded() const { return n_ > 0; }

private:
    float bilinear(const std::vector<float>& g, float x, float z) const;
    int n_ = 0, nb_ = 0;
    float lo_ = -234.f, hi_ = 234.f;
    std::vector<float> h_, w_;
    std::vector<uint8_t> b_;
};

class OverworldWorld : public IWorld {
public:
    bool load(const std::string& data_dir, std::string* err);
    GroundSample sample_ground(float x, float z, float cur_y) const override;
    void resolve(float& x, float& z, float radius, float cur_y) const override;
    std::optional<CamBounds> camera_bounds(float, float, float) const override { return std::nullopt; }
    bool indoor() const override { return false; }

    void add_collider(float x, float z, float r);
    void remove_collider(float x, float z);
    const Portal* portal_at(float x, float z) const;
    std::string biome_at(float x, float z) const;
    std::string biome_display(const std::string& id) const;

    TerrainGrid terrain;
    std::vector<BridgeDeck> bridges;
    std::vector<CircleCollider> circles;
    std::vector<BoxCollider> boxes;
    std::vector<Landmark> landmarks;
    std::vector<V3> campfires;
    std::vector<Portal> portals;
    std::vector<FastTravelSpot> fast_travel;
    std::vector<std::string> biome_ids;
    std::map<std::string, std::string> biome_names;
    float world_bound = 230.f;
    Json raw;  // world.json (spawns, npcs, nodes) for the game layer

private:
    void rebuild_grid();
    std::map<std::pair<int, int>, std::vector<int>> circle_grid_, box_grid_;
};

// ------------------------------------------------------------------ interiors (sampled fields)
class InteriorWorld : public IWorld {
public:
    bool load(const std::string& data_dir, const std::string& name, std::string* err);
    GroundSample sample_ground(float x, float z, float cur_y) const override;
    void resolve(float& x, float& z, float radius, float cur_y) const override;
    std::optional<CamBounds> camera_bounds(float x, float y, float z) const override;
    bool near_exit(float x, float z) const;

    std::string name;
    V3 entry_spawn;  // x, z, facing (y unused)
    float exit_x = 0, exit_z = 0, exit_r = 2.2f;
    float half_x = 10, half_z = 10;

private:
    int layer_for(float y) const;
    float sample(const std::vector<float>& f, int layer, float x, float z) const;
    int nx_ = 0, nz_ = 0, nl_ = 0;
    float x0_ = 0, z0_ = 0, step_ = 0.125f;
    std::vector<float> levels_, h_, dx_, dz_;
    std::vector<std::optional<CamBounds>> cams_;
};

// ------------------------------------------------------------------ tomb dungeon
constexpr int OVERWORLD_EXIT_ID = -1;
struct TombMonsterSpawn {
    std::string species, id, temperament;
    float x, y, z, facing;
    bool locked;
};
struct TombOre {
    std::string type;
    float x, y, z, scale, rot;
};
struct TombRoom {
    int id = 0, gx = 0, gz = 0, depth = 0;
    std::string name, archetype, center, puzzle;
    float hx = 10, hz = 10, ceil = 7;
    std::vector<std::pair<std::string, int>> doors;  // insertion-ordered like the Python dict
    std::vector<V2> pillars, braziers;
    std::optional<V2> portal;
    std::vector<TombOre> ores;
    std::vector<TombMonsterSpawn> monsters;
    bool visited = false;
    int door_target(const std::string& dir) const;
    V2 door_world_pos(const std::string& dir) const;
    V3 spawn_for_entry(const std::string& entry_dir) const;  // x, z, facing
};
struct TombDungeonLayout {
    std::string theme, display_name, art_file;
    int seed = 0;
    std::vector<TombRoom> rooms;
};

// Bit-exact port of TombDungeon.generate() steps 1-4 (grid embedding, door graph, loops, BFS depth).
struct TombGraph {
    std::vector<std::pair<int, int>> coords;
    std::vector<std::vector<std::pair<std::string, int>>> doors;
    std::vector<int> depths;
    int deepest = 0;
};
TombGraph generate_tomb_graph(int num_rooms, uint64_t seed);
std::string tomb_display_name(const std::string& theme);
float dir_facing_inward(const std::string& dir);
std::string dir_opposite(const std::string& dir);

class TombRoomWorld : public IWorld {
public:
    explicit TombRoomWorld(const TombRoom& r, const std::string& theme);
    GroundSample sample_ground(float x, float z, float cur_y) const override;
    void resolve(float& x, float& z, float radius, float cur_y) const override;
    std::optional<CamBounds> camera_bounds(float, float, float) const override;
    const std::pair<std::string, int>* find_nearby_door(float px, float pz, float trigger = 2.45f) const;
    bool near_return_portal(float px, float pz, float trigger = 2.4f) const;
    void update_tide(float time_s);
    bool high_tide() const override { return tide_level > 0.06f; }
    float tide_level = -0.32f;

    const TombRoom& room;
    std::string theme;
    std::vector<CircleCollider> colliders;
};

}  // namespace mesa
