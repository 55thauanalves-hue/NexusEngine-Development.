#pragma once
#include "nexus/core/character.hpp"

namespace nexus {

// Cross-platform touch control state (Android ARM64 NativeActivity / mobile overlay).
// Converts virtual left joystick drags, right-side look drags, and action buttons
// directly into a unified CharacterInput struct.
class TouchControls {
public:
    float joystickRadiusPx{90.0f};
    float deadzone{0.12f};
    float lookSensitivity{0.0045f};

    void beginMoveStick(float x, float y);
    void updateMoveStick(float x, float y);
    void endMoveStick();

    void beginLookDrag(float x, float y);
    void updateLookDrag(float x, float y);
    void endLookDrag();

    void setJumpPressed(bool pressed) { jumpPressed_ = pressed; }
    void setRunHeld(bool held) { runHeld_ = held; }

    bool isMoveStickActive() const { return moveActive_; }
    bool isLookDragActive() const { return lookActive_; }

    // Produces the current CharacterInput and consumes accumulated look/jump deltas.
    CharacterInput consumeCharacterInput();

private:
    bool moveActive_{false};
    float moveOriginX_{0.0f};
    float moveOriginY_{0.0f};
    float moveRight_{0.0f};
    float moveForward_{0.0f};

    bool lookActive_{false};
    float lastLookX_{0.0f};
    float lastLookY_{0.0f};
    float lookYawDelta_{0.0f};
    float lookPitchDelta_{0.0f};

    bool jumpPressed_{false};
    bool runHeld_{false};
};

} // namespace nexus
