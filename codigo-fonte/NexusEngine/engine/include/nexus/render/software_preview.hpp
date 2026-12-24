#pragma once
#include "nexus/render/camera.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/mesh.hpp"
#include "nexus/render/terrain.hpp"
#include "nexus/scene/scene.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

// Headless CPU z-buffered rasterizer supporting PBR-inspired specular shading,
// hemisphere ambient, point lights, atmospheric fog, and ground shadows.
struct RenderStats {
    int totalEntities{0};
    int renderedEntities{0};
    int culledEntities{0};
    std::size_t trianglesDrawn{0};
};

class SoftwarePreview {
public:
    SoftwarePreview(int width = 800, int height = 450);

    void clear(const RenderSettings& settings);
    void renderMesh(const Mesh& mesh, const Mat4& model, const Mat4& viewProj,
                    const MaterialRef& material, const Camera& camera,
                    const RenderSettings& settings, const Scene* shadowCasters = nullptr);
    void renderScene(const Scene& scene, const Camera& camera,
                     const Terrain* terrain = nullptr, const RenderSettings* settings = nullptr);
    bool savePPM(const std::string& path) const;

    int width() const { return width_; }
    int height() const { return height_; }
    const RenderStats& lastStats() const { return stats_; }

private:
    int width_;
    int height_;
    std::vector<std::uint8_t> color_;
    std::vector<float> depth_;
    RenderStats stats_{};
};

} // namespace nexus
