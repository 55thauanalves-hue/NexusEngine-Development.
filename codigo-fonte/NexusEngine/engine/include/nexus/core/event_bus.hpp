#pragma once
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace nexus {

enum class EventType {
    EntityCreated,
    EntityDestroyed,
    Collision,
    TriggerEnter,
    TriggerStay,
    TriggerExit,
    SceneLoaded,
    SceneSaved
};

struct EngineEvent {
    EventType type{EventType::Collision};
    int entityA{0};
    int entityB{0};
    std::string message;
};

class EventBus {
public:
    using Handler = std::function<void(const EngineEvent&)>;

    void subscribe(EventType type, Handler handler) {
        handlers_[static_cast<int>(type)].push_back(std::move(handler));
    }

    void publish(const EngineEvent& event) const {
        auto it = handlers_.find(static_cast<int>(event.type));
        if (it == handlers_.end()) return;
        for (const auto& fn : it->second) {
            if (fn) fn(event);
        }
    }

    void clear() { handlers_.clear(); }

private:
    std::unordered_map<int, std::vector<Handler>> handlers_;
};

} // namespace nexus
