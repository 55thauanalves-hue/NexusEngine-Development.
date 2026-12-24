#include "nexus/animation/skeleton_animator.hpp"
#include <algorithm>
#include <cmath>

namespace nexus {

namespace {
Vec3 lerpVec3(const Vec3& a, const Vec3& b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

BoneTrack makeSwingTrack(const std::string& name, float duration, float amplitudeRad) {
    BoneTrack t;
    t.boneName = name;
    t.keyframes = {
        {0.0f,             {{0, 0, 0}, { amplitudeRad, 0, 0}, {1, 1, 1}}},
        {duration * 0.5f,  {{0, 0, 0}, {-amplitudeRad, 0, 0}, {1, 1, 1}}},
        {duration,         {{0, 0, 0}, { amplitudeRad, 0, 0}, {1, 1, 1}}}
    };
    return t;
}
} // namespace

SkeletonAnimator::SkeletonAnimator() {
    // Idle clip (subtle breathing bob)
    AnimationClip idle;
    idle.name = "Idle";
    idle.durationSeconds = 2.0f;
    idle.looping = true;
    idle.tracks.push_back({"spine", {
        {0.0f, {{0, 0.00f, 0}, {0, 0, 0}, {1, 1, 1}}},
        {1.0f, {{0, 0.03f, 0}, {0.02f, 0, 0}, {1, 1, 1}}},
        {2.0f, {{0, 0.00f, 0}, {0, 0, 0}, {1, 1, 1}}}
    }});
    registerClip(std::move(idle));

    // Walk clip
    AnimationClip walk;
    walk.name = "Walk";
    walk.durationSeconds = 1.0f;
    walk.looping = true;
    walk.tracks.push_back(makeSwingTrack("leftLeg",  1.0f,  0.45f));
    walk.tracks.push_back(makeSwingTrack("rightLeg", 1.0f, -0.45f));
    walk.tracks.push_back(makeSwingTrack("leftArm",  1.0f, -0.35f));
    walk.tracks.push_back(makeSwingTrack("rightArm", 1.0f,  0.35f));
    registerClip(std::move(walk));

    // Run clip
    AnimationClip run;
    run.name = "Run";
    run.durationSeconds = 0.6f;
    run.looping = true;
    run.tracks.push_back(makeSwingTrack("leftLeg",  0.6f,  0.90f));
    run.tracks.push_back(makeSwingTrack("rightLeg", 0.6f, -0.90f));
    run.tracks.push_back(makeSwingTrack("leftArm",  0.6f, -0.75f));
    run.tracks.push_back(makeSwingTrack("rightArm", 0.6f,  0.75f));
    registerClip(std::move(run));

    // Jump clip (tucked knees, raised arms)
    AnimationClip jump;
    jump.name = "Jump";
    jump.durationSeconds = 0.5f;
    jump.looping = false;
    jump.tracks.push_back({"leftLeg", {
        {0.0f, {{0, 0, 0}, {0.0f, 0, 0}, {1, 1, 1}}},
        {0.5f, {{0, 0, 0}, {0.85f, 0, 0}, {1, 1, 1}}}
    }});
    jump.tracks.push_back({"rightLeg", {
        {0.0f, {{0, 0, 0}, {0.0f, 0, 0}, {1, 1, 1}}},
        {0.5f, {{0, 0, 0}, {0.65f, 0, 0}, {1, 1, 1}}}
    }});
    jump.tracks.push_back({"leftArm", {
        {0.0f, {{0, 0, 0}, {0.0f, 0, 0}, {1, 1, 1}}},
        {0.5f, {{0, 0, 0}, {-1.1f, 0, 0}, {1, 1, 1}}}
    }});
    jump.tracks.push_back({"rightArm", {
        {0.0f, {{0, 0, 0}, {0.0f, 0, 0}, {1, 1, 1}}},
        {0.5f, {{0, 0, 0}, {-1.1f, 0, 0}, {1, 1, 1}}}
    }});
    registerClip(std::move(jump));
}

void SkeletonAnimator::registerClip(AnimationClip clip) {
    clips_[clip.name] = std::move(clip);
}

bool SkeletonAnimator::hasClip(const std::string& name) const {
    return clips_.find(name) != clips_.end();
}

const AnimationClip* SkeletonAnimator::getClip(const std::string& name) const {
    auto it = clips_.find(name);
    return (it != clips_.end()) ? &it->second : nullptr;
}

bool SkeletonAnimator::setActiveClip(const std::string& name, bool resetTime) {
    if (!hasClip(name)) return false;
    if (activeClip_ != name || resetTime) {
        activeClip_ = name;
        if (resetTime) time_ = 0.0f;
    }
    blending_ = false;
    blendTime_ = 0.0f;
    blendDuration_ = 0.0f;
    return true;
}

bool SkeletonAnimator::crossfadeTo(const std::string& name, float durationSeconds, bool resetTime) {
    if (!hasClip(name)) return false;
    if (durationSeconds <= 1e-5f || activeClip_ == name) {
        return setActiveClip(name, resetTime);
    }
    prevClip_ = activeClip_;
    prevTime_ = time_;
    activeClip_ = name;
    if (resetTime) time_ = 0.0f;
    blendTime_ = 0.0f;
    blendDuration_ = durationSeconds;
    blending_ = true;
    return true;
}

float SkeletonAnimator::blendWeight() const {
    if (!blending_ || blendDuration_ <= 1e-5f) return 1.0f;
    return std::clamp(blendTime_ / blendDuration_, 0.0f, 1.0f);
}

void SkeletonAnimator::advance(float dt) {
    if (dt <= 0.0f) return;
    if (const AnimationClip* clip = getClip(activeClip_); clip && clip->durationSeconds > 0.0f) {
        time_ += dt;
        if (clip->looping) {
            time_ = std::fmod(time_, clip->durationSeconds);
            if (time_ < 0.0f) time_ += clip->durationSeconds;
        } else {
            time_ = std::min(time_, clip->durationSeconds);
        }
    }
    if (blending_) {
        if (const AnimationClip* pclip = getClip(prevClip_); pclip && pclip->durationSeconds > 0.0f) {
            prevTime_ += dt;
            if (pclip->looping) {
                prevTime_ = std::fmod(prevTime_, pclip->durationSeconds);
                if (prevTime_ < 0.0f) prevTime_ += pclip->durationSeconds;
            } else {
                prevTime_ = std::min(prevTime_, pclip->durationSeconds);
            }
        }
        blendTime_ += dt;
        if (blendTime_ >= blendDuration_) {
            blending_ = false;
            blendTime_ = blendDuration_;
        }
    }
}

void SkeletonAnimator::updateFromCharacter(const CharacterController& controller, float dt) {
    std::string target = "Idle";
    switch (controller.animState()) {
        case AnimationState::Idle: target = "Idle"; break;
        case AnimationState::Walk: target = "Walk"; break;
        case AnimationState::Run:  target = "Run";  break;
        case AnimationState::Jump: target = "Jump"; break;
        case AnimationState::Fall: target = "Jump"; break;
    }
    if (activeClip_ != target) {
        crossfadeTo(target, 0.18f, true);
    }
    advance(dt);
}

BoneTransform SkeletonAnimator::lerpBone(const BoneTransform& a, const BoneTransform& b, float t) {
    const float u = std::clamp(t, 0.0f, 1.0f);
    return {
        lerpVec3(a.position, b.position, u),
        lerpVec3(a.rotationEuler, b.rotationEuler, u),
        lerpVec3(a.scale, b.scale, u)
    };
}

std::unordered_map<std::string, BoneTransform> SkeletonAnimator::samplePose(const std::string& clipName, float timeSeconds) const {
    std::unordered_map<std::string, BoneTransform> pose;
    const AnimationClip* clip = getClip(clipName);
    if (!clip || clip->durationSeconds <= 0.0f) return pose;

    float t = timeSeconds;
    if (clip->looping) {
        t = std::fmod(t, clip->durationSeconds);
        if (t < 0.0f) t += clip->durationSeconds;
    } else {
        t = std::clamp(t, 0.0f, clip->durationSeconds);
    }

    for (const auto& track : clip->tracks) {
        if (track.keyframes.empty()) continue;
        if (track.keyframes.size() == 1 || t <= track.keyframes.front().timeSeconds) {
            pose[track.boneName] = track.keyframes.front().transform;
            continue;
        }
        if (t >= track.keyframes.back().timeSeconds) {
            pose[track.boneName] = track.keyframes.back().transform;
            continue;
        }
        for (std::size_t i = 0; i + 1 < track.keyframes.size(); ++i) {
            const auto& k0 = track.keyframes[i];
            const auto& k1 = track.keyframes[i + 1];
            if (t >= k0.timeSeconds && t <= k1.timeSeconds) {
                const float span = k1.timeSeconds - k0.timeSeconds;
                const float alpha = (span > 1e-6f) ? ((t - k0.timeSeconds) / span) : 0.0f;
                pose[track.boneName] = lerpBone(k0.transform, k1.transform, alpha);
                break;
            }
        }
    }
    return pose;
}

std::unordered_map<std::string, BoneTransform> SkeletonAnimator::currentPose() const {
    auto toPose = samplePose(activeClip_, time_);
    if (!blending_) return toPose;
    const float w = blendWeight();
    auto fromPose = samplePose(prevClip_, prevTime_);
    std::unordered_map<std::string, BoneTransform> out = toPose;
    for (const auto& [bone, fromXf] : fromPose) {
        auto it = out.find(bone);
        if (it != out.end()) {
            it->second = lerpBone(fromXf, it->second, w);
        } else {
            out[bone] = lerpBone(fromXf, BoneTransform{}, w);
        }
    }
    for (auto& [bone, toXf] : out) {
        if (fromPose.find(bone) == fromPose.end()) {
            toXf = lerpBone(BoneTransform{}, toXf, w);
        }
    }
    return out;
}

} // namespace nexus
