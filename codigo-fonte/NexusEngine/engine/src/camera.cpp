#include "nexus/render/camera.hpp"
#include <algorithm>
#include <cmath>

namespace nexus {

Vec3 Camera::forward() const {
    const float cp = std::cos(pitchRadians);
    return Vec3{
        std::cos(yawRadians) * cp,
        std::sin(pitchRadians),
        std::sin(yawRadians) * cp
    }.normalized();
}

Vec3 Camera::right() const {
    return forward().cross({0.0f, 1.0f, 0.0f}).normalized();
}

Vec3 Camera::up() const {
    return right().cross(forward()).normalized();
}

void Camera::lookAt(const Vec3& target) {
    const Vec3 dir = (target - position).normalized();
    if (dir.lengthSquared() < 1e-6f) return;
    pitchRadians = std::asin(std::clamp(dir.y, -0.999f, 0.999f));
    yawRadians = std::atan2(dir.z, dir.x);
}

void Camera::rotate(float deltaYawRadians, float deltaPitchRadians) {
    yawRadians += deltaYawRadians;
    constexpr float kMaxPitch = 1.553343f; // ~89 deg
    pitchRadians = std::clamp(pitchRadians + deltaPitchRadians, -kMaxPitch, kMaxPitch);
}

void Camera::moveLocal(float forwardAmt, float rightAmt, float upAmt) {
    position += forward() * forwardAmt;
    position += right() * rightAmt;
    position += Vec3{0.0f, 1.0f, 0.0f} * upAmt;
}

void Camera::orbitAround(const Vec3& target, float deltaYawRadians, float deltaPitchRadians, float distance) {
    rotate(deltaYawRadians, deltaPitchRadians);
    followDistance = std::max(0.5f, distance);
    position = target - forward() * followDistance;
}

void Camera::zoom(const Vec3& target, float deltaDistance, float minDistance, float maxDistance) {
    followDistance = std::clamp(followDistance + deltaDistance, minDistance, maxDistance);
    position = target - forward() * followDistance;
}

void Camera::updateFollow(const Vec3& targetPos, float eyeHeightOffset) {
    if (mode == CameraMode::FirstPerson) {
        position = targetPos + Vec3{0.0f, eyeHeightOffset, 0.0f};
    } else if (mode == CameraMode::ThirdPerson) {
        const Vec3 focus = targetPos + Vec3{0.0f, followHeight * 0.5f, 0.0f};
        position = focus - forward() * followDistance;
    }
}

Mat4 Camera::viewMatrix() const {
    return Mat4::lookAt(position, position + forward(), {0.0f, 1.0f, 0.0f});
}

Mat4 Camera::projectionMatrix(float aspect) const {
    return Mat4::perspective(fovRadians, aspect, nearZ, farZ);
}

} // namespace nexus
