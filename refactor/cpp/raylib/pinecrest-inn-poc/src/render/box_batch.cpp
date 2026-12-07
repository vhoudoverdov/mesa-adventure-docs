#include "box_batch.hpp"
#include "coord_adapter.hpp"

#include <cmath>
#include <cstring>

namespace mesa::render {

namespace {

struct FaceDef {
    float nx, ny, nz;
    float v[4][3];
};

// Unit half-cube faces (-0.5..+0.5) wound CCW in OpenGL right-handed space.
constexpr FaceDef kCubeFaces[6] = {
    // +Z face
    { 0.0f,  0.0f,  1.0f, {{-0.5f, -0.5f,  0.5f}, { 0.5f, -0.5f,  0.5f}, { 0.5f,  0.5f,  0.5f}, {-0.5f,  0.5f,  0.5f}}},
    // -Z face
    { 0.0f,  0.0f, -1.0f, {{ 0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f,  0.5f, -0.5f}, { 0.5f,  0.5f, -0.5f}}},
    // +X face
    { 1.0f,  0.0f,  0.0f, {{ 0.5f, -0.5f,  0.5f}, { 0.5f, -0.5f, -0.5f}, { 0.5f,  0.5f, -0.5f}, { 0.5f,  0.5f,  0.5f}}},
    // -X face
    {-1.0f,  0.0f,  0.0f, {{-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f,  0.5f}, {-0.5f,  0.5f,  0.5f}, {-0.5f,  0.5f, -0.5f}}},
    // +Y face
    { 0.0f,  1.0f,  0.0f, {{-0.5f,  0.5f,  0.5f}, { 0.5f,  0.5f,  0.5f}, { 0.5f,  0.5f, -0.5f}, {-0.5f,  0.5f, -0.5f}}},
    // -Y face
    { 0.0f, -1.0f,  0.0f, {{-0.5f, -0.5f, -0.5f}, { 0.5f, -0.5f, -0.5f}, { 0.5f, -0.5f,  0.5f}, {-0.5f, -0.5f,  0.5f}}},
};

constexpr const char* kLitVertexShader = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragNormal;
out vec4 fragColor;

void main() {
    fragNormal = normalize(mat3(matModel) * vertexNormal);
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

// Half-wrap lighting model matching `world/atmosphere.py::_FIXED_LIT_FRAGMENT`:
//   lighting = amb * 0.55 + sun_col * (0.40 + 0.60 * NdotL)
constexpr const char* kLitFragmentShader = R"GLSL(
#version 330
in vec3 fragNormal;
in vec4 fragColor;

uniform vec4 colDiffuse;
uniform vec3 uLightDir;
uniform vec3 uSunColor;
uniform vec3 uAmbColor;

out vec4 finalColor;

void main() {
    vec4 baseCol = fragColor * colDiffuse;
    vec3 N = normalize(fragNormal);
    vec3 L = normalize(uLightDir);
    float NdotL = clamp(dot(N, L), 0.0, 1.0);
    vec3 lighting = uAmbColor * 0.55 + uSunColor * (0.40 + 0.60 * NdotL);
    finalColor = vec4(baseCol.rgb * lighting, baseCol.a);
}
)GLSL";

} // namespace

void BoxBatchBuilder::reserve_boxes(size_t box_count) {
    vertices_.reserve(box_count * 24 * 3);
    normals_.reserve(box_count * 24 * 3);
    texcoords_.reserve(box_count * 24 * 2);
    colors_.reserve(box_count * 24 * 4);
    indices_.reserve(box_count * 36);
}

void BoxBatchBuilder::add_box_logical(
    float lx, float ly, float lz,
    float sx, float sy, float sz,
    RGB color,
    uint8_t alpha,
    logic::Vec3f rot_deg
) {
    const Vector3 center = to_rl_pos(lx, ly, lz);
    const bool has_rot =
        (std::abs(rot_deg.x) > 1e-4f) ||
        (std::abs(rot_deg.y) > 1e-4f) ||
        (std::abs(rot_deg.z) > 1e-4f);

    // Right-handed OpenGL angles matching S * R_ursina * S for S = diag(1, 1, -1)
    const float ax = -rot_deg.x * kDegToRad;
    const float ay = -rot_deg.y * kDegToRad;
    const float az =  rot_deg.z * kDegToRad;
    const float cx = std::cos(ax), sx_r = std::sin(ax);
    const float cy = std::cos(ay), sy_r = std::sin(ay);
    const float cz = std::cos(az), sz_r = std::sin(az);

    auto rot_vec = [&](float x0, float y0, float z0, float& ox, float& oy, float& oz) {
        if (!has_rot) {
            ox = x0; oy = y0; oz = z0;
            return;
        }
        // R_y(ay) * R_x(ax) * R_z(az)
        const float x1 = x0 * cz - y0 * sz_r;
        const float y1 = x0 * sz_r + y0 * cz;
        const float z1 = z0;

        const float x2 = x1;
        const float y2 = y1 * cx - z1 * sx_r;
        const float z2 = y1 * sx_r + z1 * cx;

        ox =  x2 * cy + z2 * sy_r;
        oy =  y2;
        oz = -x2 * sy_r + z2 * cy;
    };

    for (const auto& f : kCubeFaces) {
        const auto base_idx = static_cast<unsigned short>(vertices_.size() / 3);
        float rnx = f.nx, rny = f.ny, rnz = f.nz;
        rot_vec(f.nx, f.ny, f.nz, rnx, rny, rnz);

        for (int i = 0; i < 4; ++i) {
            float vx = 0.0f, vy = 0.0f, vz = 0.0f;
            rot_vec(f.v[i][0] * sx, f.v[i][1] * sy, f.v[i][2] * sz, vx, vy, vz);

            vertices_.push_back(center.x + vx);
            vertices_.push_back(center.y + vy);
            vertices_.push_back(center.z + vz);

            normals_.push_back(rnx);
            normals_.push_back(rny);
            normals_.push_back(rnz);

            texcoords_.push_back((i == 1 || i == 2) ? 1.0f : 0.0f);
            texcoords_.push_back((i >= 2) ? 1.0f : 0.0f);

            colors_.push_back(color.r);
            colors_.push_back(color.g);
            colors_.push_back(color.b);
            colors_.push_back(alpha);
        }
        indices_.push_back(base_idx + 0);
        indices_.push_back(base_idx + 1);
        indices_.push_back(base_idx + 2);
        indices_.push_back(base_idx + 0);
        indices_.push_back(base_idx + 2);
        indices_.push_back(base_idx + 3);
    }
}

Mesh BoxBatchBuilder::upload_mesh() const {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(vertices_.size() / 3);
    mesh.triangleCount = static_cast<int>(indices_.size() / 3);

    mesh.vertices = static_cast<float*>(MemAlloc(vertices_.size() * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(normals_.size() * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(texcoords_.size() * sizeof(float)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(colors_.size() * sizeof(unsigned char)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(indices_.size() * sizeof(unsigned short)));

    std::memcpy(mesh.vertices, vertices_.data(), vertices_.size() * sizeof(float));
    std::memcpy(mesh.normals, normals_.data(), normals_.size() * sizeof(float));
    std::memcpy(mesh.texcoords, texcoords_.data(), texcoords_.size() * sizeof(float));
    std::memcpy(mesh.colors, colors_.data(), colors_.size() * sizeof(unsigned char));
    std::memcpy(mesh.indices, indices_.data(), indices_.size() * sizeof(unsigned short));

    UploadMesh(&mesh, false);
    return mesh;
}

void LitShaderRig::init() {
    shader = LoadShaderFromMemory(kLitVertexShader, kLitFragmentShader);
    loc_light_dir = GetShaderLocation(shader, "uLightDir");
    loc_sun_color = GetShaderLocation(shader, "uSunColor");
    loc_amb_color = GetShaderLocation(shader, "uAmbColor");
}

void LitShaderRig::set_lighting(Vector3 light_dir_rl, Vector3 sun_rgb, Vector3 amb_rgb) const {
    const float dir[3] = {light_dir_rl.x, light_dir_rl.y, light_dir_rl.z};
    const float sun[3] = {sun_rgb.x, sun_rgb.y, sun_rgb.z};
    const float amb[3] = {amb_rgb.x, amb_rgb.y, amb_rgb.z};
    SetShaderValue(shader, loc_light_dir, dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, loc_sun_color, sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, loc_amb_color, amb, SHADER_UNIFORM_VEC3);
}

void LitShaderRig::unload() {
    if (shader.id != 0) {
        UnloadShader(shader);
        shader = Shader{};
    }
}

} // namespace mesa::render
