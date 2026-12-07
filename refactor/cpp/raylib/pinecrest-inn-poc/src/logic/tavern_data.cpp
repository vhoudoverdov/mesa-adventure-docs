#include "tavern_data.hpp"

#include <algorithm>
#include <cmath>

namespace mesa::logic {

namespace {

Vec2f resolve_circle_box(float x, float z, float radius, const BoxCollider& box) {
    const float cx = std::clamp(x, box.min_x, box.max_x);
    const float cz = std::clamp(z, box.min_z, box.max_z);
    const float dx = x - cx;
    const float dz = z - cz;
    const float d2 = dx * dx + dz * dz;
    if (d2 >= radius * radius) {
        return {x, z};
    }
    if (d2 > 1e-8f) {
        const float d = std::sqrt(d2);
        const float push = radius - d;
        return {x + (dx / d) * push, z + (dz / d) * push};
    }
    const float left_pen = (x - box.min_x) + radius;
    const float right_pen = (box.max_x - x) + radius;
    const float bot_pen = (z - box.min_z) + radius;
    const float top_pen = (box.max_z - z) + radius;
    const float m = std::min({left_pen, right_pen, bot_pen, top_pen});
    if (m == left_pen)  return {box.min_x - radius, z};
    if (m == right_pen) return {box.max_x + radius, z};
    if (m == bot_pen)   return {x, box.min_z - radius};
    return {x, box.max_z + radius};
}

} // namespace

TavernWorldData::TavernWorldData()
    : tables_{{
          {-5.2f, -4.6f, 1.35f, 0.85f},
          {-3.6f,  1.8f, 1.35f, 0.85f},
          { 2.2f, -3.8f, 1.35f, 0.85f},
          { 2.4f,  3.4f, 1.35f, 0.85f},
      }} {
    build_rooms_and_doors();
    build_colliders();
    spawn_static_occupants();
}

void TavernWorldData::build_rooms_and_doors() {
    // Deterministic 3-occupied / 3-vacant split across Rooms 101-106
    constexpr bool occupied_flags[6] = {true, false, true, false, true, false};
    constexpr ColorRGB quilt_colors[6] = {
        {178,  56,  54}, // 101: crimson wool
        { 62, 118, 158}, // 102: alpine blue
        { 84, 138,  76}, // 103: pine green
        {188, 134,  58}, // 104: golden ochre
        {132,  74, 144}, // 105: plum quilt
        {168,  92,  62}, // 106: russet plaid
    };
    constexpr float col_ranges[3][2] = {
        {-6.6f, -0.6f},
        {-0.4f,  5.6f},
        { 5.8f, 11.8f},
    };

    rooms_.reserve(6);
    doors_.reserve(6);
    windows_.reserve(6);

    int idx = 0;
    // North row: Rooms 101, 102, 103 (z in [2.0, 9.3], doors at z = 2.0 facing South)
    for (int ci = 0; ci < 3; ++ci) {
        const float x0 = col_ranges[ci][0];
        const float x1 = col_ranges[ci][1];
        const int room_num = 101 + ci;
        const float cx = (x0 + x1) * 0.5f;

        rooms_.push_back(GuestRoomSpec{
            room_num,
            x0, x1, 2.0f, 9.3f,
            cx, 2.0f, 'S',
            occupied_flags[idx],
            quilt_colors[idx],
            {x1 - 1.35f, 7.45f},
            {x0 + 1.15f, 8.15f},
            {x1 - 2.65f, 8.45f},
        });
        doors_.push_back(TavernDoor{
            room_num, cx, 2.0f, 1.8f, 'S', true, 1.0f,
        });
        windows_.push_back(TavernWindow{
            room_num, cx, TAVERN_HALF_Z - 0.06f, 'S', quilt_colors[idx], 1.0f,
        });
        ++idx;
    }

    // South row: Rooms 104, 105, 106 (z in [-9.3, -2.0], doors at z = -2.0 facing North)
    for (int ci = 0; ci < 3; ++ci) {
        const float x0 = col_ranges[ci][0];
        const float x1 = col_ranges[ci][1];
        const int room_num = 104 + ci;
        const float cx = (x0 + x1) * 0.5f;

        rooms_.push_back(GuestRoomSpec{
            room_num,
            x0, x1, -9.3f, -2.0f,
            cx, -2.0f, 'N',
            occupied_flags[idx],
            quilt_colors[idx],
            {x1 - 1.35f, -7.45f},
            {x0 + 1.15f, -8.15f},
            {x1 - 2.65f, -8.45f},
        });
        doors_.push_back(TavernDoor{
            room_num, cx, -2.0f, 1.8f, 'N', true, 1.0f,
        });
        windows_.push_back(TavernWindow{
            room_num, cx, -TAVERN_HALF_Z + 0.06f, 'N', quilt_colors[idx], 1.0f,
        });
        ++idx;
    }
}

void TavernWorldData::build_colliders() {
    // --- Floor 1 Colliders ---
    // East Tavern Bar Counter + top/bottom returns + back-bar shelves
    floor1_boxes_.push_back({6.75f,  7.85f, -5.0f,  5.0f});
    floor1_boxes_.push_back({7.85f, 12.00f, -5.0f, -4.1f});
    floor1_boxes_.push_back({7.85f, 12.00f,  4.1f,  5.0f});
    floor1_boxes_.push_back({10.8f, 12.00f, -4.2f,  4.2f});
    // Roaring Stone Hearth on North wall
    floor1_boxes_.push_back({-2.6f,  2.6f,  7.95f,  9.5f});
    // Dining tables (including benches footprint)
    for (const auto& t : tables_) {
        floor1_boxes_.push_back({t.cx - t.half_w, t.cx + t.half_w, t.cz - t.half_d - 0.35f, t.cz + t.half_d + 0.35f});
    }
    // Staircase east side wall on Floor 1 (leaves z > 6.2 open for under-stairs Darts Alcove)
    floor1_boxes_.push_back({STAIR_X_MAX - 0.10f, STAIR_X_MAX + 0.25f, STAIR_Z_BOTTOM + 0.4f, STAIR_Z_TOP});

    // --- Floor 2 Colliders ---
    // Stairwell east guardrail + south overlook guardrail
    floor2_boxes_.push_back({STAIR_X_MAX - 0.08f, STAIR_X_MAX + 0.20f, STAIR_Z_BOTTOM, STAIR_Z_TOP});
    floor2_boxes_.push_back({-12.0f, -6.6f, -2.25f, -1.85f});
    // Partition walls between guest rooms (x = -6.6, -0.5, +5.7)
    for (float wx : {-6.6f, -0.5f, 5.7f}) {
        floor2_boxes_.push_back({wx - 0.14f, wx + 0.14f,  2.0f,  9.5f});
        floor2_boxes_.push_back({wx - 0.14f, wx + 0.14f, -9.5f, -2.0f});
    }
    // Corridor walls along z = +/-2.0 with 1.8u doorway openings + room furniture
    for (const auto& rm : rooms_) {
        const float wall_z = rm.door_z;
        const float door_l = rm.door_x - 0.90f;
        const float door_r = rm.door_x + 0.90f;
        if (door_l > rm.min_x + 0.05f) {
            floor2_boxes_.push_back({rm.min_x, door_l, wall_z - 0.14f, wall_z + 0.14f});
        }
        if (rm.max_x > door_r + 0.05f) {
            floor2_boxes_.push_back({door_r, rm.max_x, wall_z - 0.14f, wall_z + 0.14f});
        }
        floor2_boxes_.push_back({rm.bed_pos.x - 0.85f, rm.bed_pos.x + 0.85f, rm.bed_pos.z - 1.25f, rm.bed_pos.z + 1.25f});
        floor2_boxes_.push_back({rm.chest_pos.x - 0.58f, rm.chest_pos.x + 0.58f, rm.chest_pos.z - 0.42f, rm.chest_pos.z + 0.42f});
        floor2_boxes_.push_back({rm.nightstand_pos.x - 0.38f, rm.nightstand_pos.x + 0.38f, rm.nightstand_pos.z - 0.38f, rm.nightstand_pos.z + 0.38f});
    }
}

void TavernWorldData::spawn_static_occupants() {
    // 1. Innkeeper Bramwell behind the East bar counter
    npcs_.push_back(TavernNPC{
        "Bramwell", "Innkeeper", "innkeeper", false, 1, 0,
        9.1f, FLOOR1_Y, 0.0f, -90.0f,
        {156, 76, 52}, {242, 224, 184}, {98, 62, 38}, {242, 206, 174}, {78, 54, 38},
    });

    // 2. Five common-hall patrons at their signature spots (`_PATRON_SPOTS` + `PATRON_ARCHETYPES`)
    npcs_.push_back(TavernNPC{
        "Maren", "Trail Scout", "patron", true, 1, 0,
        -5.4f, FLOOR1_Y, -2.5f, 165.0f,
        {74, 134, 96}, {232, 186, 82}, {96, 68, 44}, {240, 202, 168}, {136, 76, 46},
    });
    npcs_.push_back(TavernNPC{
        "Doran", "Dwarven Tinker", "patron", false, 1, 0,
        5.5f, FLOOR1_Y, -1.2f, 90.0f,
        {132, 92, 66}, {214, 96, 62}, {82, 88, 102}, {236, 194, 160}, {78, 54, 38},
    });
    npcs_.push_back(TavernNPC{
        "Lyra", "Wandering Bard", "patron", true, 1, 0,
        -0.8f, FLOOR1_Y, 6.2f, 15.0f,
        {148, 76, 168}, {246, 214, 118}, {118, 56, 136}, {244, 210, 178}, {176, 86, 52},
    });
    npcs_.push_back(TavernNPC{
        "Tomas", "River Angler", "patron", false, 1, 0,
        2.4f, FLOOR1_Y, -1.5f, -155.0f,
        {64, 128, 168}, {238, 134, 72}, {146, 106, 64}, {232, 190, 154}, {78, 54, 38},
    });
    npcs_.push_back(TavernNPC{
        "Sable", "Herb Forager", "patron", true, 1, 0,
        -3.2f, FLOOR1_Y, 4.0f, -45.0f,
        {96, 148, 78}, {218, 124, 148}, {88, 62, 42}, {214, 168, 132}, {48, 42, 54},
    });

    // 3. Upstairs guests inside the 3 occupied rooms (Rooms 101, 103, 105)
    struct GuestPreset {
        const char* name;
        const char* title;
        bool is_female;
        ColorRGB cloak, scarf, hat, skin, hair;
    };
    constexpr GuestPreset guest_presets[3] = {
        {"Orrin",  "Caravan Merchant (Rm 101)", false, {176, 118, 58}, { 78, 152, 168}, {108, 74, 46}, {238, 198, 166}, {78, 54, 38}},
        {"Nadia",  "Alchemist (Rm 103)",        true,  {118,  72, 146}, {124, 218, 186}, { 72, 48, 96}, {218, 172, 138}, {64, 44, 78}},
        {"Vesper", "Scholar (Rm 105)",          false, { 76,  92, 156}, {228, 196,  98}, { 58, 68, 118}, {244, 212, 182}, {78, 54, 38}},
    };

    int g_idx = 0;
    for (const auto& rm : rooms_) {
        if (!rm.occupied) continue;
        const auto& gp = guest_presets[g_idx % 3];
        ++g_idx;
        const float gx = (rm.min_x + rm.max_x) * 0.5f - 0.35f;
        const float gz = (rm.min_z + rm.max_z) * 0.5f - ((rm.door_facing == 'S') ? 0.3f : -0.3f);
        const float g_face = (rm.door_facing == 'S') ? 180.0f : 0.0f;
        npcs_.push_back(TavernNPC{
            gp.name, gp.title, "guest", gp.is_female, 2, rm.room_number,
            gx, FLOOR2_Y, gz, g_face,
            gp.cloak, gp.scarf, gp.hat, gp.skin, gp.hair,
        });
    }

    // 4. Sara the tortoiseshell inn cat perched on the guarded 2nd-floor stair overlook
    cat_ = TavernCat{"Sara", "Inn Cat", 2, -8.05f, FLOOR2_Y, 1.8f, -90.0f};
}

bool TavernWorldData::on_stairs_footprint(float x, float z) const {
    return (x >= STAIR_X_MIN - 0.25f) && (x <= STAIR_X_MAX + 0.05f) &&
           (z >= STAIR_Z_BOTTOM) && (z <= STAIR_Z_TOP);
}

float TavernWorldData::stair_height(float z) const {
    float t = (z - STAIR_Z_BOTTOM) / std::max(1e-4f, STAIR_Z_TOP - STAIR_Z_BOTTOM);
    t = std::clamp(t, 0.0f, 1.0f);
    return FLOOR1_Y + t * (FLOOR2_Y - FLOOR1_Y);
}

GroundSample TavernWorldData::sample_ground(float x, float z, float current_y) const {
    if (on_stairs_footprint(x, z)) {
        return {stair_height(z), false};
    }
    if (current_y >= 2.4f) {
        return {FLOOR2_Y, false};
    }
    return {FLOOR1_Y, false};
}

Vec2f TavernWorldData::resolve_collisions(float x, float z, float player_radius, float current_y) const {
    x = std::clamp(x, -TAVERN_HALF_X + player_radius + 0.15f, TAVERN_HALF_X - player_radius - 0.15f);
    z = std::clamp(z, -TAVERN_HALF_Z + player_radius + 0.15f, TAVERN_HALF_Z - player_radius - 0.15f);

    if (current_y < 2.4f) {
        for (const auto& box : floor1_boxes_) {
            // Only clamp inside the stair chute itself (z <= STAIR_Z_TOP), leaving z > 6.2 open for Darts Alcove
            if (x <= STAIR_X_MAX && z >= STAIR_Z_BOTTOM && z <= STAIR_Z_TOP && box.min_x >= STAIR_X_MAX - 0.15f) {
                x = std::min(x, STAIR_X_MAX - player_radius);
                continue;
            }
            const Vec2f p = resolve_circle_box(x, z, player_radius, box);
            x = p.x;
            z = p.z;
        }
    } else {
        for (const auto& box : floor2_boxes_) {
            const Vec2f p = resolve_circle_box(x, z, player_radius, box);
            x = p.x;
            z = p.z;
        }
        for (const auto& door : doors_) {
            if (!door.is_open) {
                const Vec2f p = resolve_circle_box(x, z, player_radius, door.closed_collider());
                x = p.x;
                z = p.z;
            }
        }
    }

    // Gentle static occupant body push-out on the active floor
    const int active_floor = (current_y >= 2.2f) ? 2 : 1;
    for (const auto& npc : npcs_) {
        if (npc.floor != active_floor) continue;
        const float dx = x - npc.x;
        const float dz = z - npc.z;
        const float min_d = player_radius + 0.34f;
        const float d2 = dx * dx + dz * dz;
        if (d2 < min_d * min_d && d2 > 1e-8f) {
            const float d = std::sqrt(d2);
            const float push = min_d - d;
            x += (dx / d) * push;
            z += (dz / d) * push;
        }
    }

    x = std::clamp(x, -TAVERN_HALF_X + player_radius + 0.15f, TAVERN_HALF_X - player_radius - 0.15f);
    z = std::clamp(z, -TAVERN_HALF_Z + player_radius + 0.15f, TAVERN_HALF_Z - player_radius - 0.15f);
    return {x, z};
}

CameraBounds TavernWorldData::camera_bounds_for_y(float y) const {
    const float max_y = (y >= 2.2f) ? (CEIL_Y - 0.45f) : (FLOOR2_Y - 0.35f);
    return {
        -TAVERN_HALF_X + 0.65f,
         TAVERN_HALF_X - 0.65f,
        -TAVERN_HALF_Z + 0.65f,
         TAVERN_HALF_Z - 0.65f,
         max_y,
    };
}

std::optional<CameraBounds> TavernWorldData::camera_bounds_for_pos(float x, float y, float z) const {
    if (y < 2.2f) {
        return camera_bounds_for_y(y);
    }
    const float max_y = CEIL_Y - 0.45f;
    for (const auto& rm : rooms_) {
        if (x >= rm.min_x && x <= rm.max_x && z >= rm.min_z && z <= rm.max_z) {
            if (rm.door_facing == 'S') {
                return CameraBounds{rm.min_x + 0.35f, rm.max_x - 0.35f, -1.65f, rm.max_z - 0.35f, max_y};
            }
            return CameraBounds{rm.min_x + 0.35f, rm.max_x - 0.35f, rm.min_z + 0.35f, 1.65f, max_y};
        }
    }
    if (x >= -6.8f && z >= -1.95f && z <= 1.95f) {
        return CameraBounds{-TAVERN_HALF_X + 0.65f, TAVERN_HALF_X - 0.65f, -1.65f, 1.65f, max_y};
    }
    return CameraBounds{-TAVERN_HALF_X + 0.55f, -6.95f, -1.75f, TAVERN_HALF_Z - 0.55f, max_y};
}

std::string TavernWorldData::describe_zone_at(float x, float y, float z) const {
    if (on_stairs_footprint(x, z) && y > 0.2f && y < FLOOR2_Y - 0.2f) {
        return "West Timber Staircase";
    }
    if (y < 2.2f) {
        if (x <= -3.0f && z >= 6.1f) return "1F Under-Stairs Darts Alcove";
        if (x >= 5.2f && std::abs(z) <= 5.0f) return "1F Tavern Bar Counter";
        if (std::abs(x) <= 3.2f && z >= 5.5f) return "1F Stone Hearth";
        return "1F Common Dining Hall";
    }
    for (const auto& rm : rooms_) {
        if (x >= rm.min_x && x <= rm.max_x && z >= rm.min_z && z <= rm.max_z) {
            return "2F Guest Room " + std::to_string(rm.room_number) + (rm.occupied ? " (Occupied)" : " (Vacant)");
        }
    }
    if (x < -6.8f) {
        return "2F Stair Overlook Gallery";
    }
    return "2F Upper Guest Hallway";
}

} // namespace mesa::logic
