#include "nexus/render/world_builder.hpp"
#include <cmath>
#include <cstdint>

namespace nexus {

namespace {
float rand01(std::uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return static_cast<float>((state >> 8) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}
} // namespace

int WorldBuilder::scatterTrees(Scene& scene, const Terrain& terrain, int count,
                               float clearRadius, unsigned int seed) {
    std::uint32_t rng = seed;
    const float half = terrain.worldSize() * 0.42f;
    int placed = 0;

    for (int i = 0; i < count * 4 && placed < count; ++i) {
        const float x = (rand01(rng) * 2.0f - 1.0f) * half;
        const float z = (rand01(rng) * 2.0f - 1.0f) * half;
        if (std::sqrt(x * x + z * z) < clearRadius) continue;

        const float scale = 0.85f + rand01(rng) * 0.55f;
        const float groundY = terrain.sampleHeight(x, z);
        Entity& e = scene.createEntity("Tree_" + std::to_string(placed + 1));
        e.tag = "vegetation";
        e.meshName = "tree";
        e.isStatic = true;
        e.collider = ColliderType::Box;
        e.halfExtents = {0.32f, 1.0f, 0.32f}; // Trunk collision footprint
        e.transform.scale = {scale, scale, scale};
        e.transform.position = {x, groundY + 0.95f * scale, z};
        e.material.albedo = {0.16f, 0.44f + rand01(rng) * 0.12f, 0.17f};
        e.material.roughness = 0.85f;
        ++placed;
    }
    return placed;
}

int WorldBuilder::scatterRocks(Scene& scene, const Terrain& terrain, int count,
                               float clearRadius, unsigned int seed) {
    std::uint32_t rng = seed;
    const float half = terrain.worldSize() * 0.40f;
    int placed = 0;

    for (int i = 0; i < count * 4 && placed < count; ++i) {
        const float x = (rand01(rng) * 2.0f - 1.0f) * half;
        const float z = (rand01(rng) * 2.0f - 1.0f) * half;
        if (std::sqrt(x * x + z * z) < clearRadius) continue;

        const float s = 0.65f + rand01(rng) * 0.70f;
        const float groundY = terrain.sampleHeight(x, z);
        Entity& e = scene.createEntity("Rock_" + std::to_string(placed + 1));
        e.tag = "rock";
        e.meshName = "rock";
        e.isStatic = true;
        e.collider = ColliderType::Sphere;
        e.sphereRadius = 0.75f;
        e.transform.scale = {s, s, s};
        e.transform.position = {x, groundY + 0.38f * s, z};
        e.material.albedo = {0.46f, 0.45f, 0.44f};
        e.material.roughness = 0.90f;
        ++placed;
    }
    return placed;
}

int WorldBuilder::scatterVegetation(Scene& scene, const Terrain& terrain, int count,
                                    float clearRadius, unsigned int seed) {
    std::uint32_t rng = seed;
    const float half = terrain.worldSize() * 0.38f;
    int placed = 0;

    for (int i = 0; i < count * 4 && placed < count; ++i) {
        const float x = (rand01(rng) * 2.0f - 1.0f) * half;
        const float z = (rand01(rng) * 2.0f - 1.0f) * half;
        if (std::sqrt(x * x + z * z) < clearRadius) continue;

        const float s = 0.30f + rand01(rng) * 0.35f;
        const float groundY = terrain.sampleHeight(x, z);
        Entity& e = scene.createEntity("Bush_" + std::to_string(placed + 1));
        e.tag = "grass";
        e.meshName = "sphere";
        e.isStatic = true;
        e.isTrigger = true; // Walk-through vegetation
        e.transform.scale = {s * 1.2f, s * 0.7f, s * 1.2f};
        e.transform.position = {x, groundY + 0.25f * s, z};
        e.material.albedo = {0.22f + rand01(rng) * 0.08f, 0.56f + rand01(rng) * 0.14f, 0.20f};
        e.material.roughness = 0.92f;
        ++placed;
    }
    return placed;
}

Entity& WorldBuilder::placeHouse(Scene& scene, const Terrain& terrain,
                                 const std::string& name, float x, float z) {
    const float groundY = terrain.sampleHeight(x, z);
    Entity& e = scene.createEntity(name);
    e.tag = "building";
    e.meshName = "house";
    e.isStatic = true;
    e.collider = ColliderType::Box;
    e.halfExtents = {1.05f, 1.0f, 1.05f};
    e.transform.position = {x, groundY + 1.0f, z};
    e.material.albedo = {0.78f, 0.72f, 0.62f};
    e.material.roughness = 0.75f;
    return e;
}

} // namespace nexus
