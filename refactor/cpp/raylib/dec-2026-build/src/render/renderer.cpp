#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>

#include "rlgl.h"

namespace mesa {

// ------------------------------------------------------------------ shader
static const char* kVS = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform float uTime;
uniform int uKind;
out vec3 vN;
out vec4 vC;
out vec3 vW;
void main() {
    vec3 p = vertexPosition;
    vec4 w = matModel * vec4(p, 1.0);
    if (uKind == 3) {
        float wave = sin(w.x * 0.55 + uTime * 1.3) * 0.035 + cos(w.z * 0.47 + uTime * 1.05) * 0.035;
        p.y += wave;
        w.y += wave;
    }
    vW = w.xyz;
    vN = normalize(mat3(matNormal) * vertexNormal);
    vC = vertexColor;
    gl_Position = mvp * vec4(p, 1.0);
}
)";

static const char* kFS = R"(#version 330
in vec3 vN;
in vec4 vC;
in vec3 vW;
uniform vec3 uSunDir;
uniform vec3 uSun;
uniform vec3 uAmb;
uniform vec3 uFogColor;
uniform float uFogNear;
uniform float uFogFar;
uniform vec3 uCamPos;
uniform int uKind;
uniform vec4 uTint;
uniform float uTintAmt;
uniform float uAlpha;
uniform float uTime;
uniform float uClipY;
uniform vec2 uNearCut;  // x: cut distance from camera (0 = off), y: keep-below height
out vec4 finalColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
void main() {
    if (vW.y > uClipY) discard;
    if (uNearCut.x > 0.0 && vW.y > uNearCut.y && length(vW - uCamPos) < uNearCut.x) discard;
    vec3 N = normalize(vN);
    if (!gl_FrontFacing) N = -N;
    vec3 base = vC.rgb;
    if (uKind == 2 || uKind == 4) {
        float n = vnoise(vW.xz * 0.9) * 0.6 + vnoise(vW.xz * 3.1) * 0.4;
        base *= 0.93 + 0.12 * n;
    }
    vec3 col;
    if (uKind == 1) {
        col = base;
    } else {
        float ndl = max(dot(N, normalize(uSunDir)), 0.0);
        col = base * (uAmb * 0.55 + uSun * (0.40 + 0.60 * ndl));
    }
    float a = vC.a;
    if (uKind == 3) {
        vec3 V = normalize(uCamPos - vW);
        vec3 H = normalize(V + normalize(uSunDir));
        float shimmer = vnoise(vW.xz * 1.7 + vec2(uTime * 0.6, uTime * 0.4));
        col += uSun * pow(max(dot(vec3(0, 1, 0), H), 0.0), 48.0) * 0.35 + vec3(0.05) * shimmer;
    }
    col = mix(col, uTint.rgb, uTintAmt);
    float d = length(vW - uCamPos);
    float f = clamp((d - uFogNear) / max(1.0, uFogFar - uFogNear), 0.0, 1.0);
    col = mix(col, uFogColor, f * f * (3.0 - 2.0 * f) * 0.92);
    finalColor = vec4(col, a * uAlpha * uTint.a);
}
)";

