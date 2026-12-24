#include "nexus/render/mesh.hpp"
#include <cmath>
#include <fstream>
#include <sstream>

namespace nexus {

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

void Mesh::recomputeNormals() {
    for (auto& v : vertices) {
        v.normal = {0.0f, 0.0f, 0.0f};
    }
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        Vertex& a = vertices[indices[i]];
        Vertex& b = vertices[indices[i + 1]];
        Vertex& c = vertices[indices[i + 2]];
        const Vec3 n = (b.position - a.position).cross(c.position - a.position);
        a.normal += n;
        b.normal += n;
        c.normal += n;
    }
    for (auto& v : vertices) {
        v.normal = v.normal.normalized();
        if (v.normal.lengthSquared() < 1e-6f) {
            v.normal = {0.0f, 1.0f, 0.0f};
        }
    }
}

void Mesh::append(const Mesh& other, const Vec3& offset) {
    const auto base = static_cast<std::uint32_t>(vertices.size());
    for (const auto& v : other.vertices) {
        vertices.push_back({v.position + offset, v.normal, v.u, v.v});
    }
    for (const auto idx : other.indices) {
        indices.push_back(base + idx);
    }
}

Mesh Mesh::createCube(float size) {
    const float h = size * 0.5f;
    Mesh m;
    m.name = "cube";

    struct FaceDef {
        Vec3 n;
        Vec3 p0, p1, p2, p3;
    };
    const FaceDef faces[6] = {
        {{ 0,  0,  1}, {-h, -h,  h}, { h, -h,  h}, { h,  h,  h}, {-h,  h,  h}},
        {{ 0,  0, -1}, { h, -h, -h}, {-h, -h, -h}, {-h,  h, -h}, { h,  h, -h}},
        {{ 1,  0,  0}, { h, -h,  h}, { h, -h, -h}, { h,  h, -h}, { h,  h,  h}},
        {{-1,  0,  0}, {-h, -h, -h}, {-h, -h,  h}, {-h,  h,  h}, {-h,  h, -h}},
        {{ 0,  1,  0}, {-h,  h,  h}, { h,  h,  h}, { h,  h, -h}, {-h,  h, -h}},
        {{ 0, -1,  0}, {-h, -h, -h}, { h, -h, -h}, { h, -h,  h}, {-h, -h,  h}},
    };

    for (const auto& f : faces) {
        const auto base = static_cast<std::uint32_t>(m.vertices.size());
        m.vertices.push_back({f.p0, f.n, 0.0f, 0.0f});
        m.vertices.push_back({f.p1, f.n, 1.0f, 0.0f});
        m.vertices.push_back({f.p2, f.n, 1.0f, 1.0f});
        m.vertices.push_back({f.p3, f.n, 0.0f, 1.0f});
        m.indices.push_back(base + 0);
        m.indices.push_back(base + 1);
        m.indices.push_back(base + 2);
        m.indices.push_back(base + 0);
        m.indices.push_back(base + 2);
        m.indices.push_back(base + 3);
    }
    return m;
}

Mesh Mesh::createPlane(float width, float depth, int subdivisions) {
    if (subdivisions < 1) subdivisions = 1;
    Mesh m;
    m.name = "plane";
    const int cols = subdivisions + 1;
    const float halfW = width * 0.5f;
    const float halfD = depth * 0.5f;

    for (int z = 0; z < cols; ++z) {
        for (int x = 0; x < cols; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(subdivisions);
            const float v = static_cast<float>(z) / static_cast<float>(subdivisions);
            m.vertices.push_back({
                {-halfW + u * width, 0.0f, -halfD + v * depth},
                {0.0f, 1.0f, 0.0f},
                u, v
            });
        }
    }

    for (int z = 0; z < subdivisions; ++z) {
        for (int x = 0; x < subdivisions; ++x) {
            const auto i0 = static_cast<std::uint32_t>(z * cols + x);
            const auto i1 = i0 + 1;
            const auto i2 = i0 + static_cast<std::uint32_t>(cols);
            const auto i3 = i2 + 1;
            m.indices.push_back(i0);
            m.indices.push_back(i2);
            m.indices.push_back(i1);
            m.indices.push_back(i1);
            m.indices.push_back(i2);
            m.indices.push_back(i3);
        }
    }
    return m;
}

Mesh Mesh::createSphere(float radius, int stacks, int slices) {
    if (stacks < 4) stacks = 4;
    if (slices < 6) slices = 6;
    Mesh m;
    m.name = "sphere";

    for (int i = 0; i <= stacks; ++i) {
        const float v = static_cast<float>(i) / static_cast<float>(stacks);
        const float phi = v * kPi;
        for (int j = 0; j <= slices; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(slices);
            const float theta = u * 2.0f * kPi;
            const float x = std::sin(phi) * std::cos(theta);
            const float y = std::cos(phi);
            const float z = std::sin(phi) * std::sin(theta);
            m.vertices.push_back({{x * radius, y * radius, z * radius}, {x, y, z}, u, v});
        }
    }

    const int row = slices + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const auto a = static_cast<std::uint32_t>(i * row + j);
            const auto b = a + static_cast<std::uint32_t>(row);
            m.indices.push_back(a);
            m.indices.push_back(b);
            m.indices.push_back(a + 1);
            m.indices.push_back(a + 1);
            m.indices.push_back(b);
            m.indices.push_back(b + 1);
        }
    }
    return m;
}

