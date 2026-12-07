#pragma once

#include "world_interface.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mesa::logic {

inline constexpr float TAVERN_HALF_X = 12.0f;
inline constexpr float TAVERN_HALF_Z = 9.5f;
inline constexpr float FLOOR1_Y = 0.0f;
inline constexpr float FLOOR2_Y = 4.2f;
inline constexpr float CEIL_Y = 8.4f;

inline constexpr float STAIR_X_MIN = -11.75f;
inline constexpr float STAIR_X_MAX = -9.15f;
inline constexpr float STAIR_Z_BOTTOM = -2.2f;
inline constexpr float STAIR_Z_TOP = 6.2f;

struct ColorRGB {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
};

struct TavernSpawnPose {
    float x;
    float y;
    float z;
    float facing_deg;
};

inline constexpr TavernSpawnPose TAVERN_ENTRY_SPAWN{0.0f, FLOOR1_Y, -7.4f, 0.0f};
inline constexpr TavernSpawnPose TAVERN_UPSTAIRS_SPAWN{-7.6f, FLOOR2_Y, 0.0f, 90.0f};
inline constexpr Vec2f TAVERN_EXIT_POS{0.0f, -9.0f};

struct BoxCollider {
    float min_x;
    float max_x;
    float min_z;
    float max_z;
};

struct TableSpec {
    float cx;
    float cz;
    float half_w;
    float half_d;
};

struct TavernDoor {
    int room_number = 101;
    float x = 0.0f;
    float z = 0.0f;
    float width = 1.8f;
    char facing = 'S';       // 'S' (North row, swings into +Z) | 'N' (South row, swings into -Z)
    bool is_open = true;     // Propped open so all 6 rooms are freely walkable without interaction
    float open_progress = 1.0f;

    BoxCollider closed_collider() const {
        const float hw = width * 0.5f + 0.05f;
        return {x - hw, x + hw, z - 0.22f, z + 0.22f};
    }
};

struct TavernWindow {
    int room_number = 101;
    float x = 0.0f;
    float z = 0.0f;
    char facing = 'S';       // 'S' (North outer wall) | 'N' (South outer wall)
    ColorRGB curtain_rgb{};
    float curtain_progress = 1.0f; // 1.0 = parted open
};

struct GuestRoomSpec {
    int room_number = 101;
    float min_x = 0.0f;
    float max_x = 0.0f;
    float min_z = 0.0f;
    float max_z = 0.0f;
    float door_x = 0.0f;
    float door_z = 0.0f;
    char door_facing = 'S';
    bool occupied = false;
    ColorRGB quilt_rgb{};
    Vec2f bed_pos{};
    Vec2f chest_pos{};
    Vec2f nightstand_pos{};
};

struct TavernNPC {
    std::string name;
    std::string title;
    std::string role; // "innkeeper" | "patron" | "guest"
    bool is_female = false;
    int floor = 1;
    int room_number = 0; // 0 if ground floor
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float facing_deg = 0.0f;
    ColorRGB cloak_rgb{};
    ColorRGB scarf_rgb{};
    ColorRGB hat_rgb{};
    ColorRGB skin_rgb{};
    ColorRGB hair_rgb{78, 54, 38};
};

struct TavernCat {
    std::string name = "Sara";
    std::string title = "Inn Cat";
    int floor = 2;
    float x = -8.05f;
    float y = FLOOR2_Y;
    float z = 1.8f;
    float facing_deg = -90.0f;
};

/**
 * Engine-agnostic two-story Alpine Tavern ("The Pinecrest Inn") spatial model,
 * ported from `world/tavern_data.py::TavernWorldData` with static placeholder occupants.
 * Zero rendering or windowing dependencies.
 */
class TavernWorldData final : public IWorldData {
public:
    TavernWorldData();

    GroundSample sample_ground(float x, float z, float current_y = 0.0f) const override;
    Vec2f resolve_collisions(float x, float z, float player_radius = 0.35f, float current_y = 0.0f) const override;
    std::optional<CameraBounds> camera_bounds_for_pos(float x, float y, float z) const override;

    CameraBounds camera_bounds_for_y(float y) const;
    bool on_stairs_footprint(float x, float z) const;
    float stair_height(float z) const;

    // Pure spatial location label for HUD feedback (e.g. "Ground Floor Common Hall", "Room 101")
    std::string describe_zone_at(float x, float y, float z) const;

    const std::string& name() const { return name_; }
    const std::array<TableSpec, 4>& tables() const { return tables_; }
    const std::vector<GuestRoomSpec>& rooms() const { return rooms_; }
    const std::vector<TavernDoor>& doors() const { return doors_; }
    const std::vector<TavernWindow>& windows() const { return windows_; }
    const std::vector<TavernNPC>& npcs() const { return npcs_; }
    const TavernCat& cat() const { return cat_; }

private:
    void build_rooms_and_doors();
    void build_colliders();
    void spawn_static_occupants();

    std::string name_ = "The Pinecrest Inn";
    std::array<TableSpec, 4> tables_;
    std::vector<GuestRoomSpec> rooms_;
    std::vector<TavernDoor> doors_;
    std::vector<TavernWindow> windows_;
    std::vector<TavernNPC> npcs_;
    TavernCat cat_;
    std::vector<BoxCollider> floor1_boxes_;
    std::vector<BoxCollider> floor2_boxes_;
};

} // namespace mesa::logic
