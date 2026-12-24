#include "nexus/platform/touch_controls.hpp"
#include <algorithm>
#include <cmath>

namespace nexus {

void TouchControls::beginMoveStick(float x, float y) {
    moveActive_ = true;
    moveOriginX_ = x;
    moveOriginY_ = y;
    moveRight_ = 0.0f;
    moveForward_ = 0.0f;
}

void TouchControls::updateMoveStick(float x, float y) {
    if (!moveActive_ || joystickRadiusPx <= 1e-3f) return;

    const float dx = x - moveOriginX_;
    const float dy = y - moveOriginY_;
    float nx = dx / joystickRadiusPx;
    float ny = -dy / joystickRadiusPx; // Screen Y grows downward; forward is positive

    const float mag = std::sqrt(nx * nx + ny * ny);
    if (mag < deadzone) {
        moveRight_ = 0.0f;
        moveForward_ = 0.0f;
        return;
    }
    if (mag > 1.0f) {
        nx /= mag;
        ny /= mag;
    }
    moveRight_ = std::clamp(nx, -1.0f, 1.0f);
    moveForward_ = std::clamp(ny, -1.0f, 1.0f);
}

void TouchControls::endMoveStick() {
    moveActive_ = false;
    moveRight_ = 0.0f;
    moveForward_ = 0.0f;
}

void TouchControls::beginLookDrag(float x, float y) {
    lookActive_ = true;
    lastLookX_ = x;
    lastLookY_ = y;
}

void TouchControls::updateLookDrag(float x, float y) {
    if (!lookActive_) return;
    const float dx = x - lastLookX_;
    const float dy = y - lastLookY_;
    lastLookX_ = x;
    lastLookY_ = y;
    lookYawDelta_ += dx * lookSensitivity;
    lookPitchDelta_ -= dy * lookSensitivity;
}

void TouchControls::endLookDrag() {
    lookActive_ = false;
}

CharacterInput TouchControls::consumeCharacterInput() {
    CharacterInput out{};
    out.moveForward = moveForward_;
    out.moveRight = moveRight_;
    out.lookYawDelta = lookYawDelta_;
    out.lookPitchDelta = lookPitchDelta_;
    out.jumpPressed = jumpPressed_;
    out.runHeld = runHeld_;

    lookYawDelta_ = 0.0f;
    lookPitchDelta_ = 0.0f;
    jumpPressed_ = false;
    return out;
}

} // namespace nexus
