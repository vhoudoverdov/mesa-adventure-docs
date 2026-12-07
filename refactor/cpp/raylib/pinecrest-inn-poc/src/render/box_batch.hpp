#pragma once

#include "../logic/world_interface.hpp"

#include <cstdint>
#include <raylib.h>
#include <vector>

namespace mesa::render {

struct RGB {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

struct RGBA {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a = 255;
};

/**
 * CPU-side box mesh combiner equivalent to Ursina's `bucket.combine(auto_destroy=True)`.
 * Batches hundreds of architectural boxes into a single indexed OpenGL VBO/IBO draw call.
 */
class BoxBatchBuilder {
public:
    void reserve_boxes(size_t box_count);

    // Add a box specified in Mesa logical coordinates (+X East, +Y Up, +Z North)
    // with optional Ursina Euler rotation (rx, ry, rz) in degrees.
    void add_box_logical(
        float lx, float ly, float lz,
        float sx, float sy, float sz,
        RGB color,
        uint8_t alpha = 255,
        logic::Vec3f rot_deg = {0.0f, 0.0f, 0.0f}
    );

    // Upload accumulated geometry into a GPU-resident raylib Mesh.
    Mesh upload_mesh() const;

private:
    std::vector<float> vertices_;
    std::vector<float> normals_;
    std::vector<float> texcoords_;
    std::vector<unsigned char> colors_;
    std::vector<unsigned short> indices_;
};

/**
 * Custom GLSL 330 half-wrap directional + ambient shader ported from
 * `world/atmosphere.py::_FIXED_LIT_FRAGMENT`.
 */
struct LitShaderRig {
    Shader shader{};
    int loc_light_dir = -1;
    int loc_sun_color = -1;
    int loc_amb_color = -1;

    void init();
    void set_lighting(Vector3 light_dir_rl, Vector3 sun_rgb, Vector3 amb_rgb) const;
    void unload();
};

} // namespace mesa::render
