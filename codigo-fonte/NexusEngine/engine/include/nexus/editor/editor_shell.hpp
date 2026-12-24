#pragma once
#include "nexus/ai/ai_editor_bridge.hpp"
#include "nexus/editor/editor_state.hpp"
#include "nexus/physics/physics.hpp"
#include "nexus/render/camera.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/software_preview.hpp"
#include "nexus/render/terrain.hpp"
#include "nexus/scene/scene.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

enum class SimulationMode {
    Edit = 0,
    Playing = 1,
    Paused = 2
};

struct EditorChatMessage {
    std::string sender; // "User" or "NEXUS AI"
    std::string text;
    bool ok{true};
};

struct AssetBrowserEntry {
    std::string path;
    std::string category; // "Model", "Texture", "Scene", "Shader", "Other"
    std::uintmax_t sizeBytes{0};
};

struct EditorConsoleEntry {
    std::string level; // "INFO", "WARN", "ERROR"
    std::string message;
};

// UI-agnostic Editor Shell uniting Viewport 3D, Hierarchy, Inspector, Console,
// NEXUS AI Chat Panel, and Play/Pause/Stop lifecycle (separating Edit vs Runtime state).
// Designed to bind directly to Dear ImGui when external GUI headers are available.
class EditorShell {
public:
    EditorShell(Scene& scene, PhysicsWorld& physics, Camera& camera,
                EditorState& editorState, AIEditorBridge& aiBridge,
                Terrain* terrain = nullptr, RenderSettings* renderSettings = nullptr);

    // Simulation lifecycle (strict Edit vs Runtime separation)
    bool play();
    bool pause();
    bool stop();
    bool tick(float dt);
    SimulationMode simulationMode() const { return simMode_; }
    std::string simulationModeName() const;

    // NEXUS AI chat panel
    AIActionResult sendAIChat(const std::string& prompt, bool userConfirmed = false);
    bool undoFromAI();

    // Console & panel state
    void log(const std::string& level, const std::string& message);
    const std::vector<EditorChatMessage>& chatHistory() const { return chat_; }
    const std::vector<EditorConsoleEntry>& consoleLog() const { return console_; }

    // Asset browser (scans real project files via std::filesystem)
    int refreshAssetBrowser(const std::string& rootDir = "assets");
    const std::vector<AssetBrowserEntry>& assetList() const { return assets_; }

    // Real 3D viewport object picking (unprojects 2D click pixel to world ray)
    int selectAtViewportPixel(float px, float py, int width, int height);
    void orbitViewportCamera(float deltaYawRadians, float deltaPitchRadians);
    void zoomViewportCamera(float deltaDistance);

    // Viewport 3D snapshot
    bool renderViewportPPM(const std::string& path, int width = 800, int height = 450) const;
    std::string formatPanelSummary() const;

private:
    Scene& scene_;
    PhysicsWorld& physics_;
    Camera& camera_;
    EditorState& editor_;
    AIEditorBridge& ai_;
    Terrain* terrain_{nullptr};
    RenderSettings* renderSettings_{nullptr};

    SimulationMode simMode_{SimulationMode::Edit};
    std::string editSnapshot_;
    std::vector<EditorChatMessage> chat_;
    std::vector<EditorConsoleEntry> console_;
    std::vector<AssetBrowserEntry> assets_;
};

} // namespace nexus
