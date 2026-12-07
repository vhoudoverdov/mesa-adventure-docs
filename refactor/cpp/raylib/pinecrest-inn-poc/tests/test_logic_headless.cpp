#include "../src/logic/player_physics.hpp"
#include "../src/logic/tavern_data.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    using namespace mesa::logic;

    TavernWorldData inn;
    assert(inn.rooms().size() == 6);
    assert(inn.doors().size() == 6);
    assert(inn.windows().size() == 6);
    assert(inn.npcs().size() == 9); // Bramwell + 5 patrons + 3 upstairs guests
    assert(inn.cat().name == "Sara");
    assert(inn.cat().floor == 2);

    // 1. Ground-floor ceiling camera clamp keeps camera strictly below 2nd-floor deck
    const auto b1 = inn.camera_bounds_for_pos(0.0f, 0.0f, 0.0f).value();
    assert(b1.max_y < FLOOR2_Y);

    // 2. Walk explorer physically up the 14-step West staircase from Floor 1 (y=0) to Floor 2 (y=4.2)
    ExplorerPhysics player(inn);
    player.teleport(-10.4f, STAIR_Z_BOTTOM - 0.6f, 0.0f, FLOOR1_Y);
    assert(std::abs(player.y - FLOOR1_Y) < 1e-4f);

    PlayerInput walk_north{1.0f, 0.0f, false, false};
    for (int i = 0; i < 180; ++i) {
        player.update_physics(1.0f / 60.0f, walk_north, 0.0f);
    }
    assert(player.z > STAIR_Z_TOP);
    assert(std::abs(player.y - FLOOR2_Y) < 1e-3f);
    assert(player.grounded);

    // 3. Upstairs guest room camera bounds tighten inside Room 101 walls & below roof CEIL_Y
    const auto& r101 = inn.rooms()[0];
    const float rcx = (r101.min_x + r101.max_x) * 0.5f;
    const float rcz = (r101.min_z + r101.max_z) * 0.5f;
    const auto b_room = inn.camera_bounds_for_pos(rcx, FLOOR2_Y, rcz).value();
    assert(b_room.min_x > r101.min_x && b_room.max_x < r101.max_x);
    assert(std::abs(b_room.max_y - (CEIL_Y - 0.45f)) < 1e-4f);

    // 4. Verify CameraRigLogic stays clamped across all 3 camera modes upstairs
    CameraRigLogic cam(0.0f);
    cam.snap_to(player, 0.0f);
    for (int m = 0; m < 3; ++m) {
        const CameraPose pose = cam.update(1.0f / 60.0f, player, inn);
        if (cam.mode() != CameraMode::FirstPerson) {
            assert(pose.position.y <= CEIL_Y);
        }
        cam.cycle_mode();
    }

    std::printf("PASS: Headless C++17 2-Story Pinecrest Inn logic suite passed with zero raylib dependencies.\n");
    return 0;
}
