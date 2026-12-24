#pragma once
#include "nexus/math/mat4.hpp"
#include "nexus/math/vec3.hpp"
#include "nexus/render/lighting.hpp"
#include <array>
#include <cmath>

namespace nexus {

struct Plane {
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float d{0.0f};

    void normalize() {
        const float len = normal.length();
        if (len > 1e-6f) {
            normal = normal * (1.0f / len);
            d /= len;
        }
    }

    float distanceTo(const Vec3& p) const {
        return normal.dot(p) + d;
    }
};

class Frustum {
public:
    static Frustum fromViewProjection(const Mat4& vp) {
        Frustum f;
        auto row = [&](int r) {
            return std::array<float, 4>{vp.at(0, r), vp.at(1, r), vp.at(2, r), vp.at(3, r)};
        };
        const auto r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        auto make = [](const std::array<float, 4>& a, const std::array<float, 4>& b, float s) {
            Plane p;
            p.normal = {a[0] + s * b[0], a[1] + s * b[1], a[2] + s * b[2]};
            p.d = a[3] + s * b[3];
            p.normalize();
            return p;
        };
        f.planes_[0] = make(r3, r0,  1.0f); // Left
        f.planes_[1] = make(r3, r0, -1.0f); // Right
        f.planes_[2] = make(r3, r1,  1.0f); // Bottom
        f.planes_[3] = make(r3, r1, -1.0f); // Top
        f.planes_[4] = make(r2, {0,0,0,0}, 1.0f); // Near (0..1 Vulkan depth)
        f.planes_[5] = make(r3, r2, -1.0f); // Far
        return f;
    }

    bool intersectsSphere(const Vec3& center, float radius) const {
        for (const auto& p : planes_) {
            if (p.distanceTo(center) < -radius) return false;
        }
        return true;
    }

private:
    std::array<Plane, 6> planes_{};
};

// Distance-based LOD selector scaled by device quality preset.
inline int selectLOD(float distanceToCamera, QualityPreset preset) {
    float scale = 1.0f;
    if (preset == QualityPreset::Low) scale = 0.6f;
    else if (preset == QualityPreset::Medium) scale = 1.0f;
    else if (preset == QualityPreset::High) scale = 1.5f;
    else scale = 2.0f;

    if (distanceToCamera < 15.0f * scale) return 0; // High detail
    if (distanceToCamera < 35.0f * scale) return 1; // Medium detail
    return 2;                                        // Low detail / impostor
}

} // namespace nexus
