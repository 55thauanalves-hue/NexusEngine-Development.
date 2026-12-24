#include "nexus/physics/physics.hpp"
#include <algorithm>
#include <cmath>

namespace nexus {

PhysicsWorld::PhysicsWorld(PhysicsSettings settings) : settings_(settings) {}

void PhysicsWorld::resetTriggerState() {
    prevTriggerPairs_.clear();
}

float PhysicsWorld::sampleSupportHeight(float x, float z) const {
    if (terrain_ != nullptr) return terrain_->sampleHeight(x, z);
    return settings_.groundY;
}

void PhysicsWorld::step(std::vector<Entity>& entities, float deltaSeconds) {
    if (deltaSeconds <= 0.0f) return;
    const float clamped = std::min(deltaSeconds, settings_.maxFrameSeconds);
    accumulator_ += clamped;
    const float h = (settings_.fixedStepSeconds > 1e-5f) ? settings_.fixedStepSeconds : (1.0f / 60.0f);
    while (accumulator_ >= h) {
        fixedStep(entities, h);
        accumulator_ -= h;
    }
}

void PhysicsWorld::resolveGround(Entity& e) {
    if (!settings_.enableGroundPlane && terrain_ == nullptr) return;
    if (e.isStatic || !e.active || e.isTrigger) return;

    const float x = e.transform.position.x;
    const float z = e.transform.position.z;
    float supportY = sampleSupportHeight(x, z);

    if (terrain_ != nullptr) {
        const float r = (e.collider == ColliderType::Sphere)
                            ? e.worldRadius() * 0.65f
                            : (e.collider == ColliderType::Capsule)
                                  ? e.worldCapsuleRadius() * 0.65f
                                  : std::max(e.worldHalfExtents().x, e.worldHalfExtents().z) * 0.65f;
        if (r > 0.05f) {
            supportY = std::max(supportY, terrain_->sampleHeight(x + r, z));
            supportY = std::max(supportY, terrain_->sampleHeight(x - r, z));
            supportY = std::max(supportY, terrain_->sampleHeight(x, z + r));
            supportY = std::max(supportY, terrain_->sampleHeight(x, z - r));
        }
    }

    const float bottomOffset = e.bottomOffset();
    const float bottom = e.transform.position.y - bottomOffset;

    if (bottom <= supportY) {
        e.transform.position.y += (supportY - bottom);
        const float restitution = std::clamp(std::max(settings_.defaultRestitution, e.restitution), 0.0f, 1.0f);
        if (e.velocity.y < 0.0f) {
            e.velocity.y = (std::abs(e.velocity.y) < 0.25f) ? 0.0f : (-e.velocity.y * restitution);
        }
        const float damp = std::clamp(1.0f - e.friction * 0.1f, 0.0f, 1.0f);
        e.velocity.x *= damp;
        e.velocity.z *= damp;
        e.grounded = true;
    }
}

namespace {
struct ContactManifold {
    bool hit{false};
    Vec3 normal{0.0f, 0.0f, 0.0f};
    float penetration{0.0f};
};

bool broadphaseOverlap(const Entity& a, const Entity& b) {
    const float rSum = a.boundingRadius() + b.boundingRadius();
    const Vec3 d = b.transform.position - a.transform.position;
    return d.lengthSquared() <= rSum * rSum;
}

ContactManifold testBoxBox(const Entity& a, const Entity& b) {
    ContactManifold m{};
    const Vec3 extA = a.worldHalfExtents();
    const Vec3 extB = b.worldHalfExtents();
    const Vec3 d = b.transform.position - a.transform.position;
    const float ox = extA.x + extB.x - std::abs(d.x);
    const float oy = extA.y + extB.y - std::abs(d.y);
    const float oz = extA.z + extB.z - std::abs(d.z);
    if (ox <= 0.0f || oy <= 0.0f || oz <= 0.0f) return m;

    m.hit = true;
    if (ox <= oy && ox <= oz) {
        m.normal.x = (d.x >= 0.0f) ? 1.0f : -1.0f;
        m.penetration = ox;
    } else if (oy <= oz) {
        m.normal.y = (d.y >= 0.0f) ? 1.0f : -1.0f;
        m.penetration = oy;
    } else {
        m.normal.z = (d.z >= 0.0f) ? 1.0f : -1.0f;
        m.penetration = oz;
    }
    return m;
}

ContactManifold testSpherePoints(const Vec3& pA, float rA, const Vec3& pB, float rB) {
    ContactManifold m{};
    const Vec3 d = pB - pA;
    const float distSq = d.lengthSquared();
    const float rSum = rA + rB;
    if (distSq >= rSum * rSum) return m;

    const float dist = std::sqrt(distSq);
    m.hit = true;
    if (dist > 1e-5f) {
        m.normal = d * (1.0f / dist);
        m.penetration = rSum - dist;
    } else {
        m.normal = {0.0f, 1.0f, 0.0f};
        m.penetration = rSum;
    }
    return m;
}

ContactManifold testSphereBoxPoint(const Vec3& sPos, float r, const Entity& box) {
    ContactManifold m{};
    const Vec3 ext = box.worldHalfExtents();
    const Vec3 bMin = box.transform.position - ext;
    const Vec3 bMax = box.transform.position + ext;
    const Vec3 closest{
        std::clamp(sPos.x, bMin.x, bMax.x),
        std::clamp(sPos.y, bMin.y, bMax.y),
        std::clamp(sPos.z, bMin.z, bMax.z)
    };
    const Vec3 toSphere = sPos - closest;
    const float distSq = toSphere.lengthSquared();
    if (distSq >= r * r) return m;

    m.hit = true;
    if (distSq > 1e-6f) {
        const float dist = std::sqrt(distSq);
        m.normal = toSphere * (-1.0f / dist);
        m.penetration = r - dist;
    } else {
        const Vec3 d = box.transform.position - sPos;
        const float px = ext.x - std::abs(d.x);
        const float py = ext.y - std::abs(d.y);
        const float pz = ext.z - std::abs(d.z);
        if (px <= py && px <= pz) {
            m.normal = {(d.x >= 0.0f) ? 1.0f : -1.0f, 0.0f, 0.0f};
            m.penetration = px + r;
        } else if (py <= pz) {
            m.normal = {0.0f, (d.y >= 0.0f) ? 1.0f : -1.0f, 0.0f};
            m.penetration = py + r;
        } else {
            m.normal = {0.0f, 0.0f, (d.z >= 0.0f) ? 1.0f : -1.0f};
            m.penetration = pz + r;
        }
    }
    return m;
}

Vec3 closestOnVerticalCapsule(const Entity& cap, const Vec3& target) {
    const float hh = cap.worldCapsuleHalfHeight();
    const float clampedY = std::clamp(target.y, cap.transform.position.y - hh, cap.transform.position.y + hh);
    return {cap.transform.position.x, clampedY, cap.transform.position.z};
}

ContactManifold testCapsuleSphere(const Entity& cap, const Entity& sphere) {
    const Vec3 pt = closestOnVerticalCapsule(cap, sphere.transform.position);
    return testSpherePoints(pt, cap.worldCapsuleRadius(), sphere.transform.position, sphere.worldRadius());
}

ContactManifold testCapsuleCapsule(const Entity& a, const Entity& b) {
    const float hhA = a.worldCapsuleHalfHeight();
    const float hhB = b.worldCapsuleHalfHeight();
    const float yMinA = a.transform.position.y - hhA, yMaxA = a.transform.position.y + hhA;
    const float yMinB = b.transform.position.y - hhB, yMaxB = b.transform.position.y + hhB;

    float yA = a.transform.position.y;
    float yB = b.transform.position.y;
    if (yMaxA < yMinB) { yA = yMaxA; yB = yMinB; }
    else if (yMaxB < yMinA) { yA = yMinA; yB = yMaxB; }
    else {
        const float mid = (std::max(yMinA, yMinB) + std::min(yMaxA, yMaxB)) * 0.5f;
        yA = mid;
        yB = mid;
    }
    return testSpherePoints(
        {a.transform.position.x, yA, a.transform.position.z}, a.worldCapsuleRadius(),
        {b.transform.position.x, yB, b.transform.position.z}, b.worldCapsuleRadius()
    );
}

ContactManifold testCapsuleBox(const Entity& cap, const Entity& box) {
    const float hh = cap.worldCapsuleHalfHeight();
    const Vec3 ext = box.worldHalfExtents();
    const float bMinY = box.transform.position.y - ext.y;
    const float bMaxY = box.transform.position.y + ext.y;
    const float cMinY = cap.transform.position.y - hh;
    const float cMaxY = cap.transform.position.y + hh;

    float yCap = cap.transform.position.y;
    if (cMaxY < bMinY) yCap = cMaxY;
    else if (cMinY > bMaxY) yCap = cMinY;
    else yCap = (std::max(cMinY, bMinY) + std::min(cMaxY, bMaxY)) * 0.5f;

    return testSphereBoxPoint({cap.transform.position.x, yCap, cap.transform.position.z},
                              cap.worldCapsuleRadius(), box);
}
} // namespace

void PhysicsWorld::resolvePair(Entity& a, Entity& b, std::set<std::pair<int, int>>& activeTriggers) {
    if (!a.active || !b.active) return;
    if (a.isStatic && b.isStatic) return;
    if (!broadphaseOverlap(a, b)) return;

    ContactManifold m{};
    const auto ta = a.collider;
    const auto tb = b.collider;

    if (ta == ColliderType::Box && tb == ColliderType::Box) {
        m = testBoxBox(a, b);
    } else if (ta == ColliderType::Sphere && tb == ColliderType::Sphere) {
        m = testSpherePoints(a.transform.position, a.worldRadius(), b.transform.position, b.worldRadius());
    } else if (ta == ColliderType::Sphere && tb == ColliderType::Box) {
        m = testSphereBoxPoint(a.transform.position, a.worldRadius(), b);
    } else if (ta == ColliderType::Box && tb == ColliderType::Sphere) {
        m = testSphereBoxPoint(b.transform.position, b.worldRadius(), a);
        m.normal = -m.normal;
    } else if (ta == ColliderType::Capsule && tb == ColliderType::Sphere) {
        m = testCapsuleSphere(a, b);
    } else if (ta == ColliderType::Sphere && tb == ColliderType::Capsule) {
        m = testCapsuleSphere(b, a);
        m.normal = -m.normal;
    } else if (ta == ColliderType::Capsule && tb == ColliderType::Capsule) {
        m = testCapsuleCapsule(a, b);
    } else if (ta == ColliderType::Capsule && tb == ColliderType::Box) {
        m = testCapsuleBox(a, b);
    } else if (ta == ColliderType::Box && tb == ColliderType::Capsule) {
        m = testCapsuleBox(b, a);
        m.normal = -m.normal;
    }

    if (!m.hit) return;

    a.lastHitEntityId = b.id;
    b.lastHitEntityId = a.id;

    // FIX v0.5: deduplicate trigger pairs across solver iterations;
    // TriggerEnter/Stay/Exit are dispatched once per fixedStep.
    if (a.isTrigger || b.isTrigger) {
        const int idMin = std::min(a.id, b.id);
        const int idMax = std::max(a.id, b.id);
        activeTriggers.insert({idMin, idMax});
        return;
    }

    const float invA = a.inverseMass();
    const float invB = b.inverseMass();
    const float invSum = invA + invB;
    if (invSum <= 0.0f) return;

    const float ratioA = invA / invSum;
    const float ratioB = invB / invSum;
    a.transform.position -= m.normal * (m.penetration * ratioA);
    b.transform.position += m.normal * (m.penetration * ratioB);

    const Vec3 relVel = b.velocity - a.velocity;
    const float velAlongNormal = relVel.dot(m.normal);
    if (velAlongNormal < 0.0f) {
        const float e = std::clamp(std::max(a.restitution, b.restitution), 0.0f, 1.0f);
        const float j = -(1.0f + e) * velAlongNormal / invSum;
        const Vec3 impulse = m.normal * j;
        a.velocity -= impulse * invA;
        b.velocity += impulse * invB;

        const Vec3 tangent = (relVel - m.normal * velAlongNormal);
        const float tLen = tangent.length();
        if (tLen > 1e-5f) {
            const Vec3 tDir = tangent * (1.0f / tLen);
            const float mu = std::sqrt(std::max(0.0f, a.friction * b.friction));
            float jt = -relVel.dot(tDir) / invSum;
            jt = std::clamp(jt, -j * mu, j * mu);
            const Vec3 frictionImpulse = tDir * jt;
            a.velocity -= frictionImpulse * invA;
            b.velocity += frictionImpulse * invB;
        }
    }

    if (m.normal.y < -0.5f && !a.isStatic) a.grounded = true;
    else if (m.normal.y > 0.5f && !b.isStatic) b.grounded = true;
}

void PhysicsWorld::dispatchTriggerEvents(const std::set<std::pair<int, int>>& currTriggers) {
    if (eventBus_ == nullptr) {
        prevTriggerPairs_ = currTriggers;
        return;
    }
    for (const auto& pair : currTriggers) {
        if (prevTriggerPairs_.find(pair) == prevTriggerPairs_.end()) {
            eventBus_->publish({EventType::TriggerEnter, pair.first, pair.second, "TriggerEnter"});
        } else {
            eventBus_->publish({EventType::TriggerStay, pair.first, pair.second, "TriggerStay"});
        }
    }
    for (const auto& pair : prevTriggerPairs_) {
        if (currTriggers.find(pair) == currTriggers.end()) {
            eventBus_->publish({EventType::TriggerExit, pair.first, pair.second, "TriggerExit"});
        }
    }
    prevTriggerPairs_ = currTriggers;
}

void PhysicsWorld::fixedStep(std::vector<Entity>& entities, float dt) {
    // Anti-tunneling: compute substeps based on fastest dynamic body displacement.
    float maxMove = 0.0f;
    for (const auto& e : entities) {
        if (!e.active || e.isStatic || e.isTrigger) continue;
        maxMove = std::max(maxMove, e.velocity.length() * dt);
    }
    const int substeps = std::clamp(static_cast<int>(std::ceil(maxMove / 0.35f)), 1, std::max(1, settings_.maxSubsteps));
    const float subDt = dt / static_cast<float>(substeps);

    std::set<std::pair<int, int>> currTriggers;

    for (int s = 0; s < substeps; ++s) {
        for (auto& e : entities) {
            e.grounded = false;
            if (s == 0) e.lastHitEntityId = 0;
            if (!e.active || e.isStatic || e.isTrigger) continue;

            if (e.useGravity) e.velocity += settings_.gravity * subDt;
            const float drag = std::clamp(1.0f - e.linearDrag * subDt, 0.0f, 1.0f);
            e.velocity *= drag;
            e.transform.position += e.velocity * subDt;
        }

        const int iterations = std::max(1, settings_.solverIterations);
        for (int iter = 0; iter < iterations; ++iter) {
            for (std::size_t i = 0; i < entities.size(); ++i) {
                for (std::size_t j = i + 1; j < entities.size(); ++j) {
                    resolvePair(entities[i], entities[j], currTriggers);
                }
            }
            for (auto& e : entities) resolveGround(e);
        }
    }

    dispatchTriggerEvents(currTriggers);
}

RaycastHit PhysicsWorld::raycast(const std::vector<Entity>& entities, const Ray& ray, float maxDistance) {
    RaycastHit best{};
    best.distance = maxDistance;
    const Vec3 dir = ray.direction.normalized();
    if (dir.lengthSquared() < 1e-6f) return best;

    for (const auto& e : entities) {
        if (!e.active) continue;

        if (e.collider == ColliderType::Sphere) {
            const Vec3 oc = ray.origin - e.transform.position;
            const float r = e.worldRadius();
            const float b = oc.dot(dir);
            const float c = oc.dot(oc) - r * r;
            const float disc = b * b - c;
            if (disc < 0.0f) continue;
            const float t = -b - std::sqrt(disc);
            if (t >= 0.0f && t < best.distance) {
                best.hit = true;
                best.entityId = e.id;
                best.distance = t;
                best.point = ray.origin + dir * t;
                best.normal = (best.point - e.transform.position).normalized();
            }
            continue;
        }

        const Vec3 ext = (e.collider == ColliderType::Capsule)
                             ? Vec3{e.worldCapsuleRadius(), e.worldCapsuleHalfHeight() + e.worldCapsuleRadius(), e.worldCapsuleRadius()}
                             : e.worldHalfExtents();
        const Vec3 minB = e.transform.position - ext;
        const Vec3 maxB = e.transform.position + ext;

        float tmin = 0.0f;
        float tmax = best.distance;
        Vec3 hitNormal{0.0f, 0.0f, 0.0f};
        const float orig[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
        const float d[3]    = {dir.x, dir.y, dir.z};
        const float mn[3]   = {minB.x, minB.y, minB.z};
        const float mx[3]   = {maxB.x, maxB.y, maxB.z};

        bool miss = false;
        for (int axis = 0; axis < 3; ++axis) {
            if (std::abs(d[axis]) < 1e-6f) {
                if (orig[axis] < mn[axis] || orig[axis] > mx[axis]) { miss = true; break; }
            } else {
                const float invD = 1.0f / d[axis];
                float t1 = (mn[axis] - orig[axis]) * invD;
                float t2 = (mx[axis] - orig[axis]) * invD;
                float nSign = -1.0f;
                if (t1 > t2) { std::swap(t1, t2); nSign = 1.0f; }
                if (t1 > tmin) {
                    tmin = t1;
                    hitNormal = {0.0f, 0.0f, 0.0f};
                    if (axis == 0) hitNormal.x = nSign;
                    else if (axis == 1) hitNormal.y = nSign;
                    else hitNormal.z = nSign;
                }
                tmax = std::min(tmax, t2);
                if (tmin > tmax) { miss = true; break; }
            }
        }

        if (!miss && tmin >= 0.0f && tmin < best.distance) {
            best.hit = true;
            best.entityId = e.id;
            best.distance = tmin;
            best.point = ray.origin + dir * tmin;
            best.normal = hitNormal;
        }
    }
    return best;
}

} // namespace nexus
