#pragma once
#include "nexus/math/vec3.hpp"
#include <array>
#include <cmath>

namespace nexus {

// Column-major 4x4 matrix compatible with Vulkan/GLSL shaders.
struct Mat4 {
    std::array<float, 16> m{};

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    float& at(int col, int row) { return m[static_cast<std::size_t>(col * 4 + row)]; }
    float at(int col, int row) const { return m[static_cast<std::size_t>(col * 4 + row)]; }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    sum += at(k, row) * b.at(col, k);
                }
                r.at(col, row) = sum;
            }
        }
        return r;
    }

    Vec3 transformPoint(const Vec3& p) const {
        const float x = at(0, 0) * p.x + at(1, 0) * p.y + at(2, 0) * p.z + at(3, 0);
        const float y = at(0, 1) * p.x + at(1, 1) * p.y + at(2, 1) * p.z + at(3, 1);
        const float z = at(0, 2) * p.x + at(1, 2) * p.y + at(2, 2) * p.z + at(3, 2);
        const float w = at(0, 3) * p.x + at(1, 3) * p.y + at(2, 3) * p.z + at(3, 3);
        if (std::abs(w) > 1e-6f) {
            return {x / w, y / w, z / w};
        }
        return {x, y, z};
    }

    Vec3 transformDirection(const Vec3& d) const {
        return {
            at(0, 0) * d.x + at(1, 0) * d.y + at(2, 0) * d.z,
            at(0, 1) * d.x + at(1, 1) * d.y + at(2, 1) * d.z,
            at(0, 2) * d.x + at(1, 2) * d.y + at(2, 2) * d.z
        };
    }

    static Mat4 translate(const Vec3& t) {
        Mat4 r = identity();
        r.at(3, 0) = t.x;
        r.at(3, 1) = t.y;
        r.at(3, 2) = t.z;
        return r;
    }

    static Mat4 scale(const Vec3& s) {
        Mat4 r{};
        r.at(0, 0) = s.x;
        r.at(1, 1) = s.y;
        r.at(2, 2) = s.z;
        r.at(3, 3) = 1.0f;
        return r;
    }

    static Mat4 rotateX(float radians) {
        Mat4 r = identity();
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        r.at(1, 1) = c;  r.at(2, 1) = -s;
        r.at(1, 2) = s;  r.at(2, 2) = c;
        return r;
    }

    static Mat4 rotateY(float radians) {
        Mat4 r = identity();
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        r.at(0, 0) = c;  r.at(2, 0) = s;
        r.at(0, 2) = -s; r.at(2, 2) = c;
        return r;
    }

    static Mat4 rotateZ(float radians) {
        Mat4 r = identity();
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        r.at(0, 0) = c;  r.at(1, 0) = -s;
        r.at(0, 1) = s;  r.at(1, 1) = c;
        return r;
    }

    // Vulkan-compatible right-handed lookAt view matrix.
    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
        const Vec3 f = (target - eye).normalized();
        const Vec3 s = f.cross(up).normalized();
        const Vec3 u = s.cross(f);

        Mat4 r = identity();
        r.at(0, 0) = s.x; r.at(1, 0) = s.y; r.at(2, 0) = s.z;
        r.at(0, 1) = u.x; r.at(1, 1) = u.y; r.at(2, 1) = u.z;
        r.at(0, 2) = -f.x; r.at(1, 2) = -f.y; r.at(2, 2) = -f.z;
        r.at(3, 0) = -s.dot(eye);
        r.at(3, 1) = -u.dot(eye);
        r.at(3, 2) = f.dot(eye);
        return r;
    }

    // Perspective projection (0..1 depth range, Vulkan clip space).
    static Mat4 perspective(float fovRadians, float aspect, float nearZ, float farZ) {
        const float f = 1.0f / std::tan(fovRadians * 0.5f);
        Mat4 r{};
        r.at(0, 0) = f / (aspect > 1e-6f ? aspect : 1.0f);
        r.at(1, 1) = f;
        r.at(2, 2) = farZ / (nearZ - farZ);
        r.at(2, 3) = -1.0f;
        r.at(3, 2) = (farZ * nearZ) / (nearZ - farZ);
        return r;
    }
};

} // namespace nexus
