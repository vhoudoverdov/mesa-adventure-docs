// Ursina-unit 2D drawing layer (see ugui.hpp).
#include "ugui.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "../core/json.hpp"
#include "rlgl.h"

namespace mesa::ug {
namespace {

std::string g_font_path;
std::map<int, Font> g_fonts;  // pixel size -> font atlas (crisp text at every Ursina scale)
std::unordered_map<std::string, std::vector<Shape>> g_icons, g_tabs;
float g_w = 1600, g_h = 900;

const std::vector<int>& codepoints() {
    static std::vector<int> cps = [] {
        std::vector<int> v;
        for (int c = 32; c < 127; ++c) v.push_back(c);
        for (int c : {0xB7, 0xD7, 0x2014, 0x2013, 0x2022, 0x2026, 0xB0, 0x2192, 0x2190, 0x25B2, 0x25BC, 0xE9, 0xE8, 0xF1, 0xFC})
            v.push_back(c);
        return v;
    }();
    return cps;
}

Font& font_px(int px) {
    px = std::clamp(px, 6, 160);
    auto it = g_fonts.find(px);
    if (it != g_fonts.end()) return it->second;
    SetTraceLogLevel(LOG_ERROR);  // VeraMono lacks a few requested glyphs (they fall back to '?'); don't spam the log
    Font f = g_font_path.empty() ? GetFontDefault()
                                 : LoadFontEx(g_font_path.c_str(), px, const_cast<int*>(codepoints().data()),
                                              static_cast<int>(codepoints().size()));
    SetTraceLogLevel(LOG_WARNING);
    if (f.texture.id == 0) f = GetFontDefault();
    else SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    return g_fonts.emplace(px, f).first->second;
}

std::vector<Shape> parse_shapes(const Json& arr) {
    std::vector<Shape> out;
    out.reserve(arr.size());
    for (const auto& s : arr.items()) {
        Shape sh;
        sh.kind = s[0].i();
        sh.a = s[1].f();
        sh.b = s[2].f();
        sh.c = s[3].f();
        sh.d = s[4].f();
        sh.tx = s[5].f();
        sh.ty = s[6].f();
        auto ch = [&](int i) { return static_cast<unsigned char>(std::clamp(static_cast<int>(s[i].f() * 255.f + 0.5f), 0, 255)); };
        sh.col = {ch(7), ch(8), ch(9), ch(10)};
        out.push_back(sh);
    }
    return out;
}

inline void vtx(float ux, float uy) { rlVertex2f(sx(ux), sy(uy)); }

void draw_shapes(const std::vector<Shape>& shapes, float cx, float cy, float scale, unsigned char alpha) {
    rlDisableBackfaceCulling();
    for (const auto& s : shapes) {
        auto map = [&](float x, float y, float& ox, float& oy) {
            ox = cx + (s.a * x + s.c * y + s.tx) * scale;
            oy = cy + (s.b * x + s.d * y + s.ty) * scale;
        };
        unsigned char a = static_cast<unsigned char>(s.col.a * alpha / 255);
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_TRIANGLES);
        rlColor4ub(s.col.r, s.col.g, s.col.b, a);
        if (s.kind == 0) {
            float p[4][2];
            const float u[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
            for (int k = 0; k < 4; ++k) map(u[k][0], u[k][1], p[k][0], p[k][1]);
            vtx(p[0][0], p[0][1]);
            vtx(p[1][0], p[1][1]);
            vtx(p[2][0], p[2][1]);
            vtx(p[0][0], p[0][1]);
            vtx(p[2][0], p[2][1]);
            vtx(p[3][0], p[3][1]);
        } else {
            constexpr int N = 24;
            float ox, oy;
            map(0, 0, ox, oy);
            for (int k = 0; k < N; ++k) {
                float a0 = static_cast<float>(k) / N * 6.2831853f, a1 = static_cast<float>(k + 1) / N * 6.2831853f;
                float x0, y0, x1, y1;
                map(0.5f * std::cos(a0), 0.5f * std::sin(a0), x0, y0);
                map(0.5f * std::cos(a1), 0.5f * std::sin(a1), x1, y1);
                vtx(ox, oy);
                vtx(x0, y0);
                vtx(x1, y1);
            }
        }
        rlEnd();
    }
    rlDrawRenderBatchActive();  // culling state is read at flush time, so draw these triangles before re-enabling it
    rlEnableBackfaceCulling();
}

}  // namespace

bool init(const std::string& ui_dir) {
    g_font_path = ui_dir + "/VeraMono.ttf";
    if (!FileExists(g_font_path.c_str())) g_font_path.clear();
    std::string err;
    Json j = Json::load_file(ui_dir + "/ui_shapes.json", &err);
    if (j.is_object()) {
        for (const auto& [k, v] : j["icons"].entries()) g_icons[k] = parse_shapes(v);
        for (const auto& [k, v] : j["tabs"].entries()) g_tabs[k] = parse_shapes(v);
    }
    begin_frame();
    return !g_font_path.empty() && !g_icons.empty();
}

void shutdown() {
    for (auto& [px, f] : g_fonts)
        if (f.texture.id != GetFontDefault().texture.id) UnloadFont(f);
    g_fonts.clear();
}

void begin_frame() {
    g_w = static_cast<float>(GetScreenWidth());
    g_h = static_cast<float>(std::max(1, GetScreenHeight()));
}

float aspect() { return g_w / g_h; }
float sx(float ux) { return g_w * 0.5f + ux * g_h; }
float sy(float uy) { return g_h * 0.5f - uy * g_h; }
float upx(float u) { return u * g_h; }
float mouse_x() { return (static_cast<float>(GetMouseX()) - g_w * 0.5f) / g_h; }
float mouse_y() { return (g_h * 0.5f - static_cast<float>(GetMouseY())) / g_h; }
bool mouse_in(float cx, float cy, float w, float h) { return std::fabs(mouse_x() - cx) <= w * 0.5f && std::fabs(mouse_y() - cy) <= h * 0.5f; }

void quad(float cx, float cy, float w, float h, Rgba c, float rot) {
    if (rot == 0.f) {
        DrawRectangleRec({sx(cx - w * 0.5f), sy(cy + h * 0.5f), upx(w), upx(h)}, {c.r, c.g, c.b, c.a});
        return;
    }
    DrawRectanglePro({sx(cx), sy(cy), upx(w), upx(h)}, {upx(w) * 0.5f, upx(h) * 0.5f}, rot, {c.r, c.g, c.b, c.a});
}

void circle(float cx, float cy, float w, float h, Rgba c) {
    DrawEllipse(static_cast<int>(sx(cx)), static_cast<int>(sy(cy)), upx(w) * 0.5f, upx(h) * 0.5f, {c.r, c.g, c.b, c.a});
}

void tri_mesh(const float* xy, int n_tris, float cx, float cy, float scale, float rot, Rgba c) {
    float r = -rot * 0.017453293f, cr = std::cos(r), sr = std::sin(r);
    rlDisableBackfaceCulling();
    rlSetTexture(rlGetTextureIdDefault());  // else the batch samples the last bound texture (the font atlas)
    rlBegin(RL_TRIANGLES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    for (int i = 0; i < n_tris * 3; ++i) {
        float x = xy[i * 2] * scale, y = xy[i * 2 + 1] * scale;
        vtx(cx + x * cr - y * sr, cy + x * sr + y * cr);
    }
    rlEnd();
    rlSetTexture(0);
    rlDrawRenderBatchActive();  // culling state is read at flush time, so draw these triangles before re-enabling it
    rlEnableBackfaceCulling();
}

void arrow(float cx, float cy, float size, float rot, Rgba c) {
    // verts: tip (0, .56), right wing (.40, -.44), notch (0, -.20), left wing (-.40, -.44); tris 0-1-2, 0-2-3
    static const float xy[] = {0.f, 0.56f, 0.40f, -0.44f, 0.f, -0.20f, 0.f, 0.56f, 0.f, -0.20f, -0.40f, -0.44f};
    tri_mesh(xy, 2, cx, cy, size, rot, c);
}

float line_height(float scale) { return 0.025f * scale; }
// Ursina's text scale is the font's em (0.025 * scale screen heights, measured from the original's screenshots), but
// raylib/stb size a font by ascent - descent; VeraMono's (1901 + 483) / 2048 = 1.164 em.
constexpr float kEmToPx = 1.164f;

static std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : s) {
        if (ch == '\n') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += ch;
        }
    }
    out.push_back(cur);
    return out;
}

