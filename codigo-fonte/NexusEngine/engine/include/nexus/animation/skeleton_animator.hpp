#pragma once
#include "nexus/core/character.hpp"
#include "nexus/math/vec3.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace nexus {

struct BoneTransform {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotationEuler{0.0f, 0.0f, 0.0f}; // radians
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

struct AnimationKeyframe {
    float timeSeconds{0.0f};
    BoneTransform transform;
};

struct BoneTrack {
    std::string boneName;
    std::vector<AnimationKeyframe> keyframes;
};

struct AnimationClip {
    std::string name;
    float durationSeconds{1.0f};
    bool looping{true};
    std::vector<BoneTrack> tracks;
};

// Lightweight CPU skeletal animation evaluator with linear keyframe interpolation.
// Ships with built-in Idle, Walk, Run, and Jump humanoid clips and syncs directly
// with CharacterController::animState().
class SkeletonAnimator {
public:
    SkeletonAnimator();

    void registerClip(AnimationClip clip);
    bool hasClip(const std::string& name) const;
    const AnimationClip* getClip(const std::string& name) const;

    bool setActiveClip(const std::string& name, bool resetTime = true);
    bool crossfadeTo(const std::string& name, float durationSeconds = 0.2f, bool resetTime = true);
    const std::string& activeClipName() const { return activeClip_; }
    const std::string& previousClipName() const { return prevClip_; }
    float playbackTime() const { return time_; }
    bool isTransitioning() const { return blending_; }
    float blendWeight() const;

    void advance(float dt);
    void updateFromCharacter(const CharacterController& controller, float dt);

    // Evaluates all bone tracks for the requested clip at timeSeconds.
    std::unordered_map<std::string, BoneTransform> samplePose(const std::string& clipName, float timeSeconds) const;
    std::unordered_map<std::string, BoneTransform> currentPose() const;

    static BoneTransform lerpBone(const BoneTransform& a, const BoneTransform& b, float t);

private:
    std::unordered_map<std::string, AnimationClip> clips_;
    std::string activeClip_{"Idle"};
    float time_{0.0f};
    std::string prevClip_{"Idle"};
    float prevTime_{0.0f};
    float blendTime_{0.0f};
    float blendDuration_{0.0f};
    bool blending_{false};
};

} // namespace nexus
