#pragma once
#include "nexus/render/camera.hpp"
#include "nexus/scene/scene.hpp"
#include <string>
#include <vector>

namespace nexus {

enum class GizmoMode {
    Translate = 0,
    Rotate = 1,
    Scale = 2
};

struct HierarchyEntry {
    int id{0};
    std::string name;
    std::string tag;
    std::string meshName;
    bool selected{false};
};

// Cross-platform visual editor state (UI-agnostic core ready for Dear ImGui / Vulkan viewport).
// Manages object hierarchy, selection, transform gizmos (Move/Rotate/Scale), property inspection,
// bounded Undo/Redo snapshots, creation/deletion, viewport camera mode, and scene save/load.
class EditorState {
public:
    static constexpr std::size_t kMaxHistory = 32;

    explicit EditorState(Scene& scene, Camera& viewportCamera);

    std::vector<HierarchyEntry> listHierarchy() const;
    bool selectEntity(int id);
    void clearSelection();
    int selectedId() const { return selectedId_; }
    Entity* selectedEntity();
    const Entity* selectedEntity() const;

    Entity& createObject(const std::string& name, const std::string& meshName, const Vec3& position);
    bool deleteSelected();

    bool setSelectedPosition(const Vec3& pos);
    bool setSelectedRotation(const Vec3& eulerRadians);
    bool setSelectedScale(const Vec3& scale);
    bool setSelectedMaterial(const MaterialRef& mat);

    void setGizmoMode(GizmoMode mode) { gizmoMode_ = mode; }
    GizmoMode gizmoMode() const { return gizmoMode_; }
    bool applyGizmoDelta(const Vec3& delta);

    void setViewportCameraMode(CameraMode mode) { camera_.mode = mode; }
    CameraMode viewportCameraMode() const { return camera_.mode; }

    void pushUndoSnapshot();
    bool undo();
    bool redo();
    std::size_t undoDepth() const { return undoStack_.size(); }
    std::size_t redoDepth() const { return redoStack_.size(); }

    bool saveScene(const std::string& path) const;
    bool loadScene(const std::string& path);

private:
    Scene& scene_;
    Camera& camera_;
    int selectedId_{-1};
    GizmoMode gizmoMode_{GizmoMode::Translate};
    std::vector<std::string> undoStack_;
    std::vector<std::string> redoStack_;
};

} // namespace nexus
