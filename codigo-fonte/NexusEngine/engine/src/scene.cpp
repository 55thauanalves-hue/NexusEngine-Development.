#include "nexus/scene/scene.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace nexus {

Entity& Scene::createEntity(const std::string& name) {
    Entity e{};
    e.id = nextId_++;
    e.name = name;
    entities_.push_back(e);
    return entities_.back();
}

Entity* Scene::findEntity(int id) {
    for (auto& e : entities_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

const Entity* Scene::findEntity(int id) const {
    for (const auto& e : entities_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

Entity* Scene::findEntityByName(const std::string& name) {
    for (auto& e : entities_) {
        if (e.name == name) return &e;
    }
    return nullptr;
}

bool Scene::removeEntity(int id) {
    auto it = std::remove_if(entities_.begin(), entities_.end(),
                             [id](const Entity& e) { return e.id == id; });
    if (it == entities_.end()) return false;
    entities_.erase(it, entities_.end());
    return true;
}

void Scene::clear() {
    entities_.clear();
    nextId_ = 1;
}

std::string Scene::serialize() const {
    std::ostringstream out;
    out << "NEXUS_SCENE 3\n";
    out << "NEXT_ID " << nextId_ << "\n";
    for (const auto& e : entities_) {
        out << "ENTITY " << e.id
            << " " << (e.name.empty() ? "Entity" : e.name)
            << " " << (e.tag.empty() ? "default" : e.tag)
            << " " << (e.active ? 1 : 0)
            << " " << static_cast<int>(e.collider)
            << " " << e.transform.position.x << " " << e.transform.position.y << " " << e.transform.position.z
            << " " << e.transform.rotation.x << " " << e.transform.rotation.y << " " << e.transform.rotation.z
            << " " << e.transform.scale.x << " " << e.transform.scale.y << " " << e.transform.scale.z
            << " " << e.velocity.x << " " << e.velocity.y << " " << e.velocity.z
            << " " << e.halfExtents.x << " " << e.halfExtents.y << " " << e.halfExtents.z
            << " " << e.sphereRadius
            << " " << e.mass << " " << e.restitution << " " << e.friction << " " << e.linearDrag
            << " " << (e.useGravity ? 1 : 0) << " " << (e.isStatic ? 1 : 0)
            << " " << (e.meshName.empty() ? "cube" : e.meshName)
            << " " << e.material.albedo.x << " " << e.material.albedo.y << " " << e.material.albedo.z
            << " " << e.material.metallic << " " << e.material.roughness << " " << e.material.ao
            << " " << e.material.emissive.x << " " << e.material.emissive.y << " " << e.material.emissive.z
            << "\n";
    }
    return out.str();
}

bool Scene::deserialize(const std::string& data) {
    std::istringstream in(data);
    std::string header;
    int version = 0;
    if (!(in >> header >> version) || header != "NEXUS_SCENE" || (version != 2 && version != 3)) {
        return false;
    }

    std::vector<Entity> loaded;
    int maxId = 0;
    int parsedNextId = 1;
    std::string token;
    while (in >> token) {
        if (token == "NEXT_ID") {
            in >> parsedNextId;
        } else if (token == "ENTITY") {
            Entity e{};
            int activeInt = 1, gravInt = 1, staticInt = 0, colliderInt = 0;
            if (version == 3) {
                if (!(in >> e.id >> e.name >> e.tag >> activeInt >> colliderInt
                         >> e.transform.position.x >> e.transform.position.y >> e.transform.position.z
                         >> e.transform.rotation.x >> e.transform.rotation.y >> e.transform.rotation.z
                         >> e.transform.scale.x >> e.transform.scale.y >> e.transform.scale.z
                         >> e.velocity.x >> e.velocity.y >> e.velocity.z
                         >> e.halfExtents.x >> e.halfExtents.y >> e.halfExtents.z
                         >> e.sphereRadius
                         >> e.mass >> e.restitution >> e.friction >> e.linearDrag
                         >> gravInt >> staticInt
                         >> e.meshName
                         >> e.material.albedo.x >> e.material.albedo.y >> e.material.albedo.z
                         >> e.material.metallic >> e.material.roughness >> e.material.ao
                         >> e.material.emissive.x >> e.material.emissive.y >> e.material.emissive.z)) {
                    return false;
                }
                e.collider = static_cast<ColliderType>(std::clamp(colliderInt, 0, 2));
            } else {
                // Backwards-compatible load for NEXUS_SCENE 2
                if (!(in >> e.id >> e.name >> activeInt
                         >> e.transform.position.x >> e.transform.position.y >> e.transform.position.z
                         >> e.transform.rotation.x >> e.transform.rotation.y >> e.transform.rotation.z
                         >> e.transform.scale.x >> e.transform.scale.y >> e.transform.scale.z
                         >> e.velocity.x >> e.velocity.y >> e.velocity.z
                         >> e.halfExtents.x >> e.halfExtents.y >> e.halfExtents.z
                         >> e.mass >> e.restitution >> e.friction >> e.linearDrag
                         >> gravInt >> staticInt
                         >> e.meshName
                         >> e.material.albedo.x >> e.material.albedo.y >> e.material.albedo.z
                         >> e.material.metallic >> e.material.roughness)) {
                    return false;
                }
            }
            e.active = (activeInt != 0);
            e.useGravity = (gravInt != 0);
            e.isStatic = (staticInt != 0);
            if (e.id > maxId) maxId = e.id;
            loaded.push_back(e);
        } else {
            return false;
        }
    }

    entities_ = std::move(loaded);
    nextId_ = std::max(parsedNextId, maxId + 1);
    return true;
}

bool Scene::saveToFile(const std::string& path) const {
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << serialize();
    return file.good();
}

bool Scene::loadFromFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    std::ostringstream ss;
    ss << file.rdbuf();
    return deserialize(ss.str());
}

} // namespace nexus
