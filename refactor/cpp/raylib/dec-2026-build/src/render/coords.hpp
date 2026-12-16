// Ursina (left-handed, +z forward) -> raylib/OpenGL (right-handed) adapter, plus a tiny column-vector
// Mat4 that mirrors tools/mesa_shim.local_matrix exactly: M = T(px,py,-pz) * Ry(-ry) * Rx(-rx) * Rz(rz) * S.
#pragma once
#include <cmath>

#include "raylib.h"

namespace mesa {

inline Vector3 to_rl(float x, float y, float z) { return {x, y, -z}; }

struct Mat4 {
    float m[16];  // column-major: m[col*4 + row]
    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.f;
        return r;
    }
    float& at(int row, int col) { return m[col * 4 + row]; }
    float at(int row, int col) const { return m[col * 4 + row]; }
    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for (int c = 0; c < 4; ++c)
            for (int rr = 0; rr < 4; ++rr) {
                float s = 0;
                for (int k = 0; k < 4; ++k) s += at(rr, k) * b.at(k, c);
                r.at(rr, c) = s;
            }
        return r;
    }
    Vector3 transform(Vector3 v) const {
        return {at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z + at(0, 3),
                at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z + at(1, 3),
                at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z + at(2, 3)};
    }
    // 3x4 row-major affine (as exported by bake_art.py 'offset')
    static Mat4 from_3x4(const float* a) {
        Mat4 r = identity();
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 4; ++col) r.at(row, col) = a[row * 4 + col];
        return r;
    }
    Matrix to_rl() const {
        Matrix r;
        r.m0 = at(0, 0); r.m4 = at(0, 1); r.m8 = at(0, 2); r.m12 = at(0, 3);
        r.m1 = at(1, 0); r.m5 = at(1, 1); r.m9 = at(1, 2); r.m13 = at(1, 3);
        r.m2 = at(2, 0); r.m6 = at(2, 1); r.m10 = at(2, 2); r.m14 = at(2, 3);
        r.m3 = at(3, 0); r.m7 = at(3, 1); r.m11 = at(3, 2); r.m15 = at(3, 3);
        return r;
    }
};

// Ursina local transform (position, euler degrees, scale) as a GL-space matrix.
inline Mat4 ursina_local(float px, float py, float pz, float rx, float ry, float rz, float sx, float sy, float sz) {
    const float d = 3.14159265358979f / 180.f;
    float ax = -rx * d, ay = -ry * d, az = rz * d;
    float cx = std::cos(ax), sxr = std::sin(ax), cy = std::cos(ay), syr = std::sin(ay), cz = std::cos(az), szr = std::sin(az);
    // R = Ry * Rx * Rz
    float Rz[3][3] = {{cz, -szr, 0}, {szr, cz, 0}, {0, 0, 1}};
    float Rx[3][3] = {{1, 0, 0}, {0, cx, -sxr}, {0, sxr, cx}};
    float Ry[3][3] = {{cy, 0, syr}, {0, 1, 0}, {-syr, 0, cy}};
    float A[3][3], R[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            A[i][j] = 0;
            for (int k = 0; k < 3; ++k) A[i][j] += Ry[i][k] * Rx[k][j];
        }
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            R[i][j] = 0;
            for (int k = 0; k < 3; ++k) R[i][j] += A[i][k] * Rz[k][j];
        }
    Mat4 M = Mat4::identity();
    float s[3] = {sx, sy, sz};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) M.at(i, j) = R[i][j] * s[j];
    M.at(0, 3) = px;
    M.at(1, 3) = py;
    M.at(2, 3) = -pz;
    return M;
}

}  // namespace mesa
