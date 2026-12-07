#pragma once

#include "../logic/player_physics.hpp"
#include "../logic/tavern_data.hpp"
#include "box_batch.hpp"

#include <string_view>

namespace mesa::render {

/**
 * Raylib 3D presentation layer for The Pinecrest Inn (`world/tavern_scene.py`),
 * including both stories, the 14-step West staircase, 6 furnished upstairs guest rooms
 * with room-specific exterior window dioramas, pub curios/paintings, static placeholder
 * townsfolk/guests, and Sara the tortoiseshell inn cat.
 */
class TavernRenderer {
public:
    void init(const logic::TavernWorldData& data);
    void unload();

    void draw_scene(
        const logic::TavernWorldData& data,
        const logic::ExplorerPhysics& player,
        bool show_player,
        float time_s,
        float time_of_day
    );

    void draw_nameplates_2d(
        const logic::TavernWorldData& data,
        const logic::ExplorerPhysics& player,
        const Camera3D& cam
    ) const;

private:
    void build_architecture(const logic::TavernWorldData& data, BoxBatchBuilder& lit_b, BoxBatchBuilder& unlit_b);
    void build_hinged_doors(const logic::TavernWorldData& data, BoxBatchBuilder& lit_b);
    void build_window_dioramas(const logic::TavernWorldData& data, BoxBatchBuilder& lit_b, BoxBatchBuilder& unlit_b);
    void build_darts_and_dice_props(BoxBatchBuilder& lit_b, BoxBatchBuilder& unlit_b);

    void add_tartan_carpet(BoxBatchBuilder& lit_b, float cx, float y, float cz, float width, float depth, float pitch = 1.65f);
    void add_antler_trophy(BoxBatchBuilder& lit_b, logic::Vec3f pos);
    void add_curio_shelf(BoxBatchBuilder& lit_b, logic::Vec3f pos, char facing, float width, int seed, bool compact = false);
    void add_wall_plate(BoxBatchBuilder& lit_b, logic::Vec3f pos, char facing, RGB rgb);
    void add_wall_sconce(BoxBatchBuilder& lit_b, BoxBatchBuilder& unlit_b, logic::Vec3f pos, char facing);
    void add_pub_garland(BoxBatchBuilder& lit_b, logic::Vec3f pos, char facing, float width);
    void add_framed_painting(BoxBatchBuilder& lit_b, logic::Vec3f pos, char facing, std::string_view theme, float width, float height);

    void draw_explorer(const logic::ExplorerPhysics& player);
    void draw_static_npc(const logic::TavernNPC& npc);
    void draw_static_sara(const logic::TavernCat& cat);
    void draw_hearth_flames(float time_s);

    LitShaderRig lit_rig_{};
    Mesh lit_mesh_{};
    Mesh unlit_mesh_{};
    Mesh unit_cube_mesh_{};
    Material lit_mat_{};
    Material unlit_mat_{};
};

} // namespace mesa::render