Mesh Mesh::createCylinder(float radius, float height, int slices) {
    if (slices < 6) slices = 6;
    Mesh m;
    m.name = "cylinder";
    const float h = height * 0.5f;

    for (int i = 0; i <= slices; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(slices);
        const float theta = u * 2.0f * kPi;
        const float cx = std::cos(theta);
        const float cz = std::sin(theta);
        m.vertices.push_back({{cx * radius, -h, cz * radius}, {cx, 0.0f, cz}, u, 0.0f});
        m.vertices.push_back({{cx * radius,  h, cz * radius}, {cx, 0.0f, cz}, u, 1.0f});
    }
    for (int i = 0; i < slices; ++i) {
        const auto a = static_cast<std::uint32_t>(i * 2);
        m.indices.push_back(a);
        m.indices.push_back(a + 1);
        m.indices.push_back(a + 2);
        m.indices.push_back(a + 2);
        m.indices.push_back(a + 1);
        m.indices.push_back(a + 3);
    }
    return m;
}

Mesh Mesh::createCone(float radius, float height, int slices) {
    if (slices < 6) slices = 6;
    Mesh m;
    m.name = "cone";
    const float h = height * 0.5f;
    const auto apexIdx = static_cast<std::uint32_t>(m.vertices.size());
    m.vertices.push_back({{0.0f, h, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.5f, 1.0f});

    for (int i = 0; i <= slices; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(slices);
        const float theta = u * 2.0f * kPi;
        const float cx = std::cos(theta);
        const float cz = std::sin(theta);
        const Vec3 n = Vec3{cx, 0.45f, cz}.normalized();
        m.vertices.push_back({{cx * radius, -h, cz * radius}, n, u, 0.0f});
    }
    for (int i = 0; i < slices; ++i) {
        m.indices.push_back(apexIdx);
        m.indices.push_back(static_cast<std::uint32_t>(i + 2));
        m.indices.push_back(static_cast<std::uint32_t>(i + 1));
    }
    // Base cap
    const auto centerIdx = static_cast<std::uint32_t>(m.vertices.size());
    m.vertices.push_back({{0.0f, -h, 0.0f}, {0.0f, -1.0f, 0.0f}, 0.5f, 0.5f});
    for (int i = 0; i < slices; ++i) {
        m.indices.push_back(centerIdx);
        m.indices.push_back(static_cast<std::uint32_t>(i + 1));
        m.indices.push_back(static_cast<std::uint32_t>(i + 2));
    }
    return m;
}

Mesh Mesh::createTree() {
    Mesh m;
    m.name = "tree";
    m.append(createCylinder(0.22f, 1.6f, 8), {0.0f, -0.2f, 0.0f});
    m.append(createCone(1.05f, 1.6f, 9), {0.0f, 0.9f, 0.0f});
    m.append(createCone(0.75f, 1.3f, 9), {0.0f, 1.65f, 0.0f});
    return m;
}

Mesh Mesh::createRock(float radius) {
    Mesh m = createSphere(radius, 6, 8);
    m.name = "rock";
    for (auto& v : m.vertices) {
        const float factor = 0.85f + 0.18f * std::sin(v.position.x * 5.0f + v.position.z * 3.7f);
        v.position.x *= factor * 1.15f;
        v.position.y *= factor * 0.72f;
        v.position.z *= factor * 0.98f;
    }
    m.recomputeNormals();
    return m;
}

Mesh Mesh::createHouse() {
    Mesh m;
    m.name = "house";
    // Main cabin walls
    m.append(createCube(1.9f), {0.0f, -0.05f, 0.0f});
    // Pitched roof with overhang
    m.append(createCone(1.75f, 1.25f, 4), {0.0f, 1.50f, 0.0f});
    // Stone chimney
    Mesh chimney = createCube(0.32f);
    for (auto& v : chimney.vertices) v.position.y *= 2.4f;
    m.append(chimney, {0.58f, 1.55f, -0.35f});
    // Front doorway frame
    Mesh doorFrame = createCube(0.55f);
    for (auto& v : doorFrame.vertices) {
        v.position.y *= 1.8f;
        v.position.z *= 0.25f;
    }
    m.append(doorFrame, {0.0f, -0.45f, 0.96f});
    // Front porch overhang
    Mesh porch = createCube(1.0f);
    for (auto& v : porch.vertices) {
        v.position.x *= 1.25f;
        v.position.y *= 0.14f;
        v.position.z *= 0.65f;
    }
    m.append(porch, {0.0f, 0.22f, 1.22f});
    // Porch support posts
    Mesh post = createCylinder(0.05f, 1.15f, 6);
    m.append(post, {-0.52f, -0.38f, 1.45f});
    m.append(post, { 0.52f, -0.38f, 1.45f});
    return m;
}

Mesh Mesh::createHumanoid(float height) {
    Mesh m;
    m.name = "humanoid";
    const float s = height / 1.8f;

    auto scaledBox = [&](float w, float h, float d) {
        Mesh b = createCube(1.0f);
        for (auto& v : b.vertices) {
            v.position.x *= w * s;
            v.position.y *= h * s;
            v.position.z *= d * s;
        }
        return b;
    };

    // Head + neck
    m.append(createSphere(0.15f * s, 8, 12), {0.0f, 0.72f * s, 0.0f});
    m.append(createCylinder(0.06f * s, 0.12f * s, 8), {0.0f, 0.54f * s, 0.0f});
    // Torso & pelvis
    m.append(scaledBox(0.46f, 0.56f, 0.24f), {0.0f, 0.22f * s, 0.0f});
    m.append(scaledBox(0.38f, 0.18f, 0.22f), {0.0f, -0.14f * s, 0.0f});
    // Shoulders & arms
    m.append(createSphere(0.09f * s, 6, 8), {-0.30f * s, 0.42f * s, 0.0f});
    m.append(createSphere(0.09f * s, 6, 8), { 0.30f * s, 0.42f * s, 0.0f});
    m.append(createCylinder(0.065f * s, 0.56f * s, 8), {-0.33f * s, 0.12f * s, 0.0f});
    m.append(createCylinder(0.065f * s, 0.56f * s, 8), { 0.33f * s, 0.12f * s, 0.0f});
    // Hands
    m.append(createSphere(0.055f * s, 6, 8), {-0.33f * s, -0.18f * s, 0.0f});
    m.append(createSphere(0.055f * s, 6, 8), { 0.33f * s, -0.18f * s, 0.0f});
    // Legs
    m.append(createCylinder(0.085f * s, 0.66f * s, 8), {-0.12f * s, -0.52f * s, 0.0f});
    m.append(createCylinder(0.085f * s, 0.66f * s, 8), { 0.12f * s, -0.52f * s, 0.0f});
    // Boots
    m.append(scaledBox(0.14f, 0.10f, 0.24f), {-0.12f * s, -0.85f * s, 0.05f * s});
    m.append(scaledBox(0.14f, 0.10f, 0.24f), { 0.12f * s, -0.85f * s, 0.05f * s});
    return m;
}

bool Mesh::loadOBJ(const std::string& path, Mesh& outMesh, std::string* outError) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (outError) *outError = "Could not open OBJ file: " + path;
        return false;
    }

    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    Mesh m;
    m.name = path;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string type;
        ss >> type;
        if (type == "v") {
            Vec3 p{};
            ss >> p.x >> p.y >> p.z;
            positions.push_back(p);
        } else if (type == "vn") {
            Vec3 n{};
            ss >> n.x >> n.y >> n.z;
            normals.push_back(n.normalized());
        } else if (type == "f") {
            std::vector<std::uint32_t> faceIdx;
            std::string vertToken;
            while (ss >> vertToken) {
                int vIdx = 0, vtIdx = 0, vnIdx = 0;
                const auto p1 = vertToken.find('/');
                if (p1 == std::string::npos) {
                    vIdx = std::stoi(vertToken);
                } else {
                    vIdx = std::stoi(vertToken.substr(0, p1));
                    const auto p2 = vertToken.find('/', p1 + 1);
                    if (p2 == std::string::npos) {
                        if (p1 + 1 < vertToken.size()) vtIdx = std::stoi(vertToken.substr(p1 + 1));
                    } else {
                        if (p2 > p1 + 1) vtIdx = std::stoi(vertToken.substr(p1 + 1, p2 - p1 - 1));
                        if (p2 + 1 < vertToken.size()) vnIdx = std::stoi(vertToken.substr(p2 + 1));
                    }
                }
                (void)vtIdx;
                if (vIdx < 0) vIdx = static_cast<int>(positions.size()) + vIdx + 1;
                if (vnIdx < 0) vnIdx = static_cast<int>(normals.size()) + vnIdx + 1;
                if (vIdx < 1 || vIdx > static_cast<int>(positions.size())) continue;

                Vertex vert{};
                vert.position = positions[static_cast<std::size_t>(vIdx - 1)];
                if (vnIdx >= 1 && vnIdx <= static_cast<int>(normals.size())) {
                    vert.normal = normals[static_cast<std::size_t>(vnIdx - 1)];
                }
                faceIdx.push_back(static_cast<std::uint32_t>(m.vertices.size()));
                m.vertices.push_back(vert);
            }
            for (std::size_t i = 1; i + 1 < faceIdx.size(); ++i) {
                m.indices.push_back(faceIdx[0]);
                m.indices.push_back(faceIdx[i]);
                m.indices.push_back(faceIdx[i + 1]);
            }
        }
    }

    if (!m.isValid()) {
        if (outError) *outError = "OBJ file produced no valid triangles: " + path;
        return false;
    }
    if (normals.empty()) {
        m.recomputeNormals();
    }
    outMesh = std::move(m);
    return true;
}

} // namespace nexus
