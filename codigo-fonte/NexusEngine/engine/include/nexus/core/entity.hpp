#pragma once
#include "nexus/math/vec3.hpp"
#include "nexus/math/mat4.hpp"
#include "nexus/math/quat.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace nexus {

enum class ColliderType {
    Box = 0,
    Sphere = 1,
    Capsule = 2
};

struct Transform {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotation{0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    Mat4 toMatrix() const {
        return Mat4::translate(position) * Quat::fromEuler(rotation).toMat4() * Mat4::scale(scale);
    }
};

struct MaterialRef {
    Vec3 albedo{0.78f, 0.78f, 0.80f};
    float metallic{0.0f};
    float roughness{0.65f};
    float ao{1.0f};
    Vec3 emissive{0.0f, 0.0f, 0.0f};
};

struct Entity {
    int id{0};
    std::string name{"Entity"};
    std::string tag{"default"};
    bool active{true};
    Transform transform{};

    // Physics / rigid body properties
    ColliderType collider{ColliderType::Box};
    Vec3 velocity{0.0f, 0.0f, 0.0f};
    Vec3 halfExtents{0.5f, 0.5f, 0.5f};
    float sphereRadius{0.5f};
    float capsuleRadius{0.4f};
    float capsuleHalfHeight{0.5f}; // Half height of central segment (total half height = capsuleHalfHeight + capsuleRadius)
    float mass{1.0f};
    float restitution{0.0f};
    float friction{0.6f};
    float linearDrag{0.02f};
    bool useGravity{true};
    bool isStatic{false};
    bool isTrigger{false};
    bool grounded{false};
    int lastHitEntityId{0};

    // Rendering hint
    std::string meshName{"cube"};
    MaterialRef material{};

    float inverseMass() const {
        if (isStatic || mass <= 1e-6f) return 0.0f;
        return 1.0f / mass;
    }

    Vec3 worldHalfExtents() const {
        return {
            std::abs(halfExtents.x * transform.scale.x),
            std::abs(halfExtents.y * transform.scale.y),
            std::abs(halfExtents.z * transform.scale.z)
        };
    }

    float worldRadius() const {
        const float maxXZ = std::max(std::abs(transform.scale.x), std::abs(transform.scale.z));
        return std::abs(sphereRadius * maxXZ);
    }

    float worldCapsuleRadius() const {
        const float maxXZ = std::max(std::abs(transform.scale.x), std::abs(transform.scale.z));
        return std::abs(capsuleRadius * maxXZ);
    }

    float worldCapsuleHalfHeight() const {
        return std::abs(capsuleHalfHeight * transform.scale.y);
    }

    float bottomOffset() const {
        if (collider == ColliderType::Sphere) return worldRadius();
        if (collider == ColliderType::Capsule) return worldCapsuleHalfHeight() + worldCapsuleRadius();
        return worldHalfExtents().y;
    }

    // Broadphase bounding sphere radius.
    float boundingRadius() const {
        if (collider == ColliderType::Sphere) return worldRadius();
        if (collider == ColliderType::Capsule) return worldCapsuleHalfHeight() + worldCapsuleRadius();
        return worldHalfExtents().length();
    }
};

} // namespace nexus
