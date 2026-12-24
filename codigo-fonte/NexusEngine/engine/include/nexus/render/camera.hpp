#pragma once
#include "nexus/math/vec3.hpp"
#include "nexus/math/mat4.hpp"

namespace nexus {

enum class CameraMode {
    Free = 0,
    FirstPerson = 1,
    ThirdPerson = 2
};

class Camera {
public:
    CameraMode mode{CameraMode::Free};
    Vec3 position{0.0f, 3.0f, 8.0f};
    float yawRadians{-1.5707963f};   // Looking toward -Z
    float pitchRadians{-0.25f};
    float fovRadians{1.0471975f};    // 60 degrees
    float nearZ{0.1f};
    float farZ{250.0f};

    // Third-person orbit parameters
    float followDistance{6.0f};
    float followHeight{2.2f};

    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;

    void lookAt(const Vec3& target);
    void rotate(float deltaYawRadians, float deltaPitchRadians);
    void moveLocal(float forwardAmt, float rightAmt, float upAmt);
    void orbitAround(const Vec3& target, float deltaYawRadians, float deltaPitchRadians, float distance);
    void zoom(const Vec3& target, float deltaDistance, float minDistance = 1.5f, float maxDistance = 80.0f);

    // Positions camera relative to a character target.
    void updateFollow(const Vec3& targetPos, float eyeHeightOffset = 0.7f);

    Mat4 viewMatrix() const;
    Mat4 projectionMatrix(float aspect) const;
};

} // namespace nexus