// ------------------------------------------------------------------ bundles
static bool read_bytes(const std::string& path, std::vector<unsigned char>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    out.resize(static_cast<size_t>(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return true;
}

static GpuPart build_part(const float* pos, const unsigned char* col, const std::vector<uint32_t>& tris, int kind, bool transparent) {
    GpuPart p;
    p.kind = kind;
    p.transparent = transparent;
    Mesh m{};
    int nv = static_cast<int>(tris.size()) * 3;
    m.vertexCount = nv;
    m.triangleCount = static_cast<int>(tris.size());
    m.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned>(nv * 3 * sizeof(float))));
    m.normals = static_cast<float*>(MemAlloc(static_cast<unsigned>(nv * 3 * sizeof(float))));
    m.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned>(nv * 4)));
    Vector3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    int o = 0;
    for (uint32_t t : tris) {
        const float* a = pos + t * 9;
        float e1[3] = {a[3] - a[0], a[4] - a[1], a[5] - a[2]};
        float e2[3] = {a[6] - a[0], a[7] - a[1], a[8] - a[2]};
        float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-9f) { n[0] = 0; n[1] = 1; n[2] = 0; len = 1; }
        for (float& c : n) c /= len;
        if ((kind == KIND_TERRAIN || kind == KIND_WATER || kind == KIND_GROUND) && n[1] < 0) {
            n[0] = -n[0]; n[1] = -n[1]; n[2] = -n[2];
        }
        if (kind == KIND_WATER) { n[0] = 0; n[1] = 1; n[2] = 0; }
        for (int v = 0; v < 3; ++v, ++o) {
            for (int k = 0; k < 3; ++k) {
                m.vertices[o * 3 + k] = a[v * 3 + k];
                m.normals[o * 3 + k] = n[k];
            }
            std::memcpy(m.colors + o * 4, col + (t * 3 + static_cast<uint32_t>(v)) * 4, 4);
            lo.x = std::min(lo.x, a[v * 3]); lo.y = std::min(lo.y, a[v * 3 + 1]); lo.z = std::min(lo.z, a[v * 3 + 2]);
            hi.x = std::max(hi.x, a[v * 3]); hi.y = std::max(hi.y, a[v * 3 + 1]); hi.z = std::max(hi.z, a[v * 3 + 2]);
        }
    }
    UploadMesh(&m, false);
    p.mesh = m;
    p.center = {(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    p.radius = 0.5f * std::sqrt((hi.x - lo.x) * (hi.x - lo.x) + (hi.y - lo.y) * (hi.y - lo.y) + (hi.z - lo.z) * (hi.z - lo.z));
    return p;
}

bool Bundle::load(const std::string& path, std::string* err) {
    std::vector<unsigned char> raw;
    if (!read_bytes(path, raw) || raw.size() < 8 || std::memcmp(raw.data(), "MSBZ", 4) != 0) {
        if (err) *err = "cannot read bundle " + path;
        return false;
    }
    int out_size = 0;
    unsigned char* data = DecompressData(raw.data() + 8, static_cast<int>(raw.size() - 8), &out_size);
    if (!data) {
        if (err) *err = "decompress failed " + path;
        return false;
    }
    size_t off = 0;
    auto rd = [&](void* dst, size_t n) {
        std::memcpy(dst, data + off, n);
        off += n;
    };
    uint32_t count;
    rd(&count, 4);
    for (uint32_t i = 0; i < count && off < static_cast<size_t>(out_size); ++i) {
        uint16_t nl;
        rd(&nl, 2);
        std::string name(reinterpret_cast<char*>(data + off), nl);
        off += nl;
        uint8_t kind;
        uint32_t nv;
        rd(&kind, 1);
        rd(&nv, 4);
        std::vector<float> pos(static_cast<size_t>(nv) * 3);
        std::vector<unsigned char> col(static_cast<size_t>(nv) * 4);
        for (uint32_t v = 0; v < nv; ++v) {
            std::memcpy(&pos[v * 3], data + off, 12);
            std::memcpy(&col[v * 4], data + off + 12, 4);
            off += 16;
        }
        uint32_t ntri = nv / 3;
        std::vector<uint32_t> opaque, transp;
        for (uint32_t t = 0; t < ntri; ++t) {
            unsigned char amin = std::min({col[(t * 3) * 4 + 3], col[(t * 3 + 1) * 4 + 3], col[(t * 3 + 2) * 4 + 3]});
            (amin < 250 || kind == KIND_WATER ? transp : opaque).push_back(t);
        }
        MeshGroup& g = groups_[name];
        // keep GPU buffers bounded: split very large groups into 60k-triangle parts
        auto emit = [&](const std::vector<uint32_t>& tris, bool tr) {
            for (size_t s = 0; s < tris.size(); s += 60000) {
                std::vector<uint32_t> sub(tris.begin() + static_cast<long>(s), tris.begin() + static_cast<long>(std::min(tris.size(), s + 60000)));
                g.parts.push_back(build_part(pos.data(), col.data(), sub, kind, tr));
            }
        };
        if (!opaque.empty()) emit(opaque, false);
        if (!transp.empty()) emit(transp, true);
    }
    MemFree(data);
    return true;
}

void Bundle::unload() {
    for (auto& kv : groups_)
        for (auto& p : kv.second.parts) UnloadMesh(p.mesh);
    groups_.clear();
}

const MeshGroup* Bundle::get(const std::string& name) const {
    auto it = groups_.find(name);
    return it == groups_.end() ? nullptr : &it->second;
}

std::vector<std::string> Bundle::names_with_prefix(const std::string& prefix) const {
    std::vector<std::string> out;
    for (const auto& kv : groups_)
        if (kv.first.compare(0, prefix.size(), prefix) == 0) out.push_back(kv.first);
    std::sort(out.begin(), out.end());
    return out;
}

int RigDef::find(const std::string& name) const {
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].name == name) return static_cast<int>(i);
    return -1;
}

