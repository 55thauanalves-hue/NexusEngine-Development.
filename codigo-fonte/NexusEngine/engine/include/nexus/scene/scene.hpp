#pragma once
#include "nexus/core/entity.hpp"
#include <string>
#include <vector>

namespace nexus {

class Scene {
public:
    Entity& createEntity(const std::string& name = "Entity");
    Entity* findEntity(int id);
    const Entity* findEntity(int id) const;
    Entity* findEntityByName(const std::string& name);
    bool removeEntity(int id);
    void clear();

    std::vector<Entity>& entities() { return entities_; }
    const std::vector<Entity>& entities() const { return entities_; }
    std::size_t count() const { return entities_.size(); }

    // Simple human-readable .nxscene serialization (no external dependencies).
    std::string serialize() const;
    bool deserialize(const std::string& data);
    bool saveToFile(const std::string& path) const;
    bool loadFromFile(const std::string& path);

private:
    int nextId_{1};
    std::vector<Entity> entities_;
};

} // namespace nexus
