#pragma once
#include "nexus/core/entity.hpp"
#include "nexus/math/vec3.hpp"
#include <string>

namespace nexus {

enum class AnimationState {
    Idle = 0,
    Walk = 1,
    Run = 2,
    Jump = 3,
    Fall = 4
};

// Mobile touch / desktop unified input state for character control.
struct CharacterInput {
    float moveForward{0.0f}; // -1..1 (touch virtual stick or W/S)
    float moveRight{0.0f};   // -1..1 (touch virtual stick or A/D)
    float lookYawDelta{0.0f};
    float lookPitchDelta{0.0f};
    bool jumpPressed{false};
    bool runHeld{false};
};

class CharacterController {
public:
    float walkSpeed{4.2f};
    float runSpeed{7.5f};
    float jumpSpeed{6.2f};
    float groundAccel{22.0f};
    float airAccel{6.0f};

    void update(Entity& entity, const CharacterInput& input, float cameraYawRadians, float dt);

    AnimationState animState() const { return state_; }
    float animPhase() const { return animPhase_; }
    std::string animStateName() const;

    // Simple procedural vertical walk-bob offset for camera or character mesh.
    float walkBobOffset() const;

private:
    AnimationState state_{AnimationState::Idle};
    float animPhase_{0.0f};
};

} // namespace nexus