// ------------------------------------------------------------------ renderer
bool Renderer::init(const std::string& dir, std::string* err) {
    art_dir = dir;
    shader_ = LoadShaderFromMemory(kVS, kFS);
    if (shader_.id == 0) {
        if (err) *err = "shader compile failed";
        return false;
    }
    shader_.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(shader_, "matModel");
    shader_.locs[SHADER_LOC_MATRIX_NORMAL] = GetShaderLocation(shader_, "matNormal");
    loc_kind_ = GetShaderLocation(shader_, "uKind");
    loc_tint_ = GetShaderLocation(shader_, "uTint");
    loc_tint_amt_ = GetShaderLocation(shader_, "uTintAmt");
    loc_sun_dir_ = GetShaderLocation(shader_, "uSunDir");
    loc_sun_ = GetShaderLocation(shader_, "uSun");
    loc_amb_ = GetShaderLocation(shader_, "uAmb");
    loc_fog_col_ = GetShaderLocation(shader_, "uFogColor");
    loc_fog_near_ = GetShaderLocation(shader_, "uFogNear");
    loc_fog_far_ = GetShaderLocation(shader_, "uFogFar");
    loc_cam_ = GetShaderLocation(shader_, "uCamPos");
    loc_time_ = GetShaderLocation(shader_, "uTime");
    loc_alpha_ = GetShaderLocation(shader_, "uAlpha");
    loc_clip_ = GetShaderLocation(shader_, "uClipY");
    loc_near_cut_ = GetShaderLocation(shader_, "uNearCut");
    set_near_cut(0.f, 0.f);
    set_clip_y(1e9f);
    material_ = LoadMaterialDefault();
    material_.shader = shader_;
    sphere_ = GenMeshSphere(0.5f, 8, 10);
    cube_ = GenMeshCube(1.f, 1.f, 1.f);

    if (!overworld.load(dir + "/overworld.msb", err)) return false;
    if (!zones.load(dir + "/zones.msb", err)) return false;
    if (!rigs_bundle.load(dir + "/rigs.msb", err)) return false;
    Json rj = Json::load_file(dir + "/rigs.json", err);
    for (const auto& kv : rj.entries()) {
        RigDef def;
        def.id = kv.first;
        for (const auto& n : kv.second["nodes"].items()) {
            RigNode node;
            node.name = n.get_s("name");
            node.parent = n.get_i("parent", -1);
            float off[12];
            for (int k = 0; k < 12; ++k) off[k] = n["offset"][static_cast<size_t>(k)].f();
            node.offset = Mat4::from_3x4(off);
            for (int k = 0; k < 3; ++k) {
                node.base[k] = n["pos"][static_cast<size_t>(k)].f();
                node.base[3 + k] = n["rot"][static_cast<size_t>(k)].f();
                node.base[6 + k] = n["scale"][static_cast<size_t>(k)].f(1.f);
            }
            for (const auto& mn : n["meshes"].items())
                if (const MeshGroup* g = rigs_bundle.get(mn.s())) node.meshes.push_back(g);
            def.nodes.push_back(std::move(node));
        }
        for (const auto& ck : kv.second["clips"].entries()) {
            auto& frames = def.clips[ck.first];
            for (const auto& fr : ck.second.items()) {
                std::vector<std::array<float, 9>> f;
                for (const auto& nd : fr.items()) {
                    std::array<float, 9> a{};
                    for (size_t k = 0; k < 9; ++k) a[k] = nd[k].f();
                    f.push_back(a);
                }
                frames.push_back(std::move(f));
            }
        }
        rigs_[def.id] = std::move(def);
    }
    return true;
}

void Renderer::shutdown() {
    overworld.unload();
    zones.unload();
    rigs_bundle.unload();
    for (auto& kv : tombs) kv.second.unload();
    UnloadMesh(sphere_);
    UnloadMesh(cube_);
    UnloadShader(shader_);
}

