#include "nexus/ai/ai_editor_bridge.hpp"
#include "nexus/render/world_builder.hpp"
#include <algorithm>
#include <cctype>

namespace nexus {

namespace {
std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool containsAny(const std::string& haystack, const std::vector<std::string>& needles) {
    for (const auto& n : needles) {
        if (haystack.find(n) != std::string::npos) return true;
    }
    return false;
}
} // namespace

AIEditorBridge::AIEditorBridge(NexusAI& ai, EditorState& editor, Scene& scene,
                               const Terrain* terrain, RenderSettings* renderSettings)
    : ai_(ai), editor_(editor), scene_(scene), terrain_(terrain), renderSettings_(renderSettings) {}

AIActionResult AIEditorBridge::createObject(const std::string& name, const std::string& meshName, const Vec3& position) {
    if (!ai_.hasPermission(AIPermission::EditCode)) {
        const std::string msg = "Permission denied: EditCode required to create objects.";
        log_.push_back({"createObject:" + name, false, false, msg});
        return {false, msg, {}};
    }
    Entity& e = editor_.createObject(name, meshName, position);
    const std::string msg = "Created entity '" + e.name + "' (id=" + std::to_string(e.id) + ").";
    log_.push_back({"createObject:" + name, true, true, msg});
    return {true, msg, {}};
}

AIActionResult AIEditorBridge::deleteSelected(bool userConfirmed) {
    if (!ai_.hasPermission(AIPermission::EditCode)) {
        const std::string msg = "Permission denied: EditCode required to delete objects.";
        log_.push_back({"deleteSelected", false, false, msg});
        return {false, msg, {}};
    }
    if (!userConfirmed) {
        const std::string msg = "Confirmation required before deleting the selected entity.";
        log_.push_back({"deleteSelected", true, false, msg});
        return {false, msg, {}};
    }
    const Entity* sel = editor_.selectedEntity();
    const std::string targetName = sel ? sel->name : "none";
    const bool ok = editor_.deleteSelected();
    const std::string msg = ok ? ("Deleted entity '" + targetName + "'.") : "No entity selected to delete.";
    log_.push_back({"deleteSelected:" + targetName, true, ok, msg});
    return {ok, msg, {}};
}

AIActionResult AIEditorBridge::moveSelected(const Vec3& newPos) {
    if (!ai_.hasPermission(AIPermission::EditCode)) {
        const std::string msg = "Permission denied: EditCode required to move objects.";
        log_.push_back({"moveSelected", false, false, msg});
        return {false, msg, {}};
    }
    const bool ok = editor_.setSelectedPosition(newPos);
    const std::string msg = ok ? "Updated selected entity position." : "No entity selected to move.";
    log_.push_back({"moveSelected", true, ok, msg});
    return {ok, msg, {}};
}

AIActionResult AIEditorBridge::saveScene(const std::string& path) {
    if (!ai_.hasPermission(AIPermission::CreateFiles)) {
        const std::string msg = "Permission denied: CreateFiles required to save scenes.";
        log_.push_back({"saveScene:" + path, false, false, msg});
        return {false, msg, {}};
    }
    const bool ok = editor_.saveScene(path);
    const std::string msg = ok ? ("Saved scene to " + path) : ("Failed to save scene to " + path);
    log_.push_back({"saveScene:" + path, true, ok, msg});
    return {ok, msg, {}};
}

AIDiagnosticReport AIEditorBridge::diagnoseScene() const {
    AIDiagnosticReport report{};
    for (const auto& e : scene_.entities()) {
        if (e.meshName.empty()) {
            ++report.issueCount;
            report.findings.push_back("Entity '" + e.name + "' has no meshName assigned.");
            report.suggestions.push_back("Assign a valid mesh or loaded GLB/glTF model key.");
        }
        if (terrain_) {
            const float gy = terrain_->sampleHeight(e.transform.position.x, e.transform.position.z);
            if (e.transform.position.y < gy - 1.5f) {
                ++report.issueCount;
                report.findings.push_back("Entity '" + e.name + "' is below terrain height.");
                report.suggestions.push_back("Snap '" + e.name + "' Y position to terrain.sampleHeight(x, z).");
            }
        }
    }
    return report;
}

AIActionResult AIEditorBridge::executeNaturalCommand(const std::string& prompt, bool userConfirmed) {
    const std::string p = toLowerAscii(prompt);
    const float offsetX = 2.0f + static_cast<float>(spawnCounter_ % 4) * 1.6f;
    const float offsetZ = -2.0f - static_cast<float>(spawnCounter_ / 4) * 1.6f;
    const float groundY = terrain_ ? terrain_->sampleHeight(offsetX, offsetZ) : 0.0f;

    if (containsAny(p, {"diagnosticar", "diagnostico", "diagnose", "check"})) {
        const auto rep = diagnoseScene();
        const std::string msg = "Diagnostics complete: " + std::to_string(rep.issueCount) + " issue(s).";
        log_.push_back({"nl:" + prompt, true, true, msg});
        return {true, msg, {}};
    }
    if (containsAny(p, {"desfazer", "undo", "voltar"})) {
        if (!ai_.hasPermission(AIPermission::EditCode)) {
            const std::string msg = "Permission denied: EditCode required to undo.";
            log_.push_back({"nl:" + prompt, false, false, msg});
            return {false, msg, {}};
        }
        const bool ok = editor_.undo();
        const std::string msg = ok ? "Undid last editor change." : "Nothing to undo.";
        log_.push_back({"nl:" + prompt, true, ok, msg});
        return {ok, msg, {}};
    }
    if (containsAny(p, {"excluir", "deletar", "remover", "delete", "remove"})) {
        return deleteSelected(userConfirmed);
    }

    // "Adicione colisão nas pedras."
    if (containsAny(p, {"colisao", "colisão", "collision"}) && containsAny(p, {"pedra", "rocha", "rock"})) {
        if (!ai_.hasPermission(AIPermission::EditCode)) {
            const std::string msg = "Permission denied: EditCode required to modify rock colliders.";
            log_.push_back({"nl:" + prompt, false, false, msg});
            return {false, msg, {}};
        }
        editor_.pushUndoSnapshot();
        int updated = 0;
        for (auto& e : scene_.entities()) {
            if (e.tag == "rock" || e.meshName == "rock") {
                e.isStatic = true;
                e.isTrigger = false;
                e.collider = ColliderType::Sphere;
                if (e.sphereRadius <= 0.0f) e.sphereRadius = 0.75f;
                ++updated;
            }
        }
        const std::string msg = "Enabled solid sphere collision on " + std::to_string(updated) + " rock(s).";
        log_.push_back({"nl:" + prompt, true, true, msg});
        return {true, msg, {}};
    }

    // "Adicione uma iluminação noturna."
    if (containsAny(p, {"noturna", "noite", "night"})) {
        if (!ai_.hasPermission(AIPermission::EditCode)) {
            const std::string msg = "Permission denied: EditCode required to change lighting.";
            log_.push_back({"nl:" + prompt, false, false, msg});
            return {false, msg, {}};
        }
        if (!renderSettings_) {
            const std::string msg = "No RenderSettings attached to AIEditorBridge.";
            log_.push_back({"nl:" + prompt, true, false, msg});
            return {false, msg, {}};
        }
        renderSettings_->skyHorizonColor = {0.06f, 0.09f, 0.18f};
        renderSettings_->skyZenithColor = {0.01f, 0.02f, 0.07f};
        renderSettings_->groundAmbientColor = {0.04f, 0.05f, 0.08f};
        renderSettings_->fogColor = {0.05f, 0.07f, 0.14f};
        renderSettings_->fogDensity = 0.024f;
        renderSettings_->enableFog = true;
        renderSettings_->sun.color = {0.55f, 0.68f, 1.0f};
        renderSettings_->sun.intensity = 0.65f;
        renderSettings_->sun.direction = {-0.35f, -0.55f, -0.45f};
        renderSettings_->pointLights.push_back({{0.0f, 2.5f, 1.5f}, {1.0f, 0.72f, 0.35f}, 9.0f, 18.0f});
        const std::string msg = "Applied night lighting (moon + cool fog + warm lantern).";
        log_.push_back({"nl:" + prompt, true, true, msg});
        return {true, msg, {}};
    }

    // "Melhore a iluminação da cena."
    if (containsAny(p, {"melhore", "improve"}) && containsAny(p, {"iluminacao", "iluminação", "luz", "light"})) {
        if (!ai_.hasPermission(AIPermission::EditCode)) {
            const std::string msg = "Permission denied: EditCode required to improve lighting.";
            log_.push_back({"nl:" + prompt, false, false, msg});
            return {false, msg, {}};
        }
        if (!renderSettings_) {
            const std::string msg = "No RenderSettings attached to AIEditorBridge.";
            log_.push_back({"nl:" + prompt, true, false, msg});
            return {false, msg, {}};
        }
        renderSettings_->applyPreset(QualityPreset::High);
        renderSettings_->sun.intensity = 3.0f;
        renderSettings_->pointLights.push_back({{2.5f, 3.5f, 2.5f}, {1.0f, 0.90f, 0.76f}, 8.0f, 18.0f});
        const std::string msg = "Improved scene lighting (High preset + warm key light).";
        log_.push_back({"nl:" + prompt, true, true, msg});
        return {true, msg, {}};
    }

    if (containsAny(p, {"luz", "light", "iluminacao", "iluminação"})) {
        if (!ai_.hasPermission(AIPermission::EditCode)) {
            const std::string msg = "Permission denied: EditCode required to add lights.";
            log_.push_back({"nl:" + prompt, false, false, msg});
            return {false, msg, {}};
        }
        if (!renderSettings_) {
            const std::string msg = "No RenderSettings attached to AIEditorBridge.";
            log_.push_back({"nl:" + prompt, true, false, msg});
            return {false, msg, {}};
        }
        renderSettings_->pointLights.push_back({{offsetX, groundY + 3.0f, offsetZ}, {1.0f, 0.90f, 0.72f}, 7.0f, 16.0f});
        ++spawnCounter_;
        const std::string msg = "Added point light to scene.";
        log_.push_back({"nl:" + prompt, true, true, msg});
        return {true, msg, {}};
    }

    // "Crie uma casa abandonada."
    if (containsAny(p, {"casa", "house"})) {
        const bool abandoned = containsAny(p, {"abandonada", "abandoned", "velha", "old"});
        const std::string name = (abandoned ? "AI_AbandonedHouse_" : "AI_House_") + std::to_string(++spawnCounter_);
        const auto res = createObject(name, "house", {offsetX, groundY + 1.0f, offsetZ});
        if (res.ok) {
            if (auto* e = editor_.selectedEntity()) {
                e->tag = abandoned ? "abandoned_building" : "building";
                e->isStatic = true;
                e->collider = ColliderType::Box;
                e->halfExtents = {1.05f, 1.0f, 1.05f};
                e->material.albedo = abandoned ? Vec3{0.34f, 0.33f, 0.28f} : Vec3{0.82f, 0.76f, 0.66f};
                e->material.roughness = abandoned ? 0.95f : 0.75f;
            }
        }
        return res;
    }

    // "Coloque árvores ao redor do terreno."
    if (containsAny(p, {"arvores", "árvores", "trees"}) && terrain_) {
        if (!ai_.hasPermission(AIPermission::EditCode)) {
            const std::string msg = "Permission denied: EditCode required to scatter trees.";
            log_.push_back({"nl:" + prompt, false, false, msg});
            return {false, msg, {}};
        }
        editor_.pushUndoSnapshot();
        const int added = WorldBuilder::scatterTrees(scene_, *terrain_, 6, 5.0f, 9001u + static_cast<unsigned int>(spawnCounter_++));
        const std::string msg = "Scattered " + std::to_string(added) + " trees around the terrain.";
        log_.push_back({"nl:" + prompt, true, true, msg});
        return {true, msg, {}};
    }

    if (containsAny(p, {"arvore", "árvore", "tree"})) {
        const auto res = createObject("AI_Tree_" + std::to_string(++spawnCounter_), "tree", {offsetX, groundY + 0.95f, offsetZ});
        if (res.ok) {
            if (auto* e = editor_.selectedEntity()) {
                e->tag = "vegetation";
                e->isStatic = true;
                e->collider = ColliderType::Box;
                e->halfExtents = {0.32f, 1.0f, 0.32f};
                e->material.albedo = {0.16f, 0.48f, 0.18f};
            }
        }
        return res;
    }
    if (containsAny(p, {"pedra", "rocha", "rock"})) {
        const auto res = createObject("AI_Rock_" + std::to_string(++spawnCounter_), "rock", {offsetX, groundY + 0.4f, offsetZ});
        if (res.ok) {
            if (auto* e = editor_.selectedEntity()) {
                e->tag = "rock";
                e->isStatic = true;
                e->collider = ColliderType::Sphere;
                e->material.albedo = {0.48f, 0.47f, 0.45f};
            }
        }
        return res;
    }
    if (containsAny(p, {"personagem", "player", "heroi", "herói", "character"})) {
        const auto res = createObject("AI_Character_" + std::to_string(++spawnCounter_), "humanoid", {0.0f, groundY + 0.90f, 0.0f});
        if (res.ok) {
            if (auto* e = editor_.selectedEntity()) {
                e->tag = "player";
                e->collider = ColliderType::Capsule;
                e->capsuleRadius = 0.35f;
                e->capsuleHalfHeight = 0.55f;
                e->transform.scale = {1.0f, 1.0f, 1.0f};
                e->material.albedo = {0.42f, 0.50f, 0.56f};
            }
        }
        return res;
    }
    if (containsAny(p, {"cubo", "cube", "objeto", "object", "caixa", "box"})) {
        const auto res = createObject("AI_Object_" + std::to_string(++spawnCounter_), "cube", {offsetX, groundY + 0.55f, offsetZ});
        if (res.ok) {
            if (auto* e = editor_.selectedEntity()) {
                e->material.albedo = {0.72f, 0.76f, 0.82f};
            }
        }
        return res;
    }

    const std::string msg = "Unrecognized natural-language command: " + prompt;
    log_.push_back({"nl:" + prompt, true, false, msg});
    return {false, msg, {}};
}

} // namespace nexus
