#pragma once
#include "nexus/math/vec3.hpp"
#include "nexus/math/mat4.hpp"
#include <cmath>

namespace nexus {

struct Quat {
    float x{0.0f}, y{0.0f}, z{0.0f}, w{1.0f};

    static Quat identity() { return {0.0f, 0.0f, 0.0f, 1.0f}; }

    static Quat fromAxisAngle(const Vec3& axis, float radians) {
        const Vec3 n = axis.normalized();
        const float half = radians * 0.5f;
        const float s = std::sin(half);
        return {n.x * s, n.y * s, n.z * s, std::cos(half)};
    }

    static Quat fromEuler(const Vec3& euler) {
        // XYZ intrinsic / yaw-pitch-roll conversion
        const float cx = std::cos(euler.x * 0.5f);
        const float sx = std::sin(euler.x * 0.5f);
        const float cy = std::cos(euler.y * 0.5f);
        const float sy = std::sin(euler.y * 0.5f);
        const float cz = std::cos(euler.z * 0.5f);
        const float sz = std::sin(euler.z * 0.5f);
        return {
            sx * cy * cz - cx * sy * sz,
            cx * sy * cz + sx * cy * sz,
            cx * cy * sz - sx * sy * cz,
            cx * cy * cz + sx * sy * sz
        };
    }

    Quat normalized() const {
        const float len = std::sqrt(x * x + y * y + z * z + w * w);
        if (len <= 1e-6f) return identity();
        return {x / len, y / len, z / len, w / len};
    }

    Quat operator*(const Quat& r) const {
        return {
            w * r.x + x * r.w + y * r.z - z * r.y,
            w * r.y - x * r.z + y * r.w + z * r.x,
            w * r.z + x * r.y - y * r.x + z * r.w,
            w * r.w - x * r.x - y * r.y - z * r.z
        };
    }

    Mat4 toMat4() const {
        const Quat q = normalized();
        const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;

        Mat4 m = Mat4::identity();
        m.at(0, 0) = 1.0f - 2.0f * (yy + zz);
        m.at(0, 1) = 2.0f * (xy + wz);
        m.at(0, 2) = 2.0f * (xz - wy);

        m.at(1, 0) = 2.0f * (xy - wz);
        m.at(1, 1) = 1.0f - 2.0f * (xx + zz);
        m.at(1, 2) = 2.0f * (yz + wx);

        m.at(2, 0) = 2.0f * (xz + wy);
        m.at(2, 1) = 2.0f * (yz - wx);
        m.at(2, 2) = 1.0f - 2.0f * (xx + yy);
        return m;
    }
};

} // namespace nexus
