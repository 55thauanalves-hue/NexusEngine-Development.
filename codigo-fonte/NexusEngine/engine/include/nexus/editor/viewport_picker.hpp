#pragma once
#include "nexus/math/vec3.hpp"
#include "nexus/physics/physics.hpp"
#include "nexus/render/camera.hpp"
#include "nexus/scene/scene.hpp"

namespace nexus {

struct PickResult {
    int entityId{-1};
    float distance{0.0f};
    bool hit() const { return entityId >= 0; }
};

// Real 3D viewport object picking using camera basis vectors and ray-vs-sphere intersection.
// Reuses nexus::Ray from physics.hpp.
class ViewportPicker {
public:
    static Ray screenToRay(float px, float py, int viewportWidth, int viewportHeight, const Camera& camera);
    static bool rayIntersectsSphere(const Ray& ray, const Vec3& center, float radius, float& outDistance);
    static PickResult pickEntity(const Ray& ray, const Scene& scene);
};

} // namespace nexus
