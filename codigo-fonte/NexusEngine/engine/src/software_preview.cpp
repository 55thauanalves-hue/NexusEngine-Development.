#include "nexus/render/software_preview.hpp"
#include "nexus/render/culling.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace nexus {

SoftwarePreview::SoftwarePreview(int width, int height)
    : width_(std::max(1, width)),
      height_(std::max(1, height)),
      color_(static_cast<std::size_t>(width_ * height_ * 3), 0),
      depth_(static_cast<std::size_t>(width_ * height_), 1.0f) {
    RenderSettings def{};
    clear(def);
}

void SoftwarePreview::clear(const RenderSettings& settings) {
    for (int y = 0; y < height_; ++y) {
        const float t = static_cast<float>(y) / static_cast<float>(std::max(1, height_ - 1));
        const Vec3 sky = Vec3::lerp(settings.skyZenithColor, settings.skyHorizonColor, std::pow(t, 0.85f));
        const auto cr = static_cast<std::uint8_t>(std::clamp(static_cast<int>(sky.x * 255.0f), 0, 255));
        const auto cg = static_cast<std::uint8_t>(std::clamp(static_cast<int>(sky.y * 255.0f), 0, 255));
        const auto cb = static_cast<std::uint8_t>(std::clamp(static_cast<int>(sky.z * 255.0f), 0, 255));
        for (int x = 0; x < width_; ++x) {
            const auto idx = static_cast<std::size_t>(y * width_ + x);
            depth_[idx] = 1.0f;
            color_[idx * 3 + 0] = cr;
            color_[idx * 3 + 1] = cg;
            color_[idx * 3 + 2] = cb;
        }
    }
}

namespace {
struct ScreenVert {
    float x, y, z;
    float r, g, b;
};

float edge(const ScreenVert& a, const ScreenVert& b, float px, float py) {
    return (px - a.x) * (b.y - a.y) - (py - a.y) * (b.x - a.x);
}

float computeSoftShadow(const Vec3& worldPos, const Vec3& toSun, const Scene* casters) {
    if (casters == nullptr) return 1.0f;
    for (const auto& e : casters->entities()) {
        if (!e.active) continue;
        // Skip self-shadowing right under the object's own center on elevated surfaces
        const float dy = e.transform.position.y - worldPos.y;
        if (dy < -0.1f) continue;
        // Project ray from worldPos toward sun and check proximity to caster center
        const float t = (toSun.y > 0.1f) ? (dy / toSun.y) : 0.0f;
        if (t <= 0.0f || t > 18.0f) continue;
        const Vec3 p = worldPos + toSun * t;
        const float dx = p.x - e.transform.position.x;
        const float dz = p.z - e.transform.position.z;
        const float r = (e.collider == ColliderType::Sphere)
                            ? e.worldRadius()
                            : std::max(e.worldHalfExtents().x, e.worldHalfExtents().z);
        if (dx * dx + dz * dz < r * r * 1.35f) {
            return 0.42f;
        }
    }
    return 1.0f;
}
} // namespace

