#pragma once
#include "nexus/core/entity.hpp"
#include "nexus/core/event_bus.hpp"
#include "nexus/render/terrain.hpp"
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

namespace nexus {

struct PhysicsSettings {
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    float groundY{0.0f};
    float defaultRestitution{0.0f};
    float fixedStepSeconds{1.0f / 60.0f};
    float maxFrameSeconds{1.0f / 20.0f};
    int solverIterations{4};
    int maxSubsteps{4};              // Anti-tunneling substeps for fast bodies
    bool enableGroundPlane{true};
};

struct Ray {
    Vec3 origin{0.0f, 0.0f, 0.0f};
    Vec3 direction{0.0f, 0.0f, -1.0f};
};

struct RaycastHit {
    bool hit{false};
    int entityId{0};
    float distance{0.0f};
    Vec3 point{0.0f, 0.0f, 0.0f};
    Vec3 normal{0.0f, 0.0f, 0.0f};
};

class PhysicsWorld {
public:
    explicit PhysicsWorld(PhysicsSettings settings = {});

    void setTerrain(const Terrain* terrain) { terrain_ = terrain; }
    void setEventBus(EventBus* bus) { eventBus_ = bus; }
    const PhysicsSettings& settings() const { return settings_; }

    void step(std::vector<Entity>& entities, float deltaSeconds);
    void fixedStep(std::vector<Entity>& entities, float dt);
    void resetTriggerState();

    static RaycastHit raycast(const std::vector<Entity>& entities, const Ray& ray, float maxDistance = 1000.0f);

private:
    float sampleSupportHeight(float x, float z) const;
    void resolveGround(Entity& e);
    void resolvePair(Entity& a, Entity& b, std::set<std::pair<int, int>>& activeTriggers);
    void dispatchTriggerEvents(const std::set<std::pair<int, int>>& currTriggers);

    PhysicsSettings settings_;
    const Terrain* terrain_{nullptr};
    EventBus* eventBus_{nullptr};
    float accumulator_{0.0f};
    std::set<std::pair<int, int>> prevTriggerPairs_;
};

} // namespace nexus