Bundle& Renderer::tomb_bundle(const std::string& file) {
    auto it = tombs.find(file);
    if (it != tombs.end()) return it->second;
    // keep at most two dungeon bundles resident (lazy load / unload like the Python ZoneSpec factory)
    if (tombs.size() >= 2) {
        tombs.begin()->second.unload();
        tombs.erase(tombs.begin());
    }
    Bundle& b = tombs[file];
    b.load(art_dir + "/" + file);
    return b;
}

void Renderer::begin_frame(const CameraState& cs, const SceneLighting& L, float time_s) {
    float aspect = static_cast<float>(GetScreenWidth()) / std::max(1, GetScreenHeight());
    float hf = cs.fov_h * 3.14159265f / 180.f;
    float vfov = 2.f * std::atan(std::tan(hf * 0.5f) / aspect) * 180.f / 3.14159265f;
    float pr = cs.pitch_deg * 3.14159265f / 180.f, yr = cs.yaw_deg * 3.14159265f / 180.f;
    Vector3 fwd_u{std::sin(yr) * std::cos(pr), -std::sin(pr), std::cos(yr) * std::cos(pr)};
    cam_.position = to_rl(cs.position.x, cs.position.y, cs.position.z);
    cam_.target = {cam_.position.x + fwd_u.x, cam_.position.y + fwd_u.y, cam_.position.z - fwd_u.z};
    cam_.up = {0, 1, 0};
    cam_.fovy = vfov;
    cam_.projection = CAMERA_PERSPECTIVE;
    {
        Vector3 f{cam_.target.x - cam_.position.x, cam_.target.y - cam_.position.y, cam_.target.z - cam_.position.z};
        float l = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
        fwd_ = {f.x / l, f.y / l, f.z / l};
        float vh = vfov * 3.14159265f / 360.f;
        float hh = std::atan(std::tan(vh) * aspect);
        cull_half_ = std::atan(std::sqrt(std::tan(vh) * std::tan(vh) + std::tan(hh) * std::tan(hh))) + 0.05f;
    }
    rlSetClipPlanes(0.1, 900.0);
    BeginMode3D(cam_);
    rlDisableBackfaceCulling();
    float sun_dir[3] = {L.sun_dir.x, L.sun_dir.y, -L.sun_dir.z};
    float sun[3] = {L.sun.x, L.sun.y, L.sun.z};
    float amb[3] = {L.ambient.x, L.ambient.y, L.ambient.z};
    float fog[3] = {L.sky.r / 255.f, L.sky.g / 255.f, L.sky.b / 255.f};
    float camp[3] = {cam_.position.x, cam_.position.y, cam_.position.z};
    SetShaderValue(shader_, loc_sun_dir_, sun_dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, loc_sun_, sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, loc_amb_, amb, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, loc_fog_col_, fog, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, loc_fog_near_, &L.fog_near, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, loc_fog_far_, &L.fog_far, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, loc_cam_, camp, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, loc_time_, &time_s, SHADER_UNIFORM_FLOAT);
    transparent_.clear();
}

void Renderer::set_near_cut(float dist, float keep_below_y) {
    float v[2] = {dist, keep_below_y};
    SetShaderValue(shader_, loc_near_cut_, v, SHADER_UNIFORM_VEC2);
}

void Renderer::set_clip_y(float y) { SetShaderValue(shader_, loc_clip_, &y, SHADER_UNIFORM_FLOAT); }

void Renderer::end_frame() {
    flush_transparent();
    rlEnableBackfaceCulling();
    EndMode3D();
}

void Renderer::set_part_uniforms(int kind, Color tint, float amt, float alpha) {
    float t[4] = {tint.r / 255.f, tint.g / 255.f, tint.b / 255.f, tint.a / 255.f};
    SetShaderValue(shader_, loc_kind_, &kind, SHADER_UNIFORM_INT);
    SetShaderValue(shader_, loc_tint_, t, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader_, loc_tint_amt_, &amt, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_, loc_alpha_, &alpha, SHADER_UNIFORM_FLOAT);
}

