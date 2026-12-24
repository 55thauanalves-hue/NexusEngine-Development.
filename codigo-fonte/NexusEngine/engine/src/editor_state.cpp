#include "nexus/editor/editor_state.hpp"

namespace nexus {

EditorState::EditorState(Scene& scene, Camera& viewportCamera)
    : scene_(scene), camera_(viewportCamera) {}

std::vector<HierarchyEntry> EditorState::listHierarchy() const {
    std::vector<HierarchyEntry> out;
    out.reserve(scene_.entities().size());
    for (const auto& e : scene_.entities()) {
        out.push_back({e.id, e.name, e.tag, e.meshName, e.id == selectedId_});
    }
    return out;
}

bool EditorState::selectEntity(int id) {
    if (!scene_.findEntity(id)) return false;
    selectedId_ = id;
    return true;
}

void EditorState::clearSelection() {
    selectedId_ = -1;
}

Entity* EditorState::selectedEntity() {
    return selectedId_ >= 0 ? scene_.findEntity(selectedId_) : nullptr;
}

const Entity* EditorState::selectedEntity() const {
    return selectedId_ >= 0 ? scene_.findEntity(selectedId_) : nullptr;
}

void EditorState::pushUndoSnapshot() {
    if (undoStack_.size() >= kMaxHistory) {
        undoStack_.erase(undoStack_.begin());
    }
    undoStack_.push_back(scene_.serialize());
    redoStack_.clear();
}

bool EditorState::undo() {
    if (undoStack_.empty()) return false;
    redoStack_.push_back(scene_.serialize());
    const std::string snap = std::move(undoStack_.back());
    undoStack_.pop_back();
    selectedId_ = -1;
    return scene_.deserialize(snap);
}

bool EditorState::redo() {
    if (redoStack_.empty()) return false;
    undoStack_.push_back(scene_.serialize());
    const std::string snap = std::move(redoStack_.back());
    redoStack_.pop_back();
    selectedId_ = -1;
    return scene_.deserialize(snap);
}

Entity& EditorState::createObject(const std::string& name, const std::string& meshName, const Vec3& position) {
    pushUndoSnapshot();
    Entity& e = scene_.createEntity(name);
    e.meshName = meshName;
    e.transform.position = position;
    selectedId_ = e.id;
    return e;
}

bool EditorState::deleteSelected() {
    if (selectedId_ < 0) return false;
    pushUndoSnapshot();
    const bool ok = scene_.removeEntity(selectedId_);
    if (ok) selectedId_ = -1;
    return ok;
}

bool EditorState::setSelectedPosition(const Vec3& pos) {
    Entity* e = selectedEntity();
    if (!e) return false;
    pushUndoSnapshot();
    e->transform.position = pos;
    return true;
}

bool EditorState::setSelectedRotation(const Vec3& eulerRadians) {
    Entity* e = selectedEntity();
    if (!e) return false;
    pushUndoSnapshot();
    e->transform.rotation = eulerRadians;
    return true;
}

bool EditorState::setSelectedScale(const Vec3& scale) {
    Entity* e = selectedEntity();
    if (!e) return false;
    pushUndoSnapshot();
    e->transform.scale = scale;
    return true;
}

bool EditorState::setSelectedMaterial(const MaterialRef& mat) {
    Entity* e = selectedEntity();
    if (!e) return false;
    pushUndoSnapshot();
    e->material = mat;
    return true;
}

bool EditorState::applyGizmoDelta(const Vec3& delta) {
    Entity* e = selectedEntity();
    if (!e) return false;
    pushUndoSnapshot();
    switch (gizmoMode_) {
        case GizmoMode::Translate:
            e->transform.position.x += delta.x;
            e->transform.position.y += delta.y;
            e->transform.position.z += delta.z;
            break;
        case GizmoMode::Rotate:
            e->transform.rotation.x += delta.x;
            e->transform.rotation.y += delta.y;
            e->transform.rotation.z += delta.z;
            break;
        case GizmoMode::Scale:
            e->transform.scale.x += delta.x;
            e->transform.scale.y += delta.y;
            e->transform.scale.z += delta.z;
            break;
    }
    return true;
}

bool EditorState::saveScene(const std::string& path) const {
    return scene_.saveToFile(path);
}

bool EditorState::loadScene(const std::string& path) {
    pushUndoSnapshot();
    selectedId_ = -1;
    return scene_.loadFromFile(path);
}

} // namespace nexus
