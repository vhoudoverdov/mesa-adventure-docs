// Ursina-unit immediate-mode 2D drawing for raylib, so the original game's UI can be transcribed literally.
//
// Coordinates are Ursina `camera.ui` units: (0, 0) is the screen centre, +y is up, the screen is exactly 1.0 tall
// and `aspect` wide. Quads are centred on their position with (w, h) extents, like `Entity(model="quad")`.
// Text uses the same font as the original (Bitstream VeraMono) at `0.025 * scale` screen heights per line, and
// honours Ursina's `origin` convention: (-0.5, 0.5) = top-left anchor (the default), (0, 0) = centred, etc.
// Item / tab icons are drawn from shapes baked out of the original Python builders (tools/bake_ui.py).
#pragma once
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "raylib.h"

namespace mesa::ug {

struct Rgba {
    unsigned char r = 255, g = 255, b = 255, a = 255;
};
inline Rgba rgb(int r, int g, int b) { return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b), 255}; }
inline Rgba rgba(int r, int g, int b, int a) {
    return {static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b), static_cast<unsigned char>(a)};
}

struct Shape {  // baked icon primitive (see tools/bake_ui.py)
    int kind = 0;   // 0 quad, 1 circle
    float a, b, c, d, tx, ty;
    Rgba col;
};

bool init(const std::string& ui_dir);  // font + ui_shapes.json
void shutdown();
void begin_frame();  // refresh screen size / mouse

float aspect();
float sx(float ux);  // Ursina x -> screen px
float sy(float uy);  // Ursina y -> screen px
float upx(float u);  // Ursina length -> px
float mouse_x();
float mouse_y();
bool mouse_in(float cx, float cy, float w, float h);  // centred rect hit-test

void quad(float cx, float cy, float w, float h, Rgba c, float rot_z_deg = 0.f);
void circle(float cx, float cy, float w, float h, Rgba c);
void tri_mesh(const float* xy, int n_tris, float cx, float cy, float scale, float rot_z_deg, Rgba c);
void arrow(float cx, float cy, float size, float rot_z_deg, Rgba c);  // map_ui._create_arrow_mesh

// Text: returns the drawn width (Ursina units). `origin` follows Ursina (-0.5..0.5 per axis, beyond is allowed).
float text(const std::string& s, float x, float y, float scale, Rgba c, float ox = -0.5f, float oy = 0.5f);
float text_width(const std::string& s, float scale);
float line_height(float scale);

// Baked icons
bool has_icon(const std::string& key);
void icon(const std::string& icon_key, float cx, float cy, float scale = 1.f, unsigned char alpha = 255);
void tab_icon(const std::string& tab, float cx, float cy);

// Shared widgets from ui/padlock_widget.py
void padlock(float cx, float cy, bool locked, float size = 0.026f);
void close_x(float cx, float cy, float size = 0.026f);

std::vector<std::string> wrap_words(const std::string& s, size_t width, const std::string& subsequent_indent = "");

}  // namespace mesa::ug