// VeraMono is monospaced: every glyph advances 1233/2048 em. raylib stores per-glyph advances as whole pixels, which
// at UI sizes (~20 px) loses up to 8% per character, so lines are laid out here with the exact fractional advance.
constexpr float kAdvanceEm = 1233.f / 2048.f;

static int utf8_count(const std::string& s) {
    int n = 0;
    for (unsigned char ch : s)
        if ((ch & 0xC0) != 0x80) ++n;
    return n;
}

float text_width(const std::string& s, float scale) {
    float em = upx(line_height(scale));
    int w = 0;
    for (const auto& ln : split_lines(s)) w = std::max(w, utf8_count(ln));
    return w * em * kAdvanceEm / g_h;
}

float text(const std::string& s, float x, float y, float scale, Rgba c, float ox, float oy) {
    if (s.empty() || c.a == 0) return 0.f;
    float em = upx(line_height(scale));  // Ursina: em = line spacing = 0.025 * scale screen heights
    float size = em * kEmToPx;           // raylib font size (ascent - descent)
    int px = std::max(1, static_cast<int>(std::lround(size)));
    Font& f = font_px(px);
    float k = size / std::max(1, f.baseSize), adv = em * kAdvanceEm;
    auto lines = split_lines(s);
    // Cap metrics of this atlas: top of 'H' below the glyph box top, and its height.
    int gi = GetGlyphIndex(f, 'H');
    float cap_off = static_cast<float>(f.glyphs[gi].offsetY) * k;
    float cap_h = f.recs[gi].height * k;
    float block_h = static_cast<float>(lines.size() - 1) * em + cap_h;
    float block_w = 0;
    for (const auto& ln : lines) block_w = std::max(block_w, utf8_count(ln) * adv);
    // Ursina origin: oy = +0.5 anchors the top, 0 the middle, -0.5 the bottom (cap top .. last baseline).
    float top = sy(y) - (0.5f - oy) * block_h;
    float left0 = sx(x) - (ox + 0.5f) * block_w;
    Color col{c.r, c.g, c.b, c.a};
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& ln = lines[i];
        float lw = utf8_count(ln) * adv;
        float left = left0 + (ox + 0.5f) * (block_w - lw);  // per-line alignment like Ursina's text origin
        float py = std::round(top + static_cast<float>(i) * em - cap_off);
        const char* p = ln.c_str();
        int n = 0;
        while (*p) {
            int bytes = 0;
            int cp = GetCodepointNext(p, &bytes);
            if (bytes <= 0) break;
            if (cp != ' ') DrawTextCodepoint(f, cp, {std::round(left + n * adv), py}, size, col);
            ++n;
            p += bytes;
        }
    }
    return block_w / g_h;
}

