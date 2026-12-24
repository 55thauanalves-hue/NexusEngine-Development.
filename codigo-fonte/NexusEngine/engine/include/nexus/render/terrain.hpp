#pragma once
#include "nexus/render/mesh.hpp"
#include "nexus/math/vec3.hpp"
#include <vector>

namespace nexus {

class Terrain {
public:
    Terrain(int resolution = 33, float worldSize = 40.0f, float maxHeight = 4.0f, unsigned int seed = 1337);

    float sampleHeight(float worldX, float worldZ) const;
    Vec3 sampleNormal(float worldX, float worldZ) const;
    Mesh buildMesh() const;

    int resolution() const { return resolution_; }
    float worldSize() const { return worldSize_; }
    float maxHeight() const { return maxHeight_; }

private:
    float heightAtGrid(int gx, int gz) const;
    int resolution_{33};
    float worldSize_{40.0f};
    float maxHeight_{4.0f};
    std::vector<float> heights_;
};

} // namespace nexus
