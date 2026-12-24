#pragma once
#include "nexus/math/vec3.hpp"
#include <vector>

namespace nexus {

enum class QualityPreset {
    Low = 0,    // Budget Android devices
    Medium = 1, // Mid-range Android devices
    High = 2,   // High-end phones & laptops
    Ultra = 3   // Desktop GPUs & flagship phones
};

struct DirectionalLight {
    Vec3 direction{-0.45f, -0.80f, -0.38f};
    Vec3 color{1.0f, 0.96f, 0.90f};
    float intensity{2.6f};
    bool castShadows{true};
};

struct PointLight {
    Vec3 position{0.0f, 3.0f, 0.0f};
    Vec3 color{1.0f, 0.85f, 0.65f};
    float intensity{4.0f};
    float range{12.0f};
};

struct RenderSettings {
    QualityPreset quality{QualityPreset::Medium};
    Vec3 skyHorizonColor{0.58f, 0.72f, 0.88f};
    Vec3 skyZenithColor{0.16f, 0.30f, 0.56f};
    Vec3 groundAmbientColor{0.18f, 0.22f, 0.16f};
    Vec3 fogColor{0.56f, 0.69f, 0.82f};
    float fogDensity{0.018f};
    bool enableShadows{true};
    bool enableFog{true};
    bool enableFrustumCulling{true};
    int msaaSamples{1};
    DirectionalLight sun{};
    std::vector<PointLight> pointLights;

    void applyPreset(QualityPreset preset) {
        quality = preset;
        if (preset == QualityPreset::Low) {
            enableShadows = false;
            enableFog = false;
            sun.castShadows = false;
            msaaSamples = 1;
        } else if (preset == QualityPreset::Medium) {
            enableShadows = true;
            enableFog = true;
            fogDensity = 0.016f;
            sun.castShadows = true;
            msaaSamples = 2;
        } else if (preset == QualityPreset::High) {
            enableShadows = true;
            enableFog = true;
            fogDensity = 0.012f;
            sun.castShadows = true;
            msaaSamples = 4;
        } else {
            enableShadows = true;
            enableFog = true;
            fogDensity = 0.010f;
            sun.castShadows = true;
            msaaSamples = 8;
        }
    }
};

} // namespace nexus
