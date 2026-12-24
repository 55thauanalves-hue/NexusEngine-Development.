#pragma once
#include "nexus/ai/nexus_ai.hpp"
#include "nexus/editor/editor_state.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/terrain.hpp"
#include <string>
#include <vector>

namespace nexus {

struct AIEditorLogEntry {
    std::string command;
    bool allowed{false};
    bool ok{false};
    std::string message;
};

// Connects NEXUS AI to EditorState with explicit permission checks,
// destructive-action confirmation guard, automatic Undo snapshots,
// natural-language command execution, scene diagnostics, and audit history.
// Zero paid APIs required.
class AIEditorBridge {
public:
    AIEditorBridge(NexusAI& ai, EditorState& editor, Scene& scene,
                   const Terrain* terrain = nullptr, RenderSettings* renderSettings = nullptr);

    AIActionResult createObject(const std::string& name, const std::string& meshName, const Vec3& position);
    AIActionResult deleteSelected(bool userConfirmed);
    AIActionResult moveSelected(const Vec3& newPos);
    AIActionResult saveScene(const std::string& path);
    AIDiagnosticReport diagnoseScene() const;

    // Executes Portuguese/English natural-language commands directly on EditorState.
    AIActionResult executeNaturalCommand(const std::string& prompt, bool userConfirmed = false);

    // Honest status: this bridge uses local offline rules (no external paid/remote LLM attached).
    static bool isExternalModelConnected() { return false; }

    const std::vector<AIEditorLogEntry>& log() const { return log_; }

private:
    NexusAI& ai_;
    EditorState& editor_;
    Scene& scene_;
    const Terrain* terrain_{nullptr};
    RenderSettings* renderSettings_{nullptr};
    std::vector<AIEditorLogEntry> log_;
    int spawnCounter_{0};
};

} // namespace nexus
