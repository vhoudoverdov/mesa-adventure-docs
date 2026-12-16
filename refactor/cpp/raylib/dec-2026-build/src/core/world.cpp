#include "world.hpp"

#include <cmath>
#include <cstring>
#include <fstream>

namespace mesa {

static bool read_file_bytes(const std::string& path, std::vector<char>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    out.resize(static_cast<size_t>(f.tellg()));
    f.seekg(0);
    f.read(out.data(), static_cast<std::streamsize>(out.size()));
    return static_cast<bool>(f);
}

// ------------------------------------------------------------------ colliders
void BoxCollider::push_out(float& px, float& pz, float radius) const {
    double r = rot * kDeg2Rad;
    double s = std::sin(r), c = std::cos(r);
    double dx = px - x, dz = pz - z;
    double lx = dx * c - dz * s;
    double lz = dx * s + dz * c;
    double cx = std::max<double>(-hx, std::min<double>(hx, lx));
    double cz = std::max<double>(-hz, std::min<double>(hz, lz));
    double ox = lx - cx, oz = lz - cz;
    double d2 = ox * ox + oz * oz;
    if (d2 >= static_cast<double>(radius) * radius) return;
    double nlx, nlz;
    if (d2 > 1e-10) {
        double d = std::sqrt(d2);
        nlx = cx + ox / d * radius;
        nlz = cz + oz / d * radius;
    } else {
        struct Gap { double g, ax, az; };
        Gap gaps[4] = {{hx - lx, 1, 0}, {lx + hx, -1, 0}, {hz - lz, 0, 1}, {lz + hz, 0, -1}};
        Gap best = gaps[0];
        for (int k = 1; k < 4; ++k)
            if (gaps[k].g < best.g) best = gaps[k];
        nlx = lx + best.ax * (best.g + radius);
        nlz = lz + best.az * (best.g + radius);
    }
    px = static_cast<float>(x + nlx * c + nlz * s);
    pz = static_cast<float>(z - nlx * s + nlz * c);
}

bool BridgeDeck::height_at(float x, float z, float& out) const {
    if (std::fabs(x - cx) <= hx && std::fabs(z - cz) <= hz) {
        float t = axis_x ? (x - cx) / std::max(1e-4f, hx) : (z - cz) / std::max(1e-4f, hz);
        out = base_y + amp * std::max(0.f, 1.f - t * t);
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ terrain grid
bool TerrainGrid::load(const std::string& path) {
    std::vector<char> buf;
    if (!read_file_bytes(path, buf) || buf.size() < 20 || std::memcmp(buf.data(), "MTER", 4) != 0) return false;
    uint32_t n, nb;
    std::memcpy(&n, buf.data() + 4, 4);
    std::memcpy(&nb, buf.data() + 8, 4);
    std::memcpy(&lo_, buf.data() + 12, 4);
    std::memcpy(&hi_, buf.data() + 16, 4);
    size_t off = 20, cells = static_cast<size_t>(n) * n;
    if (buf.size() < off + cells * 8 + static_cast<size_t>(nb) * nb) return false;
    h_.resize(cells);
    w_.resize(cells);
    std::memcpy(h_.data(), buf.data() + off, cells * 4);
    off += cells * 4;
    std::memcpy(w_.data(), buf.data() + off, cells * 4);
    off += cells * 4;
    b_.assign(buf.begin() + static_cast<long>(off), buf.begin() + static_cast<long>(off + static_cast<size_t>(nb) * nb));
    n_ = static_cast<int>(n);
    nb_ = static_cast<int>(nb);
    return true;
}

float TerrainGrid::bilinear(const std::vector<float>& g, float x, float z) const {
    // Port of sample_ground_fast (float32 inputs, double accumulate like Python floats)
    double inv = (n_ - 1) / static_cast<double>(hi_ - lo_);
    double cxv = std::max<double>(lo_ + 1e-4, std::min<double>(hi_ - 1e-4, x));
    double czv = std::max<double>(lo_ + 1e-4, std::min<double>(hi_ - 1e-4, z));
    double fx = (cxv - lo_) * inv, fz = (czv - lo_) * inv;
    int ix = static_cast<int>(fx), iz = static_cast<int>(fz);
    ix = clampi(ix, 0, n_ - 2);
    iz = clampi(iz, 0, n_ - 2);
    double tx = fx - ix, tz = fz - iz, omx = 1.0 - tx, omz = 1.0 - tz;
    auto at = [&](int r, int c) { return static_cast<double>(g[static_cast<size_t>(r) * n_ + c]); };
    return static_cast<float>(at(iz, ix) * omx * omz + at(iz, ix + 1) * tx * omz + at(iz + 1, ix) * omx * tz +
                              at(iz + 1, ix + 1) * tx * tz);
}

float TerrainGrid::height(float x, float z) const { return n_ ? bilinear(h_, x, z) : 0.f; }
float TerrainGrid::water(float x, float z) const { return n_ ? bilinear(w_, x, z) : -10.f; }
int TerrainGrid::biome(float x, float z) const {
    if (!nb_) return 0;
    float t = (x - lo_) / (hi_ - lo_), u = (z - lo_) / (hi_ - lo_);
    int ix = clampi(static_cast<int>(std::lround(t * (nb_ - 1))), 0, nb_ - 1);
    int iz = clampi(static_cast<int>(std::lround(u * (nb_ - 1))), 0, nb_ - 1);
    return b_[static_cast<size_t>(iz) * nb_ + ix];
}

// ------------------------------------------------------------------ overworld
static V3 vec3_of(const Json& j) { return {j[0].f(), j[1].f(), j[2].f()}; }

bool OverworldWorld::load(const std::string& dir, std::string* err) {
    if (!terrain.load(dir + "/terrain.bin")) {
        if (err) *err = "terrain.bin missing";
        return false;
    }
    raw = Json::load_file(dir + "/world.json", err);
    if (!raw.is_object()) return false;
    for (const auto& b : raw["bridges"].items())
        bridges.push_back({b.get_f("cx"), b.get_f("cz"), b.get_f("half_x"), b.get_f("half_z"), b.get_f("base_y"),
                           b.get_f("curve_amp"), b.get_s("axis", "x") == "x"});
    for (const auto& c : raw["colliders"].items()) circles.push_back({c.get_f("x"), c.get_f("z"), c.get_f("radius")});
    for (const auto& b : raw["box_colliders"].items())
        boxes.push_back({b.get_f("x"), b.get_f("z"), b.get_f("half_x"), b.get_f("half_z"), b.get_f("rot_deg")});
    for (const auto& l : raw["landmarks"].items())
        landmarks.push_back({l.get_s("id"), l.get_s("name"), l.get_s("biome"), l.get_s("kind"), l.get_f("x"), l.get_f("z"),
                             l.get_f("radius")});
    for (const auto& c : raw["campfires"].items()) campfires.push_back(vec3_of(c));
    const Json& k = raw["constants"];
    world_bound = k["WORLD_BOUND"].f(230.f);
    for (const auto& b : k["BIOME_IDS"].items()) biome_ids.push_back(b.s());
    for (const auto& kv : k["BIOME_DISPLAY_NAMES"].entries()) biome_names[kv.first] = kv.second.s();
    for (const auto& kv : k["FAST_TRAVEL_SPOTS"].entries()) {
        const Json& s = kv.second;
        fast_travel.push_back({s.get_s("key"), s.get_s("biome_id"), s.get_s("label"), s.get_f("x"), s.get_f("z"),
                               s.get_f("facing_deg"), s.get_f("cam_yaw_deg", s.get_f("facing_deg"))});
    }
    auto trig = [&](const char* name, const char* ret, const std::string& zone, const std::string& label) {
        const Json& t = k[name];
        const Json& r = k[ret];
        if (!t.is_array()) return;
        portals.push_back({zone, label, t[0].f(), t[1].f(), t[2].f(), r[0].f(), r[1].f(), r[2].f()});
    };
    trig("TOMB_EXTERIOR_PORTAL", "TOMB_RETURN_SPAWN", "tomb:sun_tomb", "Sunken Sun Tomb");
    trig("CAVERNS_EXTERIOR_PORTAL", "CAVERNS_RETURN_SPAWN", "tomb:echoing_caverns", "Echoing Caverns");
    trig("OSSUARY_EXTERIOR_PORTAL", "OSSUARY_RETURN_SPAWN", "tomb:the_ossuary", "The Ossuary");
    trig("KEEP_EXTERIOR_PORTAL", "KEEP_RETURN_SPAWN", "tomb:shattered_keep", "Shattered Keep");
    trig("GROTTO_EXTERIOR_PORTAL", "GROTTO_RETURN_SPAWN", "tomb:smugglers_grotto", "Smuggler's Grotto");
    trig("ASTRAL_PORTAL_TRIGGER", "ASTRAL_RETURN_SPAWN", "tomb:astral_realm", "Astral Realm");
    trig("TAVERN_EXTERIOR_PORTAL", "TAVERN_RETURN_SPAWN", "tavern", "Tavern");
    trig("BELL_SHRINE_EXTERIOR_PORTAL", "BELL_SHRINE_RETURN_SPAWN", "bell_shrine", "Bell Shrine");
    trig("CASTLE_EXTERIOR_PORTAL", "CASTLE_RETURN_SPAWN", "castle", "Castle");
    const Json& ex = raw["exit_positions"];
    const Json& lib = k["LIBRARY_EXTERIOR_CENTER"];
    if (lib.is_array()) {
        V3 r = vec3_of(ex["library_exit_pos"]);
        portals.push_back({"library", "Library", lib[0].f(), lib[1].f() - 2.9f, 3.8f, r.x, r.y, r.z});
    }
    const Json& tem = k["TEMPLE_EXTERIOR_CENTER"];
    if (tem.is_array()) {
        V3 r = vec3_of(ex["temple_exit_pos"]);
        portals.push_back({"temple", "Temple", tem[0].f() + 2.6f, tem[1].f(), 3.8f, r.x, r.y, r.z});
    }
    const Json& fo = k["FORTRESS_EXTERIOR_CENTER"];
    if (fo.is_array()) {
        V3 r = vec3_of(ex["fortress_exit_pos"]);
        portals.push_back({"fortress", "Fortress", fo[0].f(), fo[1].f() - 1.2f, 4.0f, r.x, r.y, r.z});
    }
    const Json& ch = k["CHAPEL_EXTERIOR_CENTER"];
    if (ch.is_array()) {
        const Json& r = k["CHAPEL_RETURN_SPAWN"];
        portals.push_back({"tomb:forsaken_chapel", "Forsaken Chapel", ch[0].f() + 2.8f, ch[1].f(), 4.0f, r[0].f(), r[1].f(), r[2].f()});
    }
    rebuild_grid();
    return true;
}

void OverworldWorld::rebuild_grid() {
    circle_grid_.clear();
    box_grid_.clear();
    for (size_t i = 0; i < circles.size(); ++i) {
        auto key = std::make_pair(static_cast<int>(std::floor(circles[i].x / 16.0)), static_cast<int>(std::floor(circles[i].z / 16.0)));
        circle_grid_[key].push_back(static_cast<int>(i));
    }
    for (size_t i = 0; i < boxes.size(); ++i) {
        const BoxCollider& b = boxes[i];
        double reach = std::hypot(b.hx, b.hz) + 1.0;
        int x0 = static_cast<int>(std::floor((b.x - reach) / 16.0)), x1 = static_cast<int>(std::floor((b.x + reach) / 16.0));
        int z0 = static_cast<int>(std::floor((b.z - reach) / 16.0)), z1 = static_cast<int>(std::floor((b.z + reach) / 16.0));
        for (int ix = x0; ix <= x1; ++ix)
            for (int iz = z0; iz <= z1; ++iz) box_grid_[{ix, iz}].push_back(static_cast<int>(i));
    }
}

void OverworldWorld::add_collider(float x, float z, float r) {
    circles.push_back({x, z, r});
    rebuild_grid();
}

void OverworldWorld::remove_collider(float x, float z) {
    for (size_t i = 0; i < circles.size(); ++i)
        if (std::fabs(circles[i].x - x) < 1e-3f && std::fabs(circles[i].z - z) < 1e-3f) {
            circles.erase(circles.begin() + static_cast<long>(i));
            break;
        }
    rebuild_grid();
}

GroundSample OverworldWorld::sample_ground(float x, float z, float) const {
    float ty = terrain.height(x, z), wy = terrain.water(x, z);
    for (const auto& br : bridges) {
        float by;
        if (br.height_at(x, z, by) && by >= ty - 0.15f) return {by, false};
    }
    if (ty < wy - 0.04f) return {std::max(ty, wy - 0.34f), true};
    return {ty, false};
}

void OverworldWorld::resolve(float& x, float& z, float radius, float) const {
    x = clampf(x, -world_bound, world_bound);
    z = clampf(z, -world_bound, world_bound);
    int cx = static_cast<int>(std::floor(x / 16.0)), cz = static_cast<int>(std::floor(z / 16.0));
    for (int ix = cx - 1; ix <= cx + 1; ++ix)
        for (int iz = cz - 1; iz <= cz + 1; ++iz) {
            auto it = circle_grid_.find({ix, iz});
            if (it == circle_grid_.end()) continue;
            for (int idx : it->second) {
                const CircleCollider& c = circles[static_cast<size_t>(idx)];
                double dx = x - c.x, dz = z - c.z, min_d = c.r + radius, d2 = dx * dx + dz * dz;
                if (d2 < min_d * min_d) {
                    double d = d2 > 1e-8 ? std::sqrt(d2) : 1e-4;
                    double push = min_d - d;
                    x = static_cast<float>(x + dx / d * push);
                    z = static_cast<float>(z + dz / d * push);
                }
            }
        }
    auto bt = box_grid_.find({cx, cz});
    if (bt != box_grid_.end())
        for (int pass = 0; pass < 2; ++pass)
            for (int idx : bt->second) boxes[static_cast<size_t>(idx)].push_out(x, z, radius);
}

const Portal* OverworldWorld::portal_at(float x, float z) const {
    for (const auto& p : portals) {
        float dx = x - p.x, dz = z - p.z;
        if (dx * dx + dz * dz <= p.r * p.r) return &p;
    }
    return nullptr;
}

std::string OverworldWorld::biome_at(float x, float z) const {
    int b = terrain.biome(x, z);
    return (b >= 0 && b < static_cast<int>(biome_ids.size())) ? biome_ids[static_cast<size_t>(b)] : "mesa";
}

std::string OverworldWorld::biome_display(const std::string& id) const {
    auto it = biome_names.find(id);
    return it == biome_names.end() ? id : it->second;
}

// ------------------------------------------------------------------ interiors
bool InteriorWorld::load(const std::string& dir, const std::string& nm, std::string* err) {
    name = nm;
    std::vector<char> buf;
    if (!read_file_bytes(dir + "/interior_" + nm + ".bin", buf) || buf.size() < 28 || std::memcmp(buf.data(), "MINT", 4) != 0) {
        if (err) *err = "interior field missing: " + nm;
        return false;
    }
    uint32_t nx, nz, nl;
    std::memcpy(&nx, buf.data() + 4, 4);
    std::memcpy(&nz, buf.data() + 8, 4);
    std::memcpy(&nl, buf.data() + 12, 4);
    std::memcpy(&x0_, buf.data() + 16, 4);
    std::memcpy(&z0_, buf.data() + 20, 4);
    std::memcpy(&step_, buf.data() + 24, 4);
    nx_ = static_cast<int>(nx);
    nz_ = static_cast<int>(nz);
    nl_ = static_cast<int>(nl);
    size_t off = 28;
    levels_.resize(nl);
    std::memcpy(levels_.data(), buf.data() + off, nl * 4);
    off += nl * 4;
    size_t cells = static_cast<size_t>(nl) * nx * nz;
    if (buf.size() < off + cells * 12) return false;
    h_.resize(cells);
    dx_.resize(cells);
    dz_.resize(cells);
    std::memcpy(h_.data(), buf.data() + off, cells * 4);
    off += cells * 4;
    std::memcpy(dx_.data(), buf.data() + off, cells * 4);
    off += cells * 4;
    std::memcpy(dz_.data(), buf.data() + off, cells * 4);
    Json meta = Json::load_file(dir + "/interior_fields.json", err);
    const Json& m = meta[nm];
    for (const auto& c : m["camera_bounds"].items()) {
        if (c.is_array()) cams_.push_back(CamBounds{c[0].f(), c[1].f(), c[2].f(), c[3].f(), c[4].f()});
        else cams_.push_back(std::nullopt);
    }
    const Json& es = m["entry_spawn"];
    entry_spawn = {es[0].f(), 0.f, es[1].f()};
    entry_spawn.y = es[2].f();  // facing stored in y
    exit_x = m["exit_pos"][0].f();
    exit_z = m["exit_pos"][1].f();
    exit_r = m.get_f("exit_radius", 2.2f);
    half_x = m.get_f("half_x", 10.f);
    half_z = m.get_f("half_z", 10.f);
    return true;
}

int InteriorWorld::layer_for(float y) const {
    int best = 0;
    for (int i = 0; i < nl_; ++i)
        if (levels_[static_cast<size_t>(i)] <= y + 0.35f) best = i;
    return best;
}

float InteriorWorld::sample(const std::vector<float>& f, int layer, float x, float z) const {
    float fx = (x - x0_) / step_, fz = (z - z0_) / step_;
    fx = clampf(fx, 0.f, static_cast<float>(nx_ - 1) - 1e-3f);
    fz = clampf(fz, 0.f, static_cast<float>(nz_ - 1) - 1e-3f);
    int ix = static_cast<int>(fx), iz = static_cast<int>(fz);
    float tx = fx - ix, tz = fz - iz;
    size_t base = static_cast<size_t>(layer) * nx_ * nz_;
    auto at = [&](int r, int c) { return f[base + static_cast<size_t>(r) * nx_ + c]; };
    return at(iz, ix) * (1 - tx) * (1 - tz) + at(iz, ix + 1) * tx * (1 - tz) + at(iz + 1, ix) * (1 - tx) * tz +
           at(iz + 1, ix + 1) * tx * tz;
}

GroundSample InteriorWorld::sample_ground(float x, float z, float cur_y) const {
    int l = layer_for(cur_y);
    // ground can step up within the same layer sampling (stairs) - choose the highest reachable layer value
    float g = sample(h_, l, x, z);
    for (int k = l + 1; k < nl_; ++k) {
        float gk = sample(h_, k, x, z);
        if (gk <= cur_y + 0.6f && gk > g) g = gk;
    }
    return {g, false};
}

void InteriorWorld::resolve(float& x, float& z, float, float cur_y) const {
    // Apply the sampled push-out field twice so the result settles (the field is a fixed point outside walls).
    for (int it = 0; it < 2; ++it) {
        int l = layer_for(cur_y);
        float ddx = sample(dx_, l, x, z), ddz = sample(dz_, l, x, z);
        x += ddx;
        z += ddz;
    }
}

std::optional<CamBounds> InteriorWorld::camera_bounds(float, float y, float) const {
    if (cams_.empty()) return CamBounds{-half_x, half_x, -half_z, half_z, 8.f};
    int l = clampi(layer_for(y), 0, static_cast<int>(cams_.size()) - 1);
    if (cams_[static_cast<size_t>(l)]) return cams_[static_cast<size_t>(l)];
    return CamBounds{-half_x, half_x, -half_z, half_z, 8.f};
}

bool InteriorWorld::near_exit(float x, float z) const { return std::hypot(x - exit_x, z - exit_z) <= exit_r; }

// ------------------------------------------------------------------ tomb
static const char* kDirs[4] = {"N", "S", "E", "W"};
static void dir_offset(const std::string& d, int& ox, int& oz) {
    ox = d == "E" ? 1 : d == "W" ? -1 : 0;
    oz = d == "N" ? 1 : d == "S" ? -1 : 0;
}
std::string dir_opposite(const std::string& d) { return d == "N" ? "S" : d == "S" ? "N" : d == "E" ? "W" : "E"; }
float dir_facing_inward(const std::string& d) { return d == "S" ? 0.f : d == "N" ? 180.f : d == "W" ? 90.f : -90.f; }

int TombRoom::door_target(const std::string& dir) const {
    for (const auto& d : doors)
        if (d.first == dir) return d.second;
    return -999;
}
V2 TombRoom::door_world_pos(const std::string& d) const {
    if (d == "N") return {0.f, hz - 0.7f};
    if (d == "S") return {0.f, -hz + 0.7f};
    if (d == "E") return {hx - 0.7f, 0.f};
    return {-hx + 0.7f, 0.f};
}
V3 TombRoom::spawn_for_entry(const std::string& e) const {
    const float inset = 2.15f;
    float f = dir_facing_inward(e);
    if (e == "S") return {0.f, -hz + inset, f};
    if (e == "N") return {0.f, hz - inset, f};
    if (e == "W") return {-hx + inset, 0.f, f};
    return {hx - inset, 0.f, f};
}

static int find_door(const std::vector<std::pair<std::string, int>>& m, const std::string& d) {
    for (const auto& kv : m)
        if (kv.first == d) return kv.second;
    return -999;
}

TombGraph generate_tomb_graph(int num_rooms, uint64_t seed) {
    PyRandom rng(seed);
    int n = std::max(2, num_rooms);
    TombGraph g;
    g.coords.push_back({0, 0});
    std::map<std::pair<int, int>, int> coord_to_id{{{0, 0}, 0}};
    g.doors.assign(static_cast<size_t>(n), {});
    g.doors[0].push_back({"S", OVERWORLD_EXIT_ID});
    const std::pair<int, int> reserved{0, -1};

    for (int rid = 1; rid < n; ++rid) {
        struct Cand { int u; std::string d; int nx, nz; };
        std::vector<Cand> cands;
        std::vector<double> weights;
        for (size_t u = 0; u < g.coords.size(); ++u) {
            if (g.doors[u].size() >= 4) continue;
            for (const char* dc : kDirs) {
                std::string d = dc;
                if (find_door(g.doors[u], d) != -999) continue;
                int ox, oz;
                dir_offset(d, ox, oz);
                int nx = g.coords[u].first + ox, nz = g.coords[u].second + oz;
                if (std::make_pair(nx, nz) == reserved || coord_to_id.count({nx, nz})) continue;
                int adj = 0;
                for (const char* ad : kDirs) {
                    int ax, az;
                    dir_offset(ad, ax, az);
                    if (coord_to_id.count({nx + ax, nz + az})) ++adj;
                }
                double w = adj == 1 ? 3.2 : (adj == 2 ? 1.4 : 0.45);
                if (std::abs(nx) <= 4 && -1 <= nz && nz <= 7) w *= 1.6;
                cands.push_back({static_cast<int>(u), d, nx, nz});
                weights.push_back(w);
            }
        }
        const Cand& c = cands[rng.choices_index(weights)];
        g.coords.push_back({c.nx, c.nz});
        coord_to_id[{c.nx, c.nz}] = rid;
        g.doors[static_cast<size_t>(c.u)].push_back({c.d, rid});
        g.doors[static_cast<size_t>(rid)].push_back({dir_opposite(c.d), c.u});
    }

    struct Pair { int u; std::string d; int v; };
    std::vector<Pair> adj_pairs;
    for (size_t u = 0; u < g.coords.size(); ++u)
        for (const char* dc : {"N", "E"}) {
            std::string d = dc;
            int ox, oz;
            dir_offset(d, ox, oz);
            auto it = coord_to_id.find({g.coords[u].first + ox, g.coords[u].second + oz});
            if (it != coord_to_id.end() && find_door(g.doors[u], d) == -999) adj_pairs.push_back({static_cast<int>(u), d, it->second});
        }
    rng.shuffle(adj_pairs);
    for (const auto& p : adj_pairs) {
        auto& du = g.doors[static_cast<size_t>(p.u)];
        auto& dv = g.doors[static_cast<size_t>(p.v)];
        if (du.size() < 4 && dv.size() < 4 && rng.random() < 0.42) {
            du.push_back({p.d, p.v});
            dv.push_back({dir_opposite(p.d), p.u});
        }
    }

    g.depths.assign(static_cast<size_t>(n), -1);
    g.depths[0] = 0;
    std::vector<int> queue{0};
    for (size_t head = 0; head < queue.size(); ++head) {
        int cur = queue[head];
        for (const auto& kv : g.doors[static_cast<size_t>(cur)])
            if (kv.second >= 0 && g.depths[static_cast<size_t>(kv.second)] == -1) {
                g.depths[static_cast<size_t>(kv.second)] = g.depths[static_cast<size_t>(cur)] + 1;
                queue.push_back(kv.second);
            }
    }
    int best = 1;
    for (int rid = 2; rid < n; ++rid) {
        auto key = [&](int r) { return std::make_pair(g.depths[static_cast<size_t>(r)], -static_cast<int>(g.doors[static_cast<size_t>(r)].size())); };
        if (key(rid) > key(best)) best = rid;
    }
    g.deepest = best;
    return g;
}

std::string tomb_display_name(const std::string& t) {
    if (t == "echoing_caverns") return "Echoing Caverns";
    if (t == "the_ossuary") return "The Ossuary";
    if (t == "shattered_keep") return "Shattered Keep";
    if (t == "smugglers_grotto") return "Smuggler's Grotto";
    if (t == "astral_realm") return "Astral Realm";
    if (t == "forsaken_chapel") return "Forsaken Chapel";
    if (t == "desecrated_fane") return "Desecrated Fane";
    return "Sunken Sun Tomb";
}

TombRoomWorld::TombRoomWorld(const TombRoom& r, const std::string& th) : room(r), theme(th) {
    for (const auto& p : r.pillars) colliders.push_back({p.x, p.z, 0.88f});
    for (const auto& b : r.braziers) colliders.push_back({b.x, b.z, 0.55f});
    for (const auto& o : r.ores) colliders.push_back({o.x, o.z, 0.82f * o.scale});
    if (r.center == "obelisk") colliders.push_back({0, 0, 1.25f});
    else if (r.center == "idol_altar") colliders.push_back({0, 0, 1.10f});
    else if (r.center == "sarcophagus") colliders.push_back({0, 0, 1.35f});
}

void TombRoomWorld::update_tide(float t) {
    if (theme != "smugglers_grotto") {
        tide_level = -0.32f;
        return;
    }
    double phase = t * (2.0 * kPi / 28.0) + room.id * 0.55;
    double u = 0.5 - 0.5 * std::cos(phase);
    tide_level = static_cast<float>(-0.32 + (0.36 - -0.32) * u);
}

GroundSample TombRoomWorld::sample_ground(float x, float z, float) const {
    float fy = 0.f;
    bool water = false;
    if (room.center == "idol_altar") {
        if (std::fabs(x) <= 2.3f && std::fabs(z) <= 2.3f) fy = 0.56f;
        else if (std::fabs(x) <= 3.3f && std::fabs(z) <= 3.3f) fy = 0.28f;
    } else if (room.center == "oasis_pool") {
        if (x * x + z * z <= 2.4f * 2.4f) {
            fy = -0.22f;
            water = true;
        }
    }
    if (theme == "smugglers_grotto" && tide_level > fy + 0.06f) water = true;
    return {fy, water};
}

void TombRoomWorld::resolve(float& x, float& z, float r, float) const {
    x = clampf(x, -room.hx + r + 0.25f, room.hx - r - 0.25f);
    z = clampf(z, -room.hz + r + 0.25f, room.hz - r - 0.25f);
    for (const auto& c : colliders) {
        double dx = x - c.x, dz = z - c.z, min_d = c.r + r, d2 = dx * dx + dz * dz;
        if (d2 < min_d * min_d) {
            double d = d2 > 1e-8 ? std::sqrt(d2) : 1e-4;
            double push = min_d - d;
            x = static_cast<float>(x + dx / d * push);
            z = static_cast<float>(z + dz / d * push);
        }
    }
}

std::optional<CamBounds> TombRoomWorld::camera_bounds(float, float, float) const {
    return CamBounds{-room.hx + 0.65f, room.hx - 0.65f, -room.hz + 0.65f, room.hz - 0.65f, room.ceil - 0.65f};
}

const std::pair<std::string, int>* TombRoomWorld::find_nearby_door(float px, float pz, float trig) const {
    const std::pair<std::string, int>* best = nullptr;
    float best_d2 = trig * trig;
    for (const auto& d : room.doors) {
        V2 w = room.door_world_pos(d.first);
        float d2 = (px - w.x) * (px - w.x) + (pz - w.z) * (pz - w.z);
        if (d2 <= best_d2) {
            best_d2 = d2;
            best = &d;
        }
    }
    return best;
}

bool TombRoomWorld::near_return_portal(float px, float pz, float trig) const {
    if (!room.portal) return false;
    float dx = px - room.portal->x, dz = pz - room.portal->z;
    return dx * dx + dz * dz <= trig * trig;
}

}  // namespace mesa
