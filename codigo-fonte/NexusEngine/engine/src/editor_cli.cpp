#include "nexus/editor/editor_cli.hpp"
#include "nexus/render/world_builder.hpp"
#include <sstream>

namespace nexus {

EditorCLI::EditorCLI(Scene& scene, PhysicsWorld& physics, NexusAI& ai,
                     Terrain* terrain, RenderSettings* renderSettings)
    : scene_(scene), physics_(physics), ai_(ai), terrain_(terrain), renderSettings_(renderSettings) {}

std::string EditorCLI::executeCommand(const std::string& commandLine) {
    std::istringstream in(commandLine);
    std::string cmd;
    if (!(in >> cmd)) return "Empty command.";

    if (cmd == "list") {
        std::ostringstream out;
        out << "Entities (" << scene_.count() << "):\n";
        for (const auto& e : scene_.entities()) {
            out << "  #" << e.id << " " << e.name
                << " [" << e.meshName << "/" << (e.collider == ColliderType::Sphere ? "sphere" : "box") << "]"
                << " pos=(" << e.transform.position.x << ", "
                << e.transform.position.y << ", "
                << e.transform.position.z << ")"
                << " static=" << (e.isStatic ? "yes" : "no")
                << " grounded=" << (e.grounded ? "yes" : "no") << "\n";
        }
        return out.str();
    }
    if (cmd == "inspect") {
        int id = 0;
        if (!(in >> id)) return "Usage: inspect <id>";
        const auto* e = scene_.findEntity(id);
        if (!e) return "Entity not found.";
        std::ostringstream out;
        out << "Entity #" << e->id << " (" << e->name << ", tag=" << e->tag << ")\n"
            << "  pos=(" << e->transform.position.x << ", " << e->transform.position.y << ", " << e->transform.position.z << ")\n"
            << "  scale=(" << e->transform.scale.x << ", " << e->transform.scale.y << ", " << e->transform.scale.z << ")\n"
            << "  mesh=" << e->meshName << " mass=" << e->mass << " grounded=" << (e->grounded ? "yes" : "no") << "\n";
        return out.str();
    }
    if (cmd == "spawn") {
        std::string name = "Entity";
        float x = 0.0f, y = 2.0f, z = 0.0f;
        in >> name >> x >> y >> z;
        Entity& e = scene_.createEntity(name);
        e.transform.position = {x, y, z};
        return "Spawned #" + std::to_string(e.id) + " " + e.name;
    }
    if (cmd == "move") {
        int id = 0;
        float x = 0, y = 0, z = 0;
        if (!(in >> id >> x >> y >> z)) return "Usage: move <id> <x> <y> <z>";
        auto* e = scene_.findEntity(id);
        if (!e) return "Entity not found.";
        e->transform.position = {x, y, z};
        return "Moved #" + std::to_string(id);
    }
    if (cmd == "scale") {
        int id = 0;
        float sx = 1, sy = 1, sz = 1;
        if (!(in >> id >> sx >> sy >> sz)) return "Usage: scale <id> <sx> <sy> <sz>";
        auto* e = scene_.findEntity(id);
        if (!e) return "Entity not found.";
        e->transform.scale = {sx, sy, sz};
        return "Scaled #" + std::to_string(id);
    }
    if (cmd == "color") {
        int id = 0;
        float r = 1, g = 1, b = 1;
        if (!(in >> id >> r >> g >> b)) return "Usage: color <id> <r> <g> <b>";
        auto* e = scene_.findEntity(id);
        if (!e) return "Entity not found.";
        e->material.albedo = {r, g, b};
        return "Updated color #" + std::to_string(id);
    }
    if (cmd == "mesh") {
        int id = 0;
        std::string m;
        if (!(in >> id >> m)) return "Usage: mesh <id> <cube|sphere|tree|rock|house>";
        auto* e = scene_.findEntity(id);
        if (!e) return "Entity not found.";
        e->meshName = m;
        return "Updated mesh #" + std::to_string(id) + " -> " + m;
    }
    if (cmd == "collider") {
        int id = 0;
        std::string type;
        if (!(in >> id >> type)) return "Usage: collider <id> <box|sphere>";
        auto* e = scene_.findEntity(id);
        if (!e) return "Entity not found.";
        e->collider = (type == "sphere") ? ColliderType::Sphere : ColliderType::Box;
        return "Updated collider #" + std::to_string(id) + " -> " + type;
    }
    if (cmd == "scatter") {
        if (!terrain_) return "No terrain attached.";
        std::string kind;
        int count = 5;
        if (!(in >> kind >> count)) return "Usage: scatter <trees|rocks> <count>";
        if (kind == "trees") return "Placed " + std::to_string(WorldBuilder::scatterTrees(scene_, *terrain_, count)) + " trees.";
        if (kind == "rocks") return "Placed " + std::to_string(WorldBuilder::scatterRocks(scene_, *terrain_, count)) + " rocks.";
        return "Unknown scatter type: " + kind;
    }
    if (cmd == "quality") {
        if (!renderSettings_) return "No RenderSettings attached.";
        std::string q;
        in >> q;
        if (q == "low") renderSettings_->applyPreset(QualityPreset::Low);
        else if (q == "high") renderSettings_->applyPreset(QualityPreset::High);
        else renderSettings_->applyPreset(QualityPreset::Medium);
        return "Quality preset set to: " + q;
    }
    if (cmd == "delete") {
        int id = 0;
        if (!(in >> id)) return "Usage: delete <id>";
        return scene_.removeEntity(id) ? "Deleted entity #" + std::to_string(id) : "Entity not found.";
    }
    if (cmd == "step") {
        int frames = 1;
        in >> frames;
        for (int i = 0; i < frames; ++i) {
            physics_.step(scene_.entities(), 1.0f / 60.0f);
        }
        return "Stepped physics " + std::to_string(frames) + " frame(s).";
    }
    if (cmd == "stats") {
        std::ostringstream out;
        std::size_t estTris = terrain_ ? static_cast<std::size_t>((terrain_->resolution() - 1) * (terrain_->resolution() - 1) * 2) : 0;
        for (const auto& e : scene_.entities()) {
            if (e.meshName == "sphere") estTris += 280;
            else if (e.meshName == "tree") estTris += 84;
            else if (e.meshName == "rock") estTris += 96;
            else if (e.meshName == "house") estTris += 28;
            else estTris += 12;
        }
        out << "Scene stats: entities=" << scene_.count() << ", estimated_tris=" << estTris << "\n";
        return out.str();
    }
    if (cmd == "save") {
        std::string path = "scene.nxscene";
        in >> path;
        return scene_.saveToFile(path) ? "Saved " + path : "Failed to save " + path;
    }
    if (cmd == "load") {
        std::string path = "scene.nxscene";
        in >> path;
        return scene_.loadFromFile(path) ? "Loaded " + path : "Failed to load " + path;
    }
    if (cmd == "ai_history") {
        return ai_.formatHistory();
    }
    if (cmd == "ai_diagnose") {
        auto rep = ai_.runDiagnostics(scene_, terrain_);
        std::ostringstream out;
        out << "Diagnostics: " << rep.issueCount << " issue(s).\n";
        for (const auto& f : rep.findings) out << "  - " << f << "\n";
        return out.str();
    }
    if (cmd == "ai_prompt") {
        std::string rest;
        std::getline(in, rest);
        auto res = ai_.generateSceneFromPrompt(rest, scene_, terrain_);
        return res.message;
    }
    return "Unknown command: " + cmd;
}

} // namespace nexus
