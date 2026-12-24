#include "nexus/editor/viewport_picker.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace nexus {

Ray ViewportPicker::screenToRay(float px, float py, int viewportWidth, int viewportHeight, const Camera& camera) {
    const float w = static_cast<float>(std::max(1, viewportWidth));
    const float h = static_cast<float>(std::max(1, viewportHeight));
    const float aspect = w / h;

    // Normalized device coordinates [-1, 1]
    const float ndcX = (2.0f * px) / w - 1.0f;
    const float ndcY = 1.0f - (2.0f * py) / h;

    const float tanHalfFov = std::tan(camera.fovRadians * 0.5f);
    const Vec3 fwd = camera.forward().normalized();
    const Vec3 rgt = camera.right().normalized();
    const Vec3 up  = camera.up().normalized();

    const float rx = ndcX * aspect * tanHalfFov;
    const float ry = ndcY * tanHalfFov;

    Ray ray{};
    ray.origin = camera.position;
    ray.direction = (fwd + rgt * rx + up * ry).normalized();
    return ray;
}

bool ViewportPicker::rayIntersectsSphere(const Ray& ray, const Vec3& center, float radius, float& outDistance) {
    const Vec3 oc = ray.origin - center;
    const float b = oc.dot(ray.direction);
    const float c = oc.dot(oc) - radius * radius;
    const float disc = b * b - c;
    if (disc < 0.0f) return false;
    const float sqrtD = std::sqrt(disc);
    float t = -b - sqrtD;
    if (t < 0.0f) t = -b + sqrtD;
    if (t < 0.0f) return false;
    outDistance = t;
    return true;
}

PickResult ViewportPicker::pickEntity(const Ray& ray, const Scene& scene) {
    PickResult best{};
    float bestDist = std::numeric_limits<float>::max();

    for (const auto& e : scene.entities()) {
        if (!e.active) continue;
        float radius = 0.85f;
        if (e.collider == ColliderType::Sphere) {
            radius = std::max(0.35f, e.worldRadius());
        } else {
            const Vec3 ext = e.worldHalfExtents();
            radius = std::max({0.45f, ext.x, ext.y, ext.z}) * 1.15f;
        }

        float dist = 0.0f;
        if (rayIntersectsSphere(ray, e.transform.position, radius, dist) && dist < bestDist) {
            bestDist = dist;
            best.entityId = e.id;
            best.distance = dist;
        }
    }
    return best;
}

} // namespace nexus
