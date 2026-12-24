#pragma once
#include "nexus/render/terrain.hpp"
#include "nexus/scene/scene.hpp"

namespace nexus {

// Procedural open-world population helper that snaps props to terrain height
// and keeps the central spawn area clear.
class WorldBuilder {
public:
    static int scatterTrees(Scene& scene, const Terrain& terrain, int count,
                            float clearRadius = 4.0f, unsigned int seed = 2026);
    static int scatterRocks(Scene& scene, const Terrain& terrain, int count,
                            float clearRadius = 3.5f, unsigned int seed = 4049);
    static int scatterVegetation(Scene& scene, const Terrain& terrain, int count,
                                 float clearRadius = 2.5f, unsigned int seed = 7711);
    static Entity& placeHouse(Scene& scene, const Terrain& terrain,
                              const std::string& name, float x, float z);
};

} // namespace nexus