bool Renderer::visible(Vector3 c, float r, float max_dist) const {
    float dx = c.x - cam_.position.x, dy = c.y - cam_.position.y, dz = c.z - cam_.position.z;
    float d2 = dx * dx + dy * dy + dz * dz;
    float lim = max_dist + r;
    if (d2 > lim * lim) return false;
    float d = std::sqrt(d2);
    if (d <= r) return true;
    float cosang = (dx * fwd_.x + dy * fwd_.y + dz * fwd_.z) / d;
    float ang = std::acos(std::clamp(cosang, -1.f, 1.f));
    return ang <= cull_half_ + std::asin(std::min(1.f, r / d));
}

void Renderer::draw_group(const MeshGroup* g, const Mat4& model, Color tint, float amt, float max_dist) {
    if (!g) return;
    for (const auto& p : g->parts) {
        Vector3 c = model.transform(p.center);
        float dx = c.x - cam_.position.x, dy = c.y - cam_.position.y, dz = c.z - cam_.position.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (!visible(c, p.radius, max_dist)) continue;
        if (p.transparent) {
            transparent_.push_back({&p, model, tint, amt, d2});
            continue;
        }
        set_part_uniforms(p.kind, tint, amt, 1.f);
        DrawMesh(p.mesh, material_, model.to_rl());
    }
}

void Renderer::draw_bundle_prefix(const Bundle& b, const std::string& prefix, float max_dist) {
    for (const auto& n : b.names_with_prefix(prefix)) draw_group(b.get(n), Mat4::identity(), WHITE, 0.f, max_dist);
}

void Renderer::flush_transparent() {
    std::sort(transparent_.begin(), transparent_.end(), [](const Deferred& a, const Deferred& b) { return a.dist2 > b.dist2; });
    rlDisableDepthMask();
    for (const auto& d : transparent_) {
        set_part_uniforms(d.part->kind, d.tint, d.amt, 1.f);
        DrawMesh(d.part->mesh, material_, d.model.to_rl());
    }
    rlEnableDepthMask();
    transparent_.clear();
}

const RigDef* Renderer::rig(const std::string& id) const {
    auto it = rigs_.find(id);
    return it == rigs_.end() ? nullptr : &it->second;
}

static void lerp9(const std::array<float, 9>& a, const std::array<float, 9>& b, float t, float* out) {
    for (int k = 0; k < 9; ++k) out[k] = a[static_cast<size_t>(k)] + (b[static_cast<size_t>(k)] - a[static_cast<size_t>(k)]) * t;
}

static bool sample_clip(const RigDef& rig, const std::string& clip, float u, bool loop, size_t node_minus1, float* out) {
    auto it = rig.clips.find(clip);
    if (it == rig.clips.end() || it->second.empty()) return false;
    const auto& fr = it->second;
    if (node_minus1 >= fr[0].size()) return false;
    size_t n = fr.size();
    if (n == 1) {
        lerp9(fr[0][node_minus1], fr[0][node_minus1], 0, out);
        return true;
    }
    float f = loop ? (u - std::floor(u)) * static_cast<float>(n) : clampf(u, 0.f, 1.f) * static_cast<float>(n - 1);
    size_t i0 = static_cast<size_t>(f) % n;
    size_t i1 = loop ? (i0 + 1) % n : std::min(n - 1, i0 + 1);
    lerp9(fr[i0][node_minus1], fr[i1][node_minus1], f - std::floor(f), out);
    return true;
}