bool has_icon(const std::string& key) { return g_icons.count(key) > 0; }

void icon(const std::string& key, float cx, float cy, float scale, unsigned char alpha) {
    auto it = g_icons.find(key);
    if (it == g_icons.end()) {
        // unknown variant -> base key, else a neutral gem
        auto at = key.find('@');
        if (at != std::string::npos) it = g_icons.find(key.substr(0, at));
        if (it == g_icons.end()) {
            quad(cx, cy, 0.03f * scale, 0.03f * scale, rgba(190, 200, 214, alpha), 45.f);
            return;
        }
    }
    draw_shapes(it->second, cx, cy, scale, alpha);
}

void tab_icon(const std::string& tab, float cx, float cy) {
    auto it = g_tabs.find(tab);
    if (it != g_tabs.end()) draw_shapes(it->second, cx, cy, 1.f, 255);
}

void padlock(float cx, float cy, bool locked, float s) {
    quad(cx, cy, s, s, locked ? rgba(28, 36, 52, 232) : rgba(132, 90, 26, 246));
    Rgba col = locked ? rgb(174, 188, 210) : rgb(255, 234, 146);
    quad(cx, cy - s * 0.14f, s * 0.54f, s * 0.42f, col);                    // body
    quad(cx, cy - s * 0.14f, s * 0.11f, s * 0.15f, rgb(24, 30, 44));         // keyhole
    float shx = locked ? 0.f : s * 0.10f, shy = locked ? s * 0.15f : s * 0.22f;
    float sw = s * 0.36f, th = s * 0.085f, leg_h = s * 0.24f;
    quad(cx + shx, cy + shy + leg_h * 0.5f, sw, th, col);                    // top
    quad(cx + shx - sw * 0.5f + th * 0.5f, cy + shy, th, leg_h, col);        // left leg
    float rh = locked ? leg_h : leg_h * 0.52f, ry = locked ? 0.f : leg_h * 0.24f;
    quad(cx + shx + sw * 0.5f - th * 0.5f, cy + shy + ry, th, rh, col);      // right leg
}

void close_x(float cx, float cy, float s) {
    bool hov = mouse_in(cx, cy, s * 1.16f, s * 1.16f);
    quad(cx, cy, s, s, hov ? rgba(132, 42, 42, 240) : rgba(28, 36, 52, 232));
    Rgba col = hov ? rgb(255, 236, 230) : rgb(174, 188, 210);
    quad(cx, cy, s * 0.62f, s * 0.10f, col, 45.f);
    quad(cx, cy, s * 0.62f, s * 0.10f, col, -45.f);
}

std::vector<std::string> wrap_words(const std::string& s, size_t width, const std::string& indent) {
    // Python textwrap.wrap(width, subsequent_indent, break_long_words=True)
    std::vector<std::string> out;
    std::istringstream is(s);
    std::string word, cur;
    bool first = true;
    auto flush = [&]() {
        out.push_back(cur);
        cur = indent;
        first = false;
    };
    while (is >> word) {
        size_t lim = width;
        std::string base = first ? "" : indent;
        if (cur.empty() || cur == base) {
            cur = base;
            while (cur.size() + word.size() > lim) {
                size_t take = lim - cur.size();
                if (take == 0) break;
                cur += word.substr(0, take);
                word = word.substr(take);
                flush();
            }
            cur += word;
        } else if (cur.size() + 1 + word.size() <= lim) {
            cur += " " + word;
        } else {
            flush();
            cur += word;
            if (cur.size() > lim) {
                std::string w2 = word;
                cur = indent;
                while (cur.size() + w2.size() > lim) {
                    size_t take = lim - cur.size();
                    cur += w2.substr(0, take);
                    w2 = w2.substr(take);
                    flush();
                }
                cur += w2;
            }
        }
    }
    if (!cur.empty() && cur != indent) out.push_back(cur);
    if (out.empty()) out.push_back(s);
    return out;
}

}  // namespace mesa::ug
