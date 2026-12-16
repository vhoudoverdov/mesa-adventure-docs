// Small engine-free math helpers shared by the core (Ursina/Python semantics where they differ from C++).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace mesa {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDeg2Rad = kPi / 180.0f;
constexpr float kRad2Deg = 180.0f / kPi;

struct V2 {
    float x = 0, z = 0;
};
struct V3 {
    float x = 0, y = 0, z = 0;
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline int clampi(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float hypot2(float x, float z) { return std::sqrt(x * x + z * z); }

// Python's round(): round-half-to-even.
inline double pyround(double v) { return std::nearbyint(v); }
inline int pyround_i(double v) { return static_cast<int>(std::nearbyint(v)); }
// Python floor division / modulo for ints and floats.
inline int64_t floordiv(int64_t a, int64_t b) {
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}
inline double pymod(double a, double b) {
    double m = std::fmod(a, b);
    if (m != 0 && ((m < 0) != (b < 0))) m += b;
    return m;
}
// ((a + 180) % 360) - 180
inline float wrap_deg(float a) { return static_cast<float>(pymod(a + 180.0, 360.0) - 180.0); }
inline float smoothstep01(float t) {
    t = clampf(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
// Ursina yaw convention: facing_deg = atan2(dx, dz) in degrees (0 = +z forward).
inline float yaw_to(float dx, float dz) { return std::atan2(dx, dz) * kRad2Deg; }

std::string lower(std::string s);
std::string trim(const std::string& s);
std::string title_case(const std::string& s);
std::string fmt(const char* f, ...);

}  // namespace mesa
