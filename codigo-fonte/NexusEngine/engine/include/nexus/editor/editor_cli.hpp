#pragma once
#include "nexus/ai/nexus_ai.hpp"
#include "nexus/physics/physics.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/terrain.hpp"
#include "nexus/scene/scene.hpp"
#include <string>

namespace nexus {

// Headless scene editor command processor (desktop/mobile UI layer can bind
// directly to these commands via Dear ImGui + Vulkan).
class EditorCLI {
public:
    EditorCLI(Scene& scene, PhysicsWorld& physics, NexusAI& ai,
              Terrain* terrain = nullptr, RenderSettings* renderSettings = nullptr);
    std::string executeCommand(const std::string& commandLine);

private:
    Scene& scene_;
    PhysicsWorld& physics_;
    NexusAI& ai_;
    Terrain* terrain_{nullptr};
    RenderSettings* renderSettings_{nullptr};
};

} // namespace nexus
