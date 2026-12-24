#include "nexus/editor/editor_shell.hpp"
#include "nexus/editor/viewport_picker.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>

namespace nexus {

EditorShell::EditorShell(Scene& scene, PhysicsWorld& physics, Camera& camera,
                         EditorState& editorState, AIEditorBridge& aiBridge,
                         Terrain* terrain, RenderSettings* renderSettings)
    : scene_(scene), physics_(physics), camera_(camera), editor_(editorState),
      ai_(aiBridge), terrain_(terrain), renderSettings_(renderSettings) {
    log("INFO", "EditorShell initialized in Edit mode.");
}

std::string EditorShell::simulationModeName() const {
    switch (simMode_) {
        case SimulationMode::Edit:    return "Edit";
        case SimulationMode::Playing: return "Playing";
        case SimulationMode::Paused:  return "Paused";
    }
    return "Unknown";
}

bool EditorShell::play() {
    if (simMode_ == SimulationMode::Playing) return false;
    if (simMode_ == SimulationMode::Edit) {
        editSnapshot_ = scene_.serialize();
    }
    simMode_ = SimulationMode::Playing;
    log("INFO", "Simulation started (Edit state snapshot saved).");
    return true;
}

bool EditorShell::pause() {
    if (simMode_ != SimulationMode::Playing) return false;
    simMode_ = SimulationMode::Paused;
    log("INFO", "Simulation paused.");
    return true;
}

bool EditorShell::stop() {
    if (simMode_ == SimulationMode::Edit) return false;
    const bool restored = !editSnapshot_.empty() && scene_.deserialize(editSnapshot_);
    editSnapshot_.clear();
    editor_.clearSelection();
    simMode_ = SimulationMode::Edit;
    log(restored ? "INFO" : "WARN",
        restored ? "Simulation stopped; Edit scene restored." : "Simulation stopped without snapshot.");
    return restored;
}

bool EditorShell::tick(float dt) {
    if (simMode_ != SimulationMode::Playing) return false;
    physics_.fixedStep(scene_.entities(), dt);
    return true;
}

AIActionResult EditorShell::sendAIChat(const std::string& prompt, bool userConfirmed) {
    chat_.push_back({"User", prompt, true});
    if (simMode_ != SimulationMode::Edit) {
        const std::string msg = "Stop the simulation before asking NEXUS AI to edit the scene.";
        chat_.push_back({"NEXUS AI", msg, false});
        log("WARN", msg);
        return {false, msg, {}};
    }
    const AIActionResult res = ai_.executeNaturalCommand(prompt, userConfirmed);
    chat_.push_back({"NEXUS AI", res.message, res.ok});
    log(res.ok ? "INFO" : "WARN", "AI: " + res.message);
    return res;
}

bool EditorShell::undoFromAI() {
    if (simMode_ != SimulationMode::Edit) {
        log("WARN", "Cannot undo while simulation is running.");
        return false;
    }
    const bool ok = editor_.undo();
    const std::string msg = ok ? "Last change undone." : "Nothing to undo.";
    chat_.push_back({"NEXUS AI", msg, ok});
    log(ok ? "INFO" : "WARN", msg);
    return ok;
}

void EditorShell::log(const std::string& level, const std::string& message) {
    console_.push_back({level, message});
}

int EditorShell::refreshAssetBrowser(const std::string& rootDir) {
    assets_.clear();
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::exists(rootDir, ec) || !fs::is_directory(rootDir, ec)) {
        log("WARN", "Asset browser directory not found: " + rootDir);
        return 0;
    }
    for (const auto& entry : fs::recursive_directory_iterator(rootDir, ec)) {
        if (ec || !entry.is_regular_file(ec)) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        std::string cat = "Other";
        if (ext == ".glb" || ext == ".gltf" || ext == ".bin" || ext == ".obj") cat = "Model";
        else if (ext == ".ppm" || ext == ".bmp" || ext == ".png" || ext == ".jpg" || ext == ".jpeg") cat = "Texture";
        else if (ext == ".nxscene") cat = "Scene";
        else if (ext == ".vert" || ext == ".frag" || ext == ".spv") cat = "Shader";
        assets_.push_back({entry.path().generic_string(), cat, entry.file_size(ec)});
    }
    std::sort(assets_.begin(), assets_.end(),
              [](const AssetBrowserEntry& a, const AssetBrowserEntry& b) { return a.path < b.path; });
    log("INFO", "Asset browser scanned " + std::to_string(assets_.size()) + " file(s) in " + rootDir);
    return static_cast<int>(assets_.size());
}

int EditorShell::selectAtViewportPixel(float px, float py, int width, int height) {
    const Ray ray = ViewportPicker::screenToRay(px, py, width, height, camera_);
    const PickResult hit = ViewportPicker::pickEntity(ray, scene_);
    if (!hit.hit()) {
        editor_.clearSelection();
        log("INFO", "Viewport click missed all entities.");
        return -1;
    }
    editor_.selectEntity(hit.entityId);
    const Entity* e = editor_.selectedEntity();
    log("INFO", "Viewport picked entity '" + (e ? e->name : std::string("?")) + "' at dist=" + std::to_string(hit.distance));
    return hit.entityId;
}

void EditorShell::orbitViewportCamera(float deltaYawRadians, float deltaPitchRadians) {
    const Entity* sel = editor_.selectedEntity();
    const Vec3 pivot = sel ? sel->transform.position : Vec3{0.0f, 1.0f, 0.0f};
    camera_.orbitAround(pivot, deltaYawRadians, deltaPitchRadians, camera_.followDistance);
}

void EditorShell::zoomViewportCamera(float deltaDistance) {
    const Entity* sel = editor_.selectedEntity();
    const Vec3 pivot = sel ? sel->transform.position : Vec3{0.0f, 1.0f, 0.0f};
    camera_.zoom(pivot, deltaDistance);
}

bool EditorShell::renderViewportPPM(const std::string& path, int width, int height) const {
    SoftwarePreview preview(width, height);
    RenderSettings fallback{};
    const RenderSettings* rs = renderSettings_ ? renderSettings_ : &fallback;
    preview.renderScene(scene_, camera_, terrain_, rs);
    return preview.savePPM(path);
}

std::string EditorShell::formatPanelSummary() const {
    std::ostringstream os;
    os << "[Mode: " << simulationModeName() << "] "
       << "Hierarchy=" << editor_.listHierarchy().size()
       << " Selected=" << (editor_.selectedEntity() ? editor_.selectedEntity()->name : "none")
       << " Chat=" << chat_.size()
       << " Console=" << console_.size();
    return os.str();
}

} // namespace nexus
