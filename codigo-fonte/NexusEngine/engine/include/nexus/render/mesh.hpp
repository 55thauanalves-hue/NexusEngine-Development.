#pragma once
#include "nexus/math/vec3.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

struct Vertex {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float u{0.0f};
    float v{0.0f};
};

struct Mesh {
    std::string name{"mesh"};
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;

    bool isValid() const { return !vertices.empty() && !indices.empty() && (indices.size() % 3 == 0); }
    std::size_t triangleCount() const { return indices.size() / 3; }

    void recomputeNormals();
    void append(const Mesh& other, const Vec3& offset = {0, 0, 0});

    static Mesh createCube(float size = 1.0f);
    static Mesh createPlane(float width = 10.0f, float depth = 10.0f, int subdivisions = 1);
    static Mesh createSphere(float radius = 0.5f, int stacks = 12, int slices = 16);
    static Mesh createCylinder(float radius = 0.3f, float height = 1.5f, int slices = 10);
    static Mesh createCone(float radius = 0.9f, float height = 1.8f, int slices = 10);

    // Procedural 3D world props (no external paid assets needed).
    static Mesh createTree();
    static Mesh createRock(float radius = 0.8f);
    static Mesh createHouse();
    static Mesh createHumanoid(float height = 1.8f);

    static bool loadOBJ(const std::string& path, Mesh& outMesh, std::string* outError = nullptr);
};

} // namespace nexus
