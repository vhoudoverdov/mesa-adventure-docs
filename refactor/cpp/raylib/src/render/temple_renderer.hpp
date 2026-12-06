#pragma once

#include "../logic/player_physics.hpp"
#include "../logic/temple_data.hpp"
#include "box_batch.hpp"

#include <string_view>
#include <vector>

namespace mesa::render {

struct SunPoolSpec {
    float x;
    float z;
    float sx;
    float sz;
    RGB rgb;
};

/**
 * Raylib presentation layer for Crownwatch Temple (`world/temple_scene.py`)
 * and the articulated blocky explorer avatar (`core/player.py`).
 */
class TempleRenderer {
public:
    void init(const logic::TempleWorldData& data);
    void unload();

    void draw_scene(
        const logic::ExplorerPhysics& player,
        bool show_player,
        float time_of_day
    );

private:
    void build_architecture(const logic::TempleWorldData& data, BoxBatchBuilder& lit_b, BoxBatchBuilder& unlit_b);
    void add_stained_glass_window(
        BoxBatchBuilder& lit_b,
        BoxBatchBuilder& unlit_b,
        logic::Vec3f pos,
        char facing,
        float width,
        float height,
        std::string_view style
    );
    void draw_explorer(const logic::ExplorerPhysics& player);

    LitShaderRig lit_rig_{};
    Mesh lit_mesh_{};
    Mesh unlit_mesh_{};
    Mesh unit_cube_mesh_{};
    Material lit_mat_{};
    Material unlit_mat_{};
    std::vector<SunPoolSpec> sun_pools_;
};

} // namespace mesa::render
