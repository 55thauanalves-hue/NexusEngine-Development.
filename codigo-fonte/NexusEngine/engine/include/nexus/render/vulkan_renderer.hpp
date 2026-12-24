#pragma once
#include "nexus/render/camera.hpp"
#include "nexus/render/mesh.hpp"
#include "nexus/scene/scene.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nexus {

struct VulkanConfig {
    std::string appName{"NexusEngine"};
    std::uint32_t width{1280};
    std::uint32_t height{720};
    bool enableValidation{true};
    std::string vertShaderSpv{"shaders/pbr_basic.vert.spv"};
    std::string fragShaderSpv{"shaders/pbr_basic.frag.spv"};
    std::vector<std::string> requiredInstanceExtensions;
    // Optional desktop hook (e.g. SDL_Vulkan_CreateSurface) so nexus_core stays SDL-free.
    std::function<bool(void* vkInstance, void* outVkSurface)> createSurfaceFn;
};

struct alignas(16) PointLightGPU {
    Vec3 position{0.0f, 0.0f, 0.0f};
    float range{10.0f};
    Vec3 color{1.0f, 1.0f, 1.0f};
    float intensity{1.0f};
};
static_assert(sizeof(PointLightGPU) == 32, "PointLightGPU must match GLSL std140");

struct alignas(16) CameraUBO {
    Mat4 view;
    Mat4 proj;
    Vec3 cameraPos{0.0f, 0.0f, 0.0f};
    float fogDensity{0.024f};
    Vec3 sunDirection{-0.35f, -0.55f, -0.45f};
    float sunIntensity{0.65f};
    Vec3 sunColor{0.55f, 0.68f, 1.0f};
    std::int32_t pointLightCount{1};
    Vec3 fogColor{0.05f, 0.07f, 0.14f};
    float pad0{0.0f};
    PointLightGPU pointLights[4];
};
static_assert(sizeof(CameraUBO) == 320, "CameraUBO must match pbr_basic.vert/frag std140");

struct DrawPushConstants {
    Mat4 model;
    Vec3 albedo;
    float metallic{0.0f};
    float roughness{0.5f};
    float pad0{0.0f};
    float pad1{0.0f};
    float pad2{0.0f};
};
static_assert(sizeof(DrawPushConstants) == 96, "DrawPushConstants must match DrawPC");

// Real Vulkan renderer interface.
// Compile with -DNEXUS_ENABLE_VULKAN=ON (requires Vulkan SDK headers & libvulkan).
// On Android NDK, supply ANativeWindow* as nativeSurface.
// On Desktop SDL2, supply VulkanConfig::requiredInstanceExtensions & createSurfaceFn.
class VulkanRenderer {
public:
    VulkanRenderer() = default;
    ~VulkanRenderer();

    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;

    static bool isBackendCompiled();

    bool initialize(const VulkanConfig& config, void* nativeSurface = nullptr, std::string* outError = nullptr);
    bool uploadMesh(const std::string& key, const Mesh& mesh);
    bool drawFrame(const Scene& scene, const Camera& camera, std::string* outError = nullptr);
    void resize(std::uint32_t width, std::uint32_t height);
    void shutdown();

    bool isInitialized() const { return initialized_; }
    const std::string& deviceName() const { return deviceName_; }

private:
    bool initialized_{false};
    std::string deviceName_{"none"};
    VulkanConfig config_{};
    struct Impl;
    Impl* impl_{nullptr};
};

} // namespace nexus