void SoftwarePreview::renderMesh(const Mesh& mesh, const Mat4& model, const Mat4& viewProj,
                                 const MaterialRef& material, const Camera& camera,
                                 const RenderSettings& settings, const Scene* shadowCasters) {
    const Mat4 mvp = viewProj * model;
    const Vec3 toSun = (-settings.sun.direction).normalized();
    const float shininess = std::max(4.0f, (1.0f - std::clamp(material.roughness, 0.05f, 0.98f)) * 96.0f);

    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        ScreenVert sv[3];
        bool clipped = false;
        for (int k = 0; k < 3; ++k) {
            const Vertex& v = mesh.vertices[mesh.indices[i + static_cast<std::size_t>(k)]];
            const Vec3 p = v.position;
            const float cx = mvp.at(0, 0) * p.x + mvp.at(1, 0) * p.y + mvp.at(2, 0) * p.z + mvp.at(3, 0);
            const float cy = mvp.at(0, 1) * p.x + mvp.at(1, 1) * p.y + mvp.at(2, 1) * p.z + mvp.at(3, 1);
            const float cz = mvp.at(0, 2) * p.x + mvp.at(1, 2) * p.y + mvp.at(2, 2) * p.z + mvp.at(3, 2);
            const float cw = mvp.at(0, 3) * p.x + mvp.at(1, 3) * p.y + mvp.at(2, 3) * p.z + mvp.at(3, 3);
            if (cw <= 0.1f) {
                clipped = true;
                break;
            }
            const float invW = 1.0f / cw;
            const float nx = cx * invW;
            const float ny = cy * invW;
            const float nz = cz * invW;
            if (nz < 0.0f || nz > 1.0f) {
                clipped = true;
                break;
            }
            sv[k].x = (nx * 0.5f + 0.5f) * static_cast<float>(width_ - 1);
            sv[k].y = (1.0f - (ny * 0.5f + 0.5f)) * static_cast<float>(height_ - 1);
            sv[k].z = nz;

            const Vec3 worldPos = model.transformPoint(p);
            const Vec3 wn = model.transformDirection(v.normal).normalized();
            const Vec3 viewDir = (camera.position - worldPos).normalized();

            // Hemisphere ambient (sky zenith vs ground bounce)
            const float hemi = wn.y * 0.5f + 0.5f;
            Vec3 lighting = Vec3::lerp(settings.groundAmbientColor, settings.skyHorizonColor * 0.48f, hemi) * material.ao;

            // Directional sun + Blinn-Phong PBR-inspired specular
            const float shadow = (settings.enableShadows && settings.sun.castShadows)
                                     ? computeSoftShadow(worldPos, toSun, shadowCasters)
                                     : 1.0f;
            const float ndotl = std::max(0.0f, wn.dot(toSun));
            const Vec3 halfVec = (toSun + viewDir).normalized();
            const float spec = std::pow(std::max(0.0f, wn.dot(halfVec)), shininess)
                             * (0.18f + 0.72f * material.metallic);
            lighting += settings.sun.color * (ndotl * settings.sun.intensity * shadow * 0.42f);

            // Point lights
            for (const auto& pl : settings.pointLights) {
                const Vec3 lVec = pl.position - worldPos;
                const float dist = lVec.length();
                if (dist > pl.range || dist < 1e-4f) continue;
                const float att = (1.0f - dist / pl.range);
                const float falloff = att * att * pl.intensity;
                const float pDiff = std::max(0.0f, wn.dot(lVec * (1.0f / dist)));
                lighting += pl.color * (pDiff * falloff * 0.35f);
            }

            Vec3 col = material.albedo * lighting + settings.sun.color * (spec * shadow) + material.emissive;

            // Exponential distance fog
            if (settings.enableFog) {
                const float dist = (camera.position - worldPos).length();
                const float fogFactor = 1.0f - std::exp(-dist * settings.fogDensity);
                col = Vec3::lerp(col, settings.fogColor, fogFactor);
            }

            // Quick Reinhard tone-map & gamma
            col.x = std::pow(std::max(0.0f, col.x / (col.x + 1.0f)), 1.0f / 2.2f);
            col.y = std::pow(std::max(0.0f, col.y / (col.y + 1.0f)), 1.0f / 2.2f);
            col.z = std::pow(std::max(0.0f, col.z / (col.z + 1.0f)), 1.0f / 2.2f);

            sv[k].r = std::clamp(col.x, 0.0f, 1.0f);
            sv[k].g = std::clamp(col.y, 0.0f, 1.0f);
            sv[k].b = std::clamp(col.z, 0.0f, 1.0f);
        }
        if (clipped) continue;

        const float area = edge(sv[0], sv[1], sv[2].x, sv[2].y);
        if (std::abs(area) < 1e-4f) continue;

        const int minX = std::max(0, static_cast<int>(std::floor(std::min({sv[0].x, sv[1].x, sv[2].x}))));
        const int maxX = std::min(width_ - 1, static_cast<int>(std::ceil(std::max({sv[0].x, sv[1].x, sv[2].x}))));
        const int minY = std::max(0, static_cast<int>(std::floor(std::min({sv[0].y, sv[1].y, sv[2].y}))));
        const int maxY = std::min(height_ - 1, static_cast<int>(std::ceil(std::max({sv[0].y, sv[1].y, sv[2].y}))));

        for (int py = minY; py <= maxY; ++py) {
            for (int px = minX; px <= maxX; ++px) {
                const float w0 = edge(sv[1], sv[2], static_cast<float>(px), static_cast<float>(py)) / area;
                const float w1 = edge(sv[2], sv[0], static_cast<float>(px), static_cast<float>(py)) / area;
                const float w2 = edge(sv[0], sv[1], static_cast<float>(px), static_cast<float>(py)) / area;
                if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;

                const float z = w0 * sv[0].z + w1 * sv[1].z + w2 * sv[2].z;
                const auto idx = static_cast<std::size_t>(py * width_ + px);
                if (z < depth_[idx]) {
                    depth_[idx] = z;
                    color_[idx * 3 + 0] = static_cast<std::uint8_t>((w0 * sv[0].r + w1 * sv[1].r + w2 * sv[2].r) * 255.0f);
                    color_[idx * 3 + 1] = static_cast<std::uint8_t>((w0 * sv[0].g + w1 * sv[1].g + w2 * sv[2].g) * 255.0f);
                    color_[idx * 3 + 2] = static_cast<std::uint8_t>((w0 * sv[0].b + w1 * sv[1].b + w2 * sv[2].b) * 255.0f);
                }
            }
        }
    }
}

