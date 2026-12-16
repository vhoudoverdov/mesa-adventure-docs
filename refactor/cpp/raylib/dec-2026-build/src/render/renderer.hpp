// raylib render layer: baked-geometry bundles (.msb), named-pivot rigs with sampled clips, the lit
// half-wrap GLSL 330 shader (ambient*0.55 + sun*(0.40 + 0.60*NdotL), two-sided), animated water,
// distance fog, and a handful of primitive helpers for projectiles / pickups / effects.
#pragma once
#include <array>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../core/json.hpp"
#include "../core/player.hpp"
#include "coords.hpp"
#include "raylib.h"

namespace mesa {

enum MeshKind { KIND_LIT = 0, KIND_UNLIT = 1, KIND_GROUND = 2, KIND_WATER = 3, KIND_TERRAIN = 4 };

struct GpuPart {
    Mesh mesh{};
    Vector3 center{};  // GL space
    float radius = 0;
    int kind = 0;
    bool transparent = false;
};
struct MeshGroup {
    std::vector<GpuPart> parts;
};

class Bundle {
public:
    bool load(const std::string& path, std::string* err = nullptr);
    void unload();
    const MeshGroup* get(const std::string& name) const;
    std::vector<std::string> names_with_prefix(const std::string& prefix) const;
    bool loaded() const { return !groups_.empty(); }

private:
    std::unordered_map<std::string, MeshGroup> groups_;
};

struct RigNode {
    std::string name;
    int parent = -1;
    Mat4 offset;
    float base[9];  // pos, rot, scale (Ursina)
    std::vector<const MeshGroup*> meshes;
};
struct RigDef {
    std::string id;
    std::vector<RigNode> nodes;
    std::map<std::string, std::vector<std::vector<std::array<float, 9>>>> clips;  // clip -> frames -> node(1..)
    int find(const std::string& name) const;
};

// Animation state handed in by the game layer (mirrors the Python visual.update inputs).
struct RigAnim {
    float time_s = 0;
    float walk_phase = 0, speed_ratio = 0;
    float attack_t = -1;  // 0..1 swing progress, <0 none
    float cast_t = -1;    // >=0 while casting (seconds)
    float ko_t = -1;      // 0..1 collapse, <0 alive
};

struct SceneLighting {
    Vector3 sun_dir{0.4f, 0.8f, -0.3f};
    Vector3 sun{1.0f, 0.96f, 0.88f};
    Vector3 ambient{0.62f, 0.66f, 0.74f};
    Color sky{142, 188, 226, 255};
    float fog_near = 60, fog_far = 170;
};

class Renderer {
public:
    bool init(const std::string& art_dir, std::string* err);
    void shutdown();

    void begin_frame(const CameraState& cam, const SceneLighting& light, float time_s);
    void end_frame();
    // Cutaway: fragments above this world height are discarded (interior upper storeys / roofs).
    void set_clip_y(float y);
    // Indoor see-through: discard geometry closer to the camera than `dist` and above `keep_below_y` (walls between
    // the isometric camera and the player). dist <= 0 disables it.
    void set_near_cut(float dist, float keep_below_y);

    // Draw every part of a named group (opaque now, transparent deferred to flush_transparent()).
    void draw_group(const MeshGroup* g, const Mat4& model = Mat4::identity(), Color tint = WHITE, float tint_amt = 0.f,
                    float max_dist = 1e9f);
    void draw_bundle_prefix(const Bundle& b, const std::string& prefix, float max_dist);
    void flush_transparent();

    const RigDef* rig(const std::string& id) const;
    void draw_rig(const RigDef& rig, const Mat4& root, const RigAnim& anim, Color tint = WHITE, float tint_amt = 0.f,
                  const std::map<std::string, PivotPose>* overrides = nullptr, float alpha = 1.f);
    // world matrix of a rig node for the given animation (for held weapons / sockets)
    Mat4 rig_node_world(const RigDef& rig, const Mat4& root, const RigAnim& anim, const std::string& node,
                        const std::map<std::string, PivotPose>* overrides = nullptr);

    void draw_sphere(Vector3 gl_pos, float r, Color c, bool unlit = true);
    void draw_box(const Mat4& m, Color c, bool unlit = false);
    void draw_blob_shadow(Vector3 gl_pos, float r, float alpha);

    Camera3D camera() const { return cam_; }
    Vector3 cam_gl_pos() const { return cam_.position; }

    Bundle overworld, zones, rigs_bundle;
    std::map<std::string, Bundle> tombs;  // by file name (lazy)
    Bundle& tomb_bundle(const std::string& file);
    std::string art_dir;

private:
    void compute_node_mats(const RigDef& rig, const Mat4& root, const RigAnim& anim,
                           const std::map<std::string, PivotPose>* overrides, std::vector<Mat4>& out);
    void set_part_uniforms(int kind, Color tint, float tint_amt, float alpha);
    struct Deferred {
        const GpuPart* part;
        Mat4 model;
        Color tint;
        float amt;
        float dist2;
    };
    std::vector<Deferred> transparent_;
    Shader shader_{};
    Material material_{};
    int loc_kind_ = -1, loc_tint_ = -1, loc_tint_amt_ = -1, loc_sun_dir_ = -1, loc_sun_ = -1, loc_amb_ = -1,
        loc_fog_col_ = -1, loc_fog_near_ = -1, loc_fog_far_ = -1, loc_cam_ = -1, loc_time_ = -1, loc_alpha_ = -1;
    int loc_clip_ = -1, loc_near_cut_ = -1;
    Camera3D cam_{};
    Vector3 fwd_{0, 0, -1};
    float cull_cos_ = -1.f, cull_half_ = 3.14f;

public:
    bool visible(Vector3 c, float r, float max_dist) const;

private:
    Mesh sphere_{}, cube_{};
    std::unordered_map<std::string, RigDef> rigs_;
};

}  // namespace mesa
