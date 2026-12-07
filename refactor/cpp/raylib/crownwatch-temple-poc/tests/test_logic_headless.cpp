#include "../src/logic/player_physics.hpp"
#include "../src/logic/temple_data.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    using namespace mesa::logic;

    // 1. Verify TempleWorldData collision & bounds with zero graphics headers linked
    TempleWorldData temple;
    assert(temple.pews().size() == 6);

    // Clamping outside walls
    const Vec2f clamped = temple.resolve_collisions(20.0f, -30.0f);
    assert(std::abs(clamped.x - (TEMPLE_HALF_X - 0.36f)) < 1e-4f);
    assert(std::abs(clamped.z - (-TEMPLE_HALF_Z + 0.36f)) < 1e-4f);

    // Altar AABB push-out
    const Vec2f altar_push = temple.resolve_collisions(0.0f, TEMPLE_ALTAR_POS.z - 0.70f);
    assert(altar_push.z <= TEMPLE_ALTAR_POS.z - 0.65f - 0.36f + 1e-4f);

    // 2. Verify ExplorerPhysics stride & jump integration
    ExplorerPhysics player(temple);
    player.teleport(TEMPLE_ENTRY_SPAWN.x, TEMPLE_ENTRY_SPAWN.z, TEMPLE_ENTRY_SPAWN.facing_deg);
    assert(player.grounded);

    PlayerInput fwd{1.0f, 0.0f, false, false};
    for (int i = 0; i < 60; ++i) {
        player.update_physics(1.0f / 60.0f, fwd, 0.0f);
    }
    assert(player.z > TEMPLE_ENTRY_SPAWN.z + 3.0f);
    assert(player.walk_phase > 1.0f);

    // 3. Verify CameraRigLogic indoor ceiling/wall clamp across all 3 camera modes
    CameraRigLogic cam(0.0f);
    cam.snap_to(player, 0.0f);
    const auto bounds = temple.camera_bounds_for_pos(player.x, player.y, player.z).value();
    for (int m = 0; m < 3; ++m) {
        const CameraPose pose = cam.update(1.0f / 60.0f, player, temple);
        if (cam.mode() != CameraMode::FirstPerson) {
            assert(pose.position.y <= bounds.max_y + 1e-4f);
            assert(pose.position.x >= bounds.min_x - 1e-4f && pose.position.x <= bounds.max_x + 1e-4f);
            assert(pose.position.z >= bounds.min_z - 1e-4f && pose.position.z <= bounds.max_z + 1e-4f);
        }
        cam.cycle_mode();
    }

    std::printf("PASS: Headless C++17 logic suite passed with zero raylib/OpenGL dependencies.\n");
    return 0;
}