void SoftwarePreview::renderScene(const Scene& scene, const Camera& camera,
                                  const Terrain* terrain, const RenderSettings* settingsPtr) {
    RenderSettings defaultSettings{};
    const RenderSettings& settings = (settingsPtr != nullptr) ? *settingsPtr : defaultSettings;
    clear(settings);

    const float aspect = static_cast<float>(width_) / static_cast<float>(std::max(1, height_));
    const Mat4 viewProj = camera.projectionMatrix(aspect) * camera.viewMatrix();
    const Frustum frustum = Frustum::fromViewProjection(viewProj);
    stats_ = RenderStats{};

    if (terrain != nullptr) {
        Mesh terrainMesh = terrain->buildMesh();
        MaterialRef terrainMat{};
        terrainMat.albedo = {0.26f, 0.48f, 0.24f};
        terrainMat.roughness = 0.92f;
        renderMesh(terrainMesh, Mat4::identity(), viewProj, terrainMat, camera, settings, &scene);
    }

    const Mesh cube = Mesh::createCube(2.0f);
    const Mesh sphere = Mesh::createSphere(1.0f, 10, 14);
    const Mesh tree = Mesh::createTree();
    const Mesh rock = Mesh::createRock(0.8f);
    const Mesh house = Mesh::createHouse();
    const Mesh humanoid = Mesh::createHumanoid(1.8f);

    for (const auto& e : scene.entities()) {
        if (!e.active) continue;
        ++stats_.totalEntities;
        const float boundR = std::max({e.transform.scale.x, e.transform.scale.y, e.transform.scale.z}) * 2.2f;
        if (settings.enableFrustumCulling && !frustum.intersectsSphere(e.transform.position, boundR)) {
            ++stats_.culledEntities;
            continue;
        }
        ++stats_.renderedEntities;
        Mat4 model;
        if (e.meshName == "sphere") {
            const float r = e.worldRadius();
            model = Mat4::translate(e.transform.position)
                  * Quat::fromEuler(e.transform.rotation).toMat4()
                  * Mat4::scale({r, r, r});
            renderMesh(sphere, model, viewProj, e.material, camera, settings, nullptr);
            stats_.trianglesDrawn += sphere.triangleCount();
        } else if (e.meshName == "tree") {
            model = e.transform.toMatrix();
            renderMesh(tree, model, viewProj, e.material, camera, settings, nullptr);
            stats_.trianglesDrawn += tree.triangleCount();
        } else if (e.meshName == "rock") {
            model = e.transform.toMatrix();
            renderMesh(rock, model, viewProj, e.material, camera, settings, nullptr);
            stats_.trianglesDrawn += rock.triangleCount();
        } else if (e.meshName == "house") {
            model = e.transform.toMatrix();
            renderMesh(house, model, viewProj, e.material, camera, settings, nullptr);
            stats_.trianglesDrawn += house.triangleCount();
        } else if (e.meshName == "humanoid" || e.meshName == "character" || e.meshName == "player") {
            model = e.transform.toMatrix();
            renderMesh(humanoid, model, viewProj, e.material, camera, settings, nullptr);
            stats_.trianglesDrawn += humanoid.triangleCount();
        } else {
            const Vec3 ext = e.worldHalfExtents();
            model = Mat4::translate(e.transform.position)
                  * Quat::fromEuler(e.transform.rotation).toMat4()
                  * Mat4::scale(ext);
            renderMesh(cube, model, viewProj, e.material, camera, settings, nullptr);
            stats_.trianglesDrawn += cube.triangleCount();
        }
    }
}

bool SoftwarePreview::savePPM(const std::string& path) const {
    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) return false;
    out << "P6\n" << width_ << " " << height_ << "\n255\n";
    out.write(reinterpret_cast<const char*>(color_.data()), static_cast<std::streamsize>(color_.size()));
    return out.good();
}

} // namespace nexus
