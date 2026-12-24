#include "nexus/core/character.hpp"
#include <algorithm>
#include <cmath>

namespace nexus {

void CharacterController::update(Entity& entity, const CharacterInput& input, float cameraYawRadians, float dt) {
    if (!entity.active || entity.isStatic || dt <= 0.0f) return;

    const float forwardX = std::cos(cameraYawRadians);
    const float forwardZ = std::sin(cameraYawRadians);
    const float rightX = -forwardZ;
    const float rightZ = forwardX;

    Vec3 wishDir{
        forwardX * input.moveForward + rightX * input.moveRight,
        0.0f,
        forwardZ * input.moveForward + rightZ * input.moveRight
    };
    const float wishMag = wishDir.length();
    if (wishMag > 1.0f) wishDir = wishDir * (1.0f / wishMag);

    const float targetSpeed = input.runHeld ? runSpeed : walkSpeed;
    const float desiredVX = wishDir.x * targetSpeed;
    const float desiredVZ = wishDir.z * targetSpeed;

    const float accel = entity.grounded ? groundAccel : airAccel;
    const float blend = std::clamp(accel * dt, 0.0f, 1.0f);
    entity.velocity.x += (desiredVX - entity.velocity.x) * blend;
    entity.velocity.z += (desiredVZ - entity.velocity.z) * blend;

    if (wishMag > 0.1f) {
        entity.transform.rotation.y = std::atan2(wishDir.x, wishDir.z);
    }

    if (input.jumpPressed && entity.grounded) {
        entity.velocity.y = jumpSpeed;
        entity.grounded = false;
    }

    // Update animation state machine based on physics state.
    const float horizSpeed = std::sqrt(entity.velocity.x * entity.velocity.x + entity.velocity.z * entity.velocity.z);
    if (!entity.grounded) {
        state_ = (entity.velocity.y > 0.25f) ? AnimationState::Jump : AnimationState::Fall;
        animPhase_ += dt * 3.0f;
    } else if (horizSpeed < 0.25f) {
        state_ = AnimationState::Idle;
        animPhase_ += dt * 1.6f;
    } else if (input.runHeld || horizSpeed > walkSpeed * 1.15f) {
        state_ = AnimationState::Run;
        animPhase_ += dt * (horizSpeed * 1.85f);
    } else {
        state_ = AnimationState::Walk;
        animPhase_ += dt * (horizSpeed * 1.55f);
    }
}

std::string CharacterController::animStateName() const {
    switch (state_) {
        case AnimationState::Idle: return "Idle";
        case AnimationState::Walk: return "Walk";
        case AnimationState::Run:  return "Run";
        case AnimationState::Jump: return "Jump";
        case AnimationState::Fall: return "Fall";
    }
    return "Idle";
}

float CharacterController::walkBobOffset() const {
    if (state_ == AnimationState::Walk) return std::sin(animPhase_ * 2.0f) * 0.05f;
    if (state_ == AnimationState::Run)  return std::sin(animPhase_ * 2.0f) * 0.09f;
    if (state_ == AnimationState::Idle) return std::sin(animPhase_) * 0.015f;
    return 0.0f;
}

} // namespace nexus