void Renderer::compute_node_mats(const RigDef& rig, const Mat4& root, const RigAnim& a,
                                 const std::map<std::string, PivotPose>* ov, std::vector<Mat4>& out) {
    out.assign(rig.nodes.size(), root);
    for (size_t i = 1; i < rig.nodes.size(); ++i) {
        const RigNode& n = rig.nodes[i];
        float trs[9];
        std::memcpy(trs, n.base, sizeof trs);
        size_t k = i - 1;
        float tmp[9];
        if (a.ko_t >= 0 && sample_clip(rig, "ko", a.ko_t, false, k, tmp)) std::memcpy(trs, tmp, sizeof trs);
        else if (a.cast_t >= 0 && sample_clip(rig, "cast", a.cast_t / 0.449f, true, k, tmp)) std::memcpy(trs, tmp, sizeof trs);
        else if (a.attack_t >= 0 && sample_clip(rig, "attack", a.attack_t, false, k, tmp)) std::memcpy(trs, tmp, sizeof trs);
        else {
            float idle[9], walk[9];
            bool hi = sample_clip(rig, "idle", a.time_s * 1.6f / (2.f * 3.14159265f), true, k, idle);
            bool hw = sample_clip(rig, "walk", a.walk_phase / (2.f * 3.14159265f), true, k, walk);
            if (hi && hw) {
                for (int c = 0; c < 9; ++c) trs[c] = idle[c] + (walk[c] - idle[c]) * clampf(a.speed_ratio, 0, 1);
            } else if (hw) {
                for (int c = 0; c < 9; ++c) trs[c] = n.base[c] + (walk[c] - n.base[c]) * clampf(a.speed_ratio, 0, 1);
            } else if (hi) {
                std::memcpy(trs, idle, sizeof trs);
            }
        }
        if (ov) {
            auto it = ov->find(n.name);
            if (it != ov->end()) {
                trs[0] = n.base[0] + it->second.pos.x;
                trs[1] = n.base[1] + it->second.pos.y;
                trs[2] = n.base[2] + it->second.pos.z;
                trs[3] = it->second.rot.x;
                trs[4] = it->second.rot.y;
                trs[5] = it->second.rot.z;
            }
        }
        Mat4 local = ursina_local(trs[0], trs[1], trs[2], trs[3], trs[4], trs[5], trs[6], trs[7], trs[8]);
        int p = n.parent < 0 ? 0 : n.parent;
        out[i] = out[static_cast<size_t>(p)] * n.offset * local;
    }
}

void Renderer::draw_rig(const RigDef& rig, const Mat4& root, const RigAnim& a, Color tint, float amt,
                        const std::map<std::string, PivotPose>* ov, float alpha) {
    std::vector<Mat4> mats;
    compute_node_mats(rig, root, a, ov, mats);
    for (size_t i = 0; i < rig.nodes.size(); ++i)
        for (const MeshGroup* g : rig.nodes[i].meshes)
            for (const auto& p : g->parts) {
                if (alpha < 0.99f || p.transparent) {
                    Vector3 c = mats[i].transform(p.center);
                    float dx = c.x - cam_.position.x, dy = c.y - cam_.position.y, dz = c.z - cam_.position.z;
                    Color t2 = tint;
                    t2.a = static_cast<unsigned char>(tint.a * alpha);
                    transparent_.push_back({&p, mats[i], t2, amt, dx * dx + dy * dy + dz * dz});
                    continue;
                }
                set_part_uniforms(p.kind, tint, amt, 1.f);
                DrawMesh(p.mesh, material_, mats[i].to_rl());
            }
}

Mat4 Renderer::rig_node_world(const RigDef& rig, const Mat4& root, const RigAnim& a, const std::string& node,
                              const std::map<std::string, PivotPose>* ov) {
    std::vector<Mat4> mats;
    compute_node_mats(rig, root, a, ov, mats);
    int idx = rig.find(node);
    return idx < 0 ? root : mats[static_cast<size_t>(idx)];
}

void Renderer::draw_sphere(Vector3 p, float r, Color c, bool unlit) {
    Mat4 m = Mat4::identity();
    m.at(0, 0) = m.at(1, 1) = m.at(2, 2) = r * 2.f;
    m.at(0, 3) = p.x;
    m.at(1, 3) = p.y;
    m.at(2, 3) = p.z;
    set_part_uniforms(unlit ? KIND_UNLIT : KIND_LIT, c, 1.f, 1.f);
    if (c.a < 250) rlDisableDepthMask();
    DrawMesh(sphere_, material_, m.to_rl());
    if (c.a < 250) rlEnableDepthMask();
}

void Renderer::draw_box(const Mat4& m, Color c, bool unlit) {
    set_part_uniforms(unlit ? KIND_UNLIT : KIND_LIT, c, 1.f, 1.f);
    if (c.a < 250) rlDisableDepthMask();
    DrawMesh(cube_, material_, m.to_rl());
    if (c.a < 250) rlEnableDepthMask();
}

void Renderer::draw_blob_shadow(Vector3 p, float r, float alpha) {
    Mat4 m = Mat4::identity();
    m.at(0, 0) = r * 2.f;
    m.at(1, 1) = 0.02f;
    m.at(2, 2) = r * 2.f;
    m.at(0, 3) = p.x;
    m.at(1, 3) = p.y + 0.03f;
    m.at(2, 3) = p.z;
    draw_box(m, Color{18, 16, 14, static_cast<unsigned char>(130 * alpha)}, true);
}

}  // namespace mesa
